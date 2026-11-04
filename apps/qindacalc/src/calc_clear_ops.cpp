// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetDocument's Clear menu and the commands that act on every area of a
// selection (M106, D-123). Clear All takes everything off the cells (contents,
// formats, notes, links, rules); Clear Contents keeps their look (the Delete
// key); Clear Formats keeps what they hold; Clear Comments and Notes,
// Clear Hyperlinks (the link, not the blue underline) and Remove Hyperlinks
// (both) take one thing each. All of it is ONE undo step, over every area.

#include "spreadsheet_document.h"

#include "calc_undo.h"
#include "calc_edit_plan.h"

#include "eval.h"
#include "range_math.h"
#include "sheet.h"
#include "table_edit.h"

#include <QUndoStack>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

// Excel's link look: blue, underlined (calc_feature_ops.cpp's kLinkColour).
constexpr Rgb kLinkColour{0x05, 0x63, 0xC1};

bool wearsLinkLook(const CellStyle *style)
{
    return style != nullptr && style->underline && style->fg.has_value() && *style->fg == kLinkColour;
}

QList<CellAddr> arrayAnchorsIn(const Sheet &sheet, const CellRange &range)
{
    QList<CellAddr> anchors;
    for (auto it = sheet.cells().constBegin(); it != sheet.cells().constEnd(); ++it) {
        const CellRange &block = it.value().arrayRange;
        if (it.value().isArrayAnchor() && rangeContains(range, block)) {
            anchors.append(block.topLeft);
        }
    }
    return anchors;
}

bool hasFormats(const Sheet &sheet, const CellRange &range)
{
    for (auto it = sheet.styleIds().cbegin(); it != sheet.styleIds().cend(); ++it)
        if (range.contains({qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)})) return true;
    for (auto it = sheet.rowStyleIds().cbegin(); it != sheet.rowStyleIds().cend(); ++it)
        if (it.key() >= range.topLeft.row && it.key() <= range.bottomRight.row) return true;
    for (auto it = sheet.columnStyleIds().cbegin(); it != sheet.columnStyleIds().cend(); ++it)
        if (it.key() >= range.topLeft.col && it.key() <= range.bottomRight.col) return true;
    return false;
}

bool clearOnSheet(Workbook &book, qint32 index, const QList<CellRange> &areas, ClearWhat what)
{
    // A selection holding a whole PivotTable (or data table) deletes it, Excel's Delete (M74, M78);
    // all report/array boundaries have already passed the transaction preflight.
    bool pivotsGone = false;
    if (what == ClearWhat::All || what == ClearWhat::Contents) {
        for (const CellRange &range : areas) {
            const QList<PivotTable> pivots = book.sheetAt(index).pivots();
            for (qsizetype i = pivots.size() - 1; i >= 0; --i) {
                if (rangeContains(range, pivots.at(i).extent) && pivots.at(i).extent.isValid()) {
                    pivotsGone = removePivotTable(book, {index, qint32(i)}) || pivotsGone;
                }
            }
            QList<DataTableSpec> tables = book.sheetAt(index).dataTables();
            const qsizetype count = tables.size();
            tables.removeIf([&range](const DataTableSpec &table) { return rangeContains(range, table.ref); });
            if (tables.size() != count) {
                book.sheetAt(index).setDataTables(tables);
                pivotsGone = true;
            }
        }
    }
    Sheet &sheet = book.sheetAt(index);
    QSet<CellKey> erased;
    bool changed = pivotsGone;
    for (const CellRange &range : areas) {
        if (what == ClearWhat::All || what == ClearWhat::Contents) {
            // A whole array formula in the range goes with its block (M69).
            for (const CellAddr &anchor : arrayAnchorsIn(sheet, range)) {
                book.setCellValue(index, anchor, Value());
                changed = true;
            }
            const auto cells = sheet.cells();
            for (auto it = cells.cbegin(); it != cells.cend(); ++it) {
                const CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
                if (range.contains(addr) && sheet.dropCellContent(addr)) {
                    const CellKey key(index, addr.row, addr.col);
                    book.dependencies().updateCell(key, {});
                    erased.insert(key);
                    changed = true;
                }
            }
        }
        if (what == ClearWhat::All || what == ClearWhat::Formats) {
            const bool formatted = hasFormats(sheet, range);
            if (formatted) {
                if (range == CellRange{{0,0},{Sheet::kMaxRows-1,Sheet::kMaxCols-1}}) {
                    sheet.replaceContents(sheet.cells(), {}, sheet.columnWidths(), sheet.rowHeights(), sheet.merges());
                    sheet.setRowStyleIds({}); sheet.setColumnStyleIds({});
                } else editUniformStyles(book, index, range, [](CellStyle &style) { style = CellStyle{}; });
                changed = true;
            }
            if (what == ClearWhat::Formats) {
                const auto cells = sheet.cells();
                for (auto it = cells.cbegin(); it != cells.cend(); ++it) {
                    const CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
                    if (range.contains(addr) && it->rich) { book.setRichText(index, addr, {}); changed = true; }
                }
            }
            // Merged cells and conditional formats are formats; a merge touched at all is undone.
            QList<CellRange> merges = sheet.merges();
            const qsizetype mergeCount = merges.size();
            merges.removeIf([&range](const CellRange &merge) { return rangesOverlap(merge, range); });
            if (merges.size() != mergeCount) {
                sheet.replaceContents(sheet.cells(), sheet.styleIds(), sheet.columnWidths(), sheet.rowHeights(), merges);
                changed = true;
            }
            QList<CondFormatRule> rules;
            for (CondFormatRule rule : sheet.condFormats()) {
                QList<CellRange> left;
                for (const CellRange &part : rule.ranges()) {
                    left += subtractRange(part, range);
                }
                if (left.size() == rule.ranges().size() && left == rule.ranges()) {
                    rules.append(rule);
                    continue;
                }
                changed = true;
                if (!left.isEmpty()) {
                    rule.range = left.takeFirst();
                    rule.moreRanges = left;
                    rules.append(rule);
                }
            }
            sheet.setCondFormats(rules);
        }
        if (what == ClearWhat::All) {
            QList<ValidationRule> validations;
            for (ValidationRule rule : sheet.validations()) {
                QList<CellRange> left;
                for (const CellRange &part : QList<CellRange>{rule.range} + rule.moreRanges) {
                    left += subtractRange(part, range);
                }
                if (left.size() == 1 + rule.moreRanges.size() && left.first() == rule.range) {
                    validations.append(rule);
                    continue;
                }
                changed = true;
                if (!left.isEmpty()) {
                    rule.range = left.takeFirst();
                    rule.moreRanges = left;
                    validations.append(rule);
                }
            }
            sheet.setValidations(validations);
        }
        if (what == ClearWhat::All || what == ClearWhat::Notes) {
            auto threads = sheet.threadedComments();
            const qsizetype count = threads.comments.size();
            mapCommentThreads(&threads, [&](CellAddr at) -> std::optional<CellAddr> {
                return range.contains(at) ? std::nullopt : std::optional<CellAddr>(at);
            });
            changed = threads.comments.size() != count || changed;
            sheet.setThreadedComments(std::move(threads));
            const auto notes = sheet.comments();
            for (auto it = notes.cbegin(); it != notes.cend(); ++it) {
                const CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
                if (range.contains(addr)) changed = sheet.clearCommentAt(addr) || changed;
            }
        }
        if (what == ClearWhat::All || what == ClearWhat::Hyperlinks || what == ClearWhat::RemoveHyperlinks) {
            QList<Hyperlink> kept;
            QList<CellRange> removed;
            for (const Hyperlink &link : sheet.hyperlinks()) {
                if (rangesOverlap(link.range, range)) {
                    removed.append(link.range);
                } else {
                    kept.append(link);
                }
            }
            if (!removed.isEmpty()) {
                sheet.setHyperlinks(kept);
                changed = true;
                if (what == ClearWhat::RemoveHyperlinks) {
                    // Remove Hyperlinks takes the link look with it, where the cells still wear it.
                    for (const CellRange &gone : std::as_const(removed)) {
                        for (qint32 row = gone.topLeft.row; row <= gone.bottomRight.row; ++row) {
                            for (qint32 col = gone.topLeft.col; col <= gone.bottomRight.col; ++col) {
                                if (wearsLinkLook(book.style(sheet.styleIdAt({row, col})))) {
                                    CellStyle plain = *book.style(sheet.styleIdAt({row, col}));
                                    plain.underline = false;
                                    plain.fg.reset();
                                    sheet.setStyleIdAt({row, col}, book.addStyle(plain));
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    if (!changed) return false;
    if (!erased.isEmpty()) {
        book.recalcEdited(erased);
        syncTableHeaders(book, index); // a cleared header is Column<N> (M69)
    }
    return true;
}

} // namespace

void SpreadsheetDocument::clearAreas(const QList<CellRange> &selection, ClearWhat what)
{
    const CellRange whole{{0,0},{Sheet::kMaxRows-1,Sheet::kMaxCols-1}};
    const auto areas = selection.contains(whole) ? QList<CellRange>{whole} : selection;
    if (areas.isEmpty()) return;
    for (const auto &area : areas) if (!area.isValid() || area.bottomRight.row >= Sheet::kMaxRows || area.bottomRight.col >= Sheet::kMaxCols) return;
    WorkbookEditPlan plan;
    for (const auto index : editingSheets()) {
        if (what != ClearWhat::Formats) for (const auto &area : areas) plan.access.append({index, area});
        plan.checks.append([index, areas, what](const Workbook &book) {
            const auto &sheet = book.sheetAt(index);
            if (sheet.isChartSheet()) return QObject::tr("A chart sheet has no cells to clear.");
            if (what == ClearWhat::All || what == ClearWhat::Notes) {
                bool annotations = false;
                for (const auto &area : areas) {
                    for (auto it = sheet.comments().cbegin(); it != sheet.comments().cend(); ++it)
                        annotations = annotations || area.contains({qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)});
                    for (const auto &message : sheet.threadedComments().comments) annotations = annotations || area.contains(message.cell);
                }
                if (annotations && sheet.protection().isProtected() && sheet.protection().objects)
                    return QObject::tr("Unprotect the sheet before clearing comments or notes.");
                if (!sheet.threadedComments().managed && !sheet.threadedComments().sourcePart.isEmpty())
                    return QObject::tr("This worksheet's comment metadata is read-only.");
            }
            if (what == ClearWhat::All || what == ClearWhat::Formats) {
                QList<CellRange> formatted;
                for (const auto &area : areas) if (hasFormats(sheet, area)) formatted.append(area);
                const auto sizeError = formatExpansionRefusal(book, index, formatted);
                if (!sizeError.isEmpty()) return sizeError;
                const auto why = protectedActionRefusal(book, index, sheet.protection().formatCells, QObject::tr("clear cell formats"));
                if (!why.isEmpty()) return why;
            }
            const auto reports = what == ClearWhat::All || what == ClearWhat::Contents ? areas : QList<CellRange>{};
            if (what != ClearWhat::Formats) for (const auto &area : areas) {
                const auto why = cellWriteRefusal(book, index, area, reports);
                if (!why.isEmpty()) return why;
            }
            return QString();
        });
        plan.writes.append([index, areas, what](Workbook &book) { return clearOnSheet(book, index, areas, what); });
    }
    const QString text = what == ClearWhat::Contents ? tr("Clear contents")
        : what == ClearWhat::Formats ? tr("Clear formats") : what == ClearWhat::Notes ? tr("Clear comments and notes")
        : what == ClearWhat::Hyperlinks ? tr("Clear hyperlinks") : what == ClearWhat::RemoveHyperlinks ? tr("Remove hyperlinks") : tr("Clear cells");
    commitEditPlan(plan, text);
}

void SpreadsheetDocument::restyleAreas(const QList<CellRange> &selection, const StylePatch &patch, const QString &undoText,
                                       LineKind kind)
{
    auto areas = selection;
    for (auto &area : areas) {
        if (kind == LineKind::Rows) { area.topLeft.col = 0; area.bottomRight.col = Sheet::kMaxCols-1; }
        if (kind == LineKind::Columns) { area.topLeft.row = 0; area.bottomRight.row = Sheet::kMaxRows-1; }
    }
    const CellRange whole{{0,0},{Sheet::kMaxRows-1,Sheet::kMaxCols-1}};
    if (areas.contains(whole)) areas = {whole};
    if (areas.isEmpty()) return;
    for (const auto &area : areas) if (!area.isValid() || area.bottomRight.row >= Sheet::kMaxRows || area.bottomRight.col >= Sheet::kMaxCols) return;
    WorkbookEditPlan plan;
    for (const auto index : editingSheets()) {
        plan.checks.append([index, patch, areas](const Workbook &book) {
            const auto sizeError = formatExpansionRefusal(book, index, areas);
            if (!sizeError.isEmpty()) return sizeError;
            const auto &protection = book.sheetAt(index).protection();
            return protectedActionRefusal(book, index, patch.locked.has_value() || patch.hiddenFormula.has_value() || protection.formatCells,
                                          QObject::tr("format cells"));
        });
        plan.writes.append([index, areas, patch](Workbook &book) {
            for (const auto &area : areas) editUniformStyles(book, index, area,
                [&patch](CellStyle &style) { applyStylePatch(&style, patch); });
            return true;
        });
    }
    commitEditPlan(plan, undoText);
}

} // namespace QindaOffice::Apps::QindaCalc
