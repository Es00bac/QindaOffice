// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetDocument's Clear menu and the commands that act on every area of a
// selection (M106, D-123). Clear All takes everything off the cells (contents,
// formats, notes, links, rules); Clear Contents keeps their look (the Delete
// key); Clear Formats keeps what they hold; Clear Comments and Notes,
// Clear Hyperlinks (the link, not the blue underline) and Remove Hyperlinks
// (both) take one thing each. All of it is ONE undo step, over every area.

#include "spreadsheet_document.h"

#include "calc_undo.h"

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

} // namespace

void SpreadsheetDocument::clearAreas(const QList<CellRange> &areas, ClearWhat what)
{
    for (const CellRange &area : areas) {
        if (!area.isValid()) {
            return;
        }
    }
    if (areas.isEmpty()) {
        return;
    }
    if (m_workbook.sheetAt(m_activeSheet).isChartSheet()) { emit editRefused(tr("A chart sheet has no cells to clear.")); return; }
    if (replayOnGroup([=, this] { clearAreas(areas, what); }, tr("Clear cells"))) {
        return; // cleared on every grouped sheet (M106)
    }
    if (what == ClearWhat::All || what == ClearWhat::Notes) {
        const auto &sheet = m_workbook.sheetAt(m_activeSheet);
        bool annotations = false;
        for (const auto &area : areas) {
            for (auto it = sheet.comments().cbegin(); it != sheet.comments().cend(); ++it)
                annotations = annotations || area.contains({qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)});
            for (const auto &message : sheet.threadedComments().comments) annotations = annotations || area.contains(message.cell);
        }
        if (annotations && sheet.protection().isProtected() && sheet.protection().objects) {
            emit editRefused(tr("Unprotect the sheet before clearing comments or notes."));
            return;
        }
        if (!sheet.threadedComments().managed && !sheet.threadedComments().sourcePart.isEmpty()) {
            emit editRefused(tr("This worksheet's comment metadata is read-only."));
            return;
        }
    }
    const auto protection = m_workbook.sheetAt(m_activeSheet).protection();
    if ((what == ClearWhat::All || what == ClearWhat::Formats) && refuseOnProtectedSheet(protection.formatCells, tr("clear cell formats"))) return;
    // A password prompt must precede mutations of PivotTables/data tables.
    // Otherwise a stale-prompt rollback could discard an intervening edit.
    for (const auto &range : areas) if (what != ClearWhat::Formats && refuseLockedCells(range)) return;
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    // A selection holding a whole PivotTable (or data table) deletes it, Excel's Delete (M74, M78);
    // part of one is refused below.
    bool pivotsGone = false;
    if (what == ClearWhat::All || what == ClearWhat::Contents) {
        for (const CellRange &range : areas) {
            const QList<PivotTable> pivots = m_workbook.sheetAt(m_activeSheet).pivots();
            for (qsizetype i = pivots.size() - 1; i >= 0; --i) {
                if (rangeContains(range, pivots.at(i).extent) && pivots.at(i).extent.isValid()) {
                    pivotsGone = removePivotTable(m_workbook, {m_activeSheet, qint32(i)}) || pivotsGone;
                }
            }
            QList<DataTableSpec> tables = m_workbook.sheetAt(m_activeSheet).dataTables();
            const qsizetype count = tables.size();
            tables.removeIf([&range](const DataTableSpec &table) { return rangeContains(range, table.ref); });
            if (tables.size() != count) {
                m_workbook.sheetAt(m_activeSheet).setDataTables(tables);
                pivotsGone = true;
            }
        }
    }
    for (const CellRange &range : areas) {
        if (what != ClearWhat::Formats && refuseCellEdit(range)) {
            if (pivotsGone) {
                restoreSnapshot(&m_workbook, before);
            }
            return;
        }
    }
    Sheet &sheet = m_workbook.sheetAt(m_activeSheet);
    QSet<CellKey> erased;
    bool changed = pivotsGone;
    for (const CellRange &range : areas) {
        if (what == ClearWhat::All || what == ClearWhat::Contents) {
            // A whole array formula in the range goes with its block (M69).
            for (const CellAddr &anchor : arrayAnchorsIn(sheet, range)) {
                m_workbook.setCellValue(m_activeSheet, anchor, Value());
            }
            for (qint32 row = range.topLeft.row; row <= range.bottomRight.row; ++row) {
                for (qint32 col = range.topLeft.col; col <= range.bottomRight.col; ++col) {
                    const CellAddr addr{row, col};
                    if (sheet.dropCellContent(addr)) {
                        const CellKey key(m_activeSheet, row, col);
                        m_workbook.dependencies().updateCell(key, {});
                        erased.insert(key);
                        changed = true;
                    }
                }
            }
        }
        if (what == ClearWhat::All || what == ClearWhat::Formats) {
            for (qint32 row = range.topLeft.row; row <= range.bottomRight.row; ++row) {
                for (qint32 col = range.topLeft.col; col <= range.bottomRight.col; ++col) {
                    if (sheet.styleIdAt({row, col}) != 0) {
                        sheet.setStyleIdAt({row, col}, 0);
                        changed = true;
                    }
                    if (Cell *cell = sheet.cellAt({row, col}); cell != nullptr && cell->rich != nullptr && what == ClearWhat::Formats) {
                        m_workbook.setRichText(m_activeSheet, {row, col}, {}); // detach the shared cell map before clearing formatting
                        changed = true;
                    }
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
            for (qint32 row = range.topLeft.row; row <= range.bottomRight.row; ++row) {
                for (qint32 col = range.topLeft.col; col <= range.bottomRight.col; ++col) {
                    changed = sheet.clearCommentAt({row, col}) || changed;
                }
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
                                if (wearsLinkLook(m_workbook.style(sheet.styleIdAt({row, col})))) {
                                    CellStyle plain = *m_workbook.style(sheet.styleIdAt({row, col}));
                                    plain.underline = false;
                                    plain.fg.reset();
                                    sheet.setStyleIdAt({row, col}, m_workbook.addStyle(plain));
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    if (!changed) {
        return;
    }
    if (!erased.isEmpty()) {
        m_workbook.recalc(erased);
        syncTableHeaders(m_workbook, m_activeSheet); // a cleared header is Column<N> (M69)
    }
    const QString text = pivotsGone ? tr("Delete PivotTable")
        : what == ClearWhat::Contents ? tr("Clear contents")
        : what == ClearWhat::Formats  ? tr("Clear formats")
        : what == ClearWhat::Notes    ? tr("Clear comments and notes")
        : what == ClearWhat::Hyperlinks ? tr("Clear hyperlinks")
        : what == ClearWhat::RemoveHyperlinks ? tr("Remove hyperlinks")
                                              : tr("Clear cells");
    pushUndo(before, text);
    setDirty(true);
    emit contentChanged();
}

void SpreadsheetDocument::restyleAreas(const QList<CellRange> &areas, const StylePatch &patch, const QString &undoText,
                                       LineKind kind)
{
    if (areas.size() == 1) {
        restyleRange(areas.first(), patch, undoText, kind);
        return;
    }
    // Several areas: each is a step of its own on the stack, one macro to the user.
    m_undoStack.beginMacro(undoText);
    for (const CellRange &area : areas) {
        restyleRange(area, patch, undoText, kind);
    }
    m_undoStack.endMacro();
}

void SpreadsheetDocument::applyBordersAreas(const QList<CellRange> &areas, const BorderPlan &plan, const QString &undoText)
{
    if (areas.size() == 1) {
        applyBorders(areas.first(), plan, undoText);
        return;
    }
    m_undoStack.beginMacro(undoText);
    for (const CellRange &area : areas) {
        applyBorders(area, plan, undoText);
    }
    m_undoStack.endMacro();
}

} // namespace QindaOffice::Apps::QindaCalc
