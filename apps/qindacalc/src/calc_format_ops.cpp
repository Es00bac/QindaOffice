// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetDocument's cell-format operations beyond a plain restyle
// (M99, D-115): the Borders commands with Excel's shared edges, the colour of
// a sheet's tab, and a paste that brings formats and runs along. Each is one
// undo step and asks the protection guards first, like every edit.

#include "spreadsheet_document.h"

#include "calc_undo.h"
#include "calc_edit_plan.h"

#include "sheet.h"
#include "table_edit.h"

#include <functional>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

CellStyle styleOf(const Workbook &book, const Sheet &sheet, const CellAddr &addr)
{
    const CellStyle *style = book.style(sheet.styleIdAt(addr));
    return style != nullptr ? *style : CellStyle{};
}

// The diagonal edge is one line shared by "up" and "down": setting either
// direction gives it its look, clearing both clears it.
void setDiagonal(CellBorders *borders, bool up, const BorderEdge &edge)
{
    (up ? borders->diagonalUp : borders->diagonalDown) = edge.visible();
    if (edge.visible()) {
        borders->diagonal = edge;
    } else if (!borders->diagonalUp && !borders->diagonalDown) {
        borders->diagonal = BorderEdge();
    }
}

void bordersOnSheet(Workbook &book, qint32 index, const CellRange &range, const BorderPlan &plan)
{
    Sheet &sheet = book.sheetAt(index);
    const BorderEdge none;
    const auto restyle = [&](const CellAddr &addr, const std::function<void(CellBorders *)> &change) {
        CellStyle style = styleOf(book, sheet, addr);
        change(&style.borders);
        sheet.setStyleIdAt(addr, book.addStyle(style));
    };
    for (qint32 row = range.topLeft.row; row <= range.bottomRight.row; ++row) {
        for (qint32 col = range.topLeft.col; col <= range.bottomRight.col; ++col) {
            const bool firstCol = col == range.topLeft.col;
            const bool lastCol = col == range.bottomRight.col;
            const bool firstRow = row == range.topLeft.row;
            const bool lastRow = row == range.bottomRight.row;
            restyle({row, col}, [&](CellBorders *b) {
                if (plan.clearAll) {
                    *b = CellBorders();
                    return;
                }
                // A side is the outline's where the selection ends and an
                // inside line where it does not.
                const auto& left = firstCol ? plan.left : plan.insideVertical;
                const auto& right = lastCol ? plan.right : plan.insideVertical;
                const auto& top = firstRow ? plan.top : plan.insideHorizontal;
                const auto& bottom = lastRow ? plan.bottom : plan.insideHorizontal;
                if (left) b->left = *left;
                if (right) b->right = *right;
                if (top) b->top = *top;
                if (bottom) b->bottom = *bottom;
                if (plan.diagonalUp) setDiagonal(b, true, *plan.diagonalUp);
                if (plan.diagonalDown) setDiagonal(b, false, *plan.diagonalDown);
            });
        }
    }
    // The cells across the outline keep the same line on their facing side.
    const auto mirror = [&](const CellAddr &outside, const std::optional<BorderEdge> &edge, auto member) {
        if (outside.row < 0 || outside.col < 0 || outside.row >= Sheet::kMaxRows || outside.col >= Sheet::kMaxCols || (!edge && !plan.clearAll)) {
            return;
        }
        restyle(outside, [&](CellBorders *b) { (b->*member) = edge.value_or(none); });
    };
    for (qint32 row = range.topLeft.row; row <= range.bottomRight.row; ++row) {
        mirror({row, range.topLeft.col - 1}, plan.left, &CellBorders::right);
        mirror({row, range.bottomRight.col + 1}, plan.right, &CellBorders::left);
    }
    for (qint32 col = range.topLeft.col; col <= range.bottomRight.col; ++col) {
        mirror({range.topLeft.row - 1, col}, plan.top, &CellBorders::bottom);
        mirror({range.bottomRight.row + 1, col}, plan.bottom, &CellBorders::top);
    }
}

} // namespace

void SpreadsheetDocument::applyBorders(const CellRange &range, const BorderPlan &plan, const QString &undoText)
{
    applyBordersAreas({range}, plan, undoText);
}

void SpreadsheetDocument::applyBordersAreas(const QList<CellRange> &areas, const BorderPlan &borders, const QString &undoText)
{
    if (areas.isEmpty()) return;
    for (const auto &area : areas) if (!area.isValid() || area.bottomRight.row >= Sheet::kMaxRows || area.bottomRight.col >= Sheet::kMaxCols) return;
    WorkbookEditPlan plan;
    for (const auto index : editingSheets()) {
        plan.checks.append([index](const Workbook &book) { return protectedActionRefusal(book, index, book.sheetAt(index).protection().formatCells, QObject::tr("format cells")); });
        plan.writes.append([index, areas, borders](Workbook &book) {
            for (const auto &area : areas) bordersOnSheet(book, index, area, borders);
            return true;
        });
    }
    commitEditPlan(plan, undoText);
}

void SpreadsheetDocument::setSheetTabColor(qint32 index, const std::optional<StyleColor> &color)
{
    if (index < 0 || index >= m_workbook.sheetCount() || m_workbook.sheetAt(index).tabColor() == color) {
        return;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    m_workbook.sheetAt(index).setTabColor(color);
    pushUndo(before, color.has_value() ? tr("Tab colour") : tr("Clear tab colour"));
    setDirty(true);
    emit contentChanged();
    emit structureChanged(); // the tabs repaint
}

RichTextPtr SpreadsheetDocument::richTextAt(const CellAddr &addr) const
{
    const Cell *cell = m_workbook.sheetAt(m_activeSheet).cellAt(addr);
    return cell != nullptr ? cell->rich : nullptr;
}

void SpreadsheetDocument::pasteCellsWithFormats(const CellAddr &at, const QStringList &rows,
                                                const QList<QList<std::optional<CellStyle>>> &styles,
                                                const QList<QList<RichTextPtr>> &runs)
{
    if (rows.isEmpty() || !at.isValid()) {
        return;
    }
    qint32 width = 0;
    for (const QString &line : rows) {
        width = qMax(width, qint32(line.count(QLatin1Char('\t'))) + 1);
    }
    if (refuseCellEdit({at, {at.row + qint32(rows.size()) - 1, at.col + width - 1}})) {
        return;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    Sheet &sheet = m_workbook.sheetAt(m_activeSheet);
    QSet<CellKey> cleared;
    for (qsizetype r = 0; r < rows.size(); ++r) {
        const QStringList cells = rows.at(r).split(QLatin1Char('\t'));
        for (qsizetype c = 0; c < cells.size(); ++c) {
            const CellAddr target{at.row + qint32(r), at.col + qint32(c)};
            if (!cells.at(c).isEmpty()) {
                CalcEng::setTableAwareInput(m_workbook, m_activeSheet, target, cells.at(c));
            } else if (sheet.clearCell(target)) {
                const CellKey key(m_activeSheet, target.row, target.col);
                m_workbook.dependencies().updateCell(key, {});
                cleared.insert(key);
            }
            if (r < styles.size() && c < styles.at(r).size() && styles.at(r).at(c).has_value()) {
                sheet.setStyleIdAt(target, m_workbook.addStyle(*styles.at(r).at(c)));
            }
            if (r < runs.size() && c < runs.at(r).size() && runs.at(r).at(c) != nullptr) {
                static_cast<void>(m_workbook.setRichText(m_activeSheet, target, runs.at(r).at(c)));
            }
        }
    }
    if (!cleared.isEmpty()) {
        m_workbook.recalc(cleared);
        CalcEng::syncTableHeaders(m_workbook, m_activeSheet);
    }
    pushUndo(before, tr("Paste"));
    setDirty(true);
    emit contentChanged();
}

} // namespace QindaOffice::Apps::QindaCalc
