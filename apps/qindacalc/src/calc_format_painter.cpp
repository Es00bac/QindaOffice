// SPDX-License-Identifier: GPL-3.0-or-later
// Format Painter (calc_format_painter.h, M107, D-124).

#include "calc_format_painter.h"

#include "calc_host.h"
#include "standard_actions.h"

#include "sheet.h"

#include <QGuiApplication>
#include <QStyleHints>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;

namespace {

bool intersects(const CellRange &a, const CellRange &b)
{
    return a.topLeft.row <= b.bottomRight.row && a.bottomRight.row >= b.topLeft.row && a.topLeft.col <= b.bottomRight.col
        && a.bottomRight.col >= b.topLeft.col;
}

bool inside(const CellRange &inner, const CellRange &outer)
{
    return outer.contains(inner.topLeft) && outer.contains(inner.bottomRight);
}

CellRange clipped(const CellRange &a, const CellRange &b)
{
    return {{qMax(a.topLeft.row, b.topLeft.row), qMax(a.topLeft.col, b.topLeft.col)},
            {qMin(a.bottomRight.row, b.bottomRight.row), qMin(a.bottomRight.col, b.bottomRight.col)}};
}

bool hasFormula(const CondFormatRule &rule)
{
    return !rule.formula.isEmpty() || !rule.formula2.isEmpty() || rule.op == CondFormatRule::Op::Expression;
}

} // namespace

CalcFormatPainter::CalcFormatPainter(CalcHost *host)
    : QObject(host)
    , m_host(host)
{
    m_lastClick.invalidate();
}

void CalcFormatPainter::createActions(Quick::ActionModel *model)
{
    ActionEntry *entry = model->add(QStringLiteral("calcFormatPainterAction"), tr("Format &Painter"), {}, QStringLiteral("paintbrush"));
    entry->setCheckable(true);
    connect(entry, &ActionEntry::triggered, this, [this] {
        if (m_host->m_syncing) {
            return;
        }
        const bool doubled = m_lastClick.isValid() && m_lastClick.elapsed() < QGuiApplication::styleHints()->mouseDoubleClickInterval();
        m_lastClick.restart();
        if (armed() && doubled && !m_locked) {
            m_locked = true; // the second click of a double click keeps the brush
            m_host->actions()->setChecked(QStringLiteral("calcFormatPainterAction"), true);
        } else if (armed()) {
            putDown();
        } else {
            pickUp(false);
        }
    });
}

void CalcFormatPainter::attachGrid(SpreadsheetItem *grid)
{
    // The brush is put down by Esc, and it paints where a selection ends.
    connect(grid, &SpreadsheetItem::escapePressed, this, &CalcFormatPainter::putDown);
    connect(grid, &SpreadsheetItem::selectionReleased, this, [this](const CellRange &) {
        if (armed()) {
            paint(m_host->selection(), m_host->formatCells()->lineKind());
        }
    });
}

bool CalcFormatPainter::pickUp(bool lock)
{
    const CellRange range = m_host->selection();
    if (!range.isValid() || range.cellCount() > 200000) {
        return false;
    }
    const Workbook &book = *m_host->m_document->workbook();
    const Sheet &sheet = m_host->sheet();
    Source source;
    source.range = range;
    source.kind = m_host->formatCells()->lineKind();
    for (qint32 row = range.topLeft.row; row <= range.bottomRight.row; ++row) {
        QList<CellStyle> line;
        for (qint32 col = range.topLeft.col; col <= range.bottomRight.col; ++col) {
            const CellStyle *style = book.style(sheet.styleIdAt({row, col}));
            line.append(style != nullptr ? *style : CellStyle{});
        }
        source.cells.append(line);
    }
    if (source.kind != LineKind::Cells) {
        const bool rows = source.kind == LineKind::Rows;
        for (qint32 line = rows ? range.topLeft.row : range.topLeft.col; line <= (rows ? range.bottomRight.row : range.bottomRight.col); ++line) {
            const qint32 id = rows ? sheet.rowStyleId(line) : sheet.columnStyleId(line);
            source.lines.append(id >= 0 ? std::optional<CellStyle>(*book.style(id)) : std::nullopt);
            const bool sized = rows ? sheet.sizedRows().contains(line) : sheet.sizedColumns().contains(line);
            source.sizes.append(sized ? std::optional<qreal>(rows ? sheet.rowHeight(line) : sheet.columnWidth(line)) : std::nullopt);
        }
    }
    for (const CondFormatRule &rule : sheet.condFormats()) {
        for (const CellRange &part : rule.ranges()) {
            if (intersects(part, range)) {
                source.rules.append(rule);
                break;
            }
        }
    }
    m_source = source;
    m_locked = lock;
    m_lastClick.restart();
    m_host->actions()->setChecked(QStringLiteral("calcFormatPainterAction"), true);
    if (m_host->m_grid != nullptr) {
        m_host->m_grid->setCursor(Qt::CrossCursor);
    }
    return true;
}

void CalcFormatPainter::putDown()
{
    m_source.reset();
    m_locked = false;
    m_host->m_syncing = true;
    m_host->actions()->setChecked(QStringLiteral("calcFormatPainterAction"), false);
    m_host->m_syncing = false;
    if (m_host->m_grid != nullptr) {
        m_host->m_grid->unsetCursor();
    }
}

bool CalcFormatPainter::paint(const CellRange &selection, LineKind kind)
{
    if (!m_source.has_value() || !selection.isValid()) {
        return false;
    }
    const Source &src = *m_source;
    SpreadsheetDocument *doc = m_host->m_document;
    Workbook &book = *doc->workbook();
    const qint32 sheetIndex = doc->activeSheet();
    Sheet &sheet = book.sheetAt(sheetIndex);
    const qint32 h = qint32(src.cells.size());
    const qint32 w = h > 0 ? qint32(src.cells.first().size()) : 0;
    if (h == 0 || w == 0) {
        return false;
    }
    const bool lines = kind != LineKind::Cells && kind == src.kind;
    CellRange target = selection;
    if (!lines && (selection.bottomRight.row - selection.topLeft.row + 1 < h || selection.bottomRight.col - selection.topLeft.col + 1 < w)) {
        target = {selection.topLeft, {selection.topLeft.row + h - 1, selection.topLeft.col + w - 1}};
    }
    const SheetProtection &protection = sheet.protection();
    if (protection.enabled && protection.formatCells && doc->refuseLockedCells(target, false)) {
        putDown();
        return false;
    }
    const auto before = doc->snapshotNow();
    for (qint32 row = target.topLeft.row; row <= target.bottomRight.row; ++row) {
        for (qint32 col = target.topLeft.col; col <= target.bottomRight.col; ++col) {
            const CellStyle &style = src.cells.at((row - target.topLeft.row) % h).at((col - target.topLeft.col) % w);
            sheet.setStyleIdAt({row, col}, book.addStyle(style));
        }
    }
    if (lines) {
        const bool rows = kind == LineKind::Rows;
        const qint32 first = rows ? target.topLeft.row : target.topLeft.col;
        const qint32 last = rows ? target.bottomRight.row : target.bottomRight.col;
        for (qint32 line = first; line <= last; ++line) {
            const qsizetype i = (line - first) % src.lines.size();
            const std::optional<CellStyle> &style = src.lines.at(i);
            const qint32 id = style.has_value() ? book.addStyle(*style) : -1;
            if (rows) {
                sheet.setRowStyleId(line, id == 0 ? -1 : id);
            } else {
                sheet.setColumnStyleId(line, id == 0 ? -1 : id);
            }
            if (src.sizes.at(i).has_value()) {
                if (rows) {
                    sheet.setRowHeight(line, *src.sizes.at(i));
                } else {
                    sheet.setColumnWidth(line, *src.sizes.at(i));
                }
            }
        }
    }
    // The conditional formats: the target's own go (a rule wholly inside it), the source's come,
    // translated to each tile. A rule whose formula is relative to a corner the copy leaves behind is not copied.
    QList<CondFormatRule> rules = sheet.condFormats();
    rules.removeIf([&target](const CondFormatRule &rule) {
        for (const CellRange &part : rule.ranges()) {
            if (!inside(part, target)) {
                return false;
            }
        }
        return true;
    });
    for (qint32 top = target.topLeft.row; top <= target.bottomRight.row; top += h) {
        for (qint32 left = target.topLeft.col; left <= target.bottomRight.col; left += w) {
            const qint32 dr = top - src.range.topLeft.row;
            const qint32 dc = left - src.range.topLeft.col;
            const CellRange tile{{top, left}, {qMin(top + h - 1, target.bottomRight.row), qMin(left + w - 1, target.bottomRight.col)}};
            for (const CondFormatRule &rule : std::as_const(src.rules)) {
                QList<CellRange> moved;
                for (const CellRange &part : rule.ranges()) {
                    if (!intersects(part, src.range)) {
                        continue;
                    }
                    const CellRange piece = clipped(part, src.range);
                    if (hasFormula(rule) && piece.topLeft != rule.range.topLeft) {
                        continue;
                    }
                    const CellRange shifted{{piece.topLeft.row + dr, piece.topLeft.col + dc}, {piece.bottomRight.row + dr, piece.bottomRight.col + dc}};
                    if (intersects(shifted, tile)) {
                        moved.append(clipped(shifted, tile));
                    }
                }
                if (moved.isEmpty()) {
                    continue;
                }
                CondFormatRule copy = rule;
                copy.range = moved.takeFirst();
                copy.moreRanges = moved;
                copy.priority = 0;
                copy.dxfId = -1;
                copy.x14Id.clear();
                rules.append(copy);
            }
        }
    }
    sheet.setCondFormats(rules);
    doc->commitSnapshotStep(*before, tr("Format Painter"));
    m_host->refreshGrid();
    m_host->syncFromCursor();
    emit m_host->cursorChanged();
    if (!m_locked) {
        putDown();
    }
    return true;
}

} // namespace QindaOffice::Apps::QindaCalc
