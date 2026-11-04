// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_format_plan.h"
#include "calc_edit_plan.h"
#include "range_math.h"
#include <algorithm>

namespace QindaOffice::Apps::QindaCalc
{
using namespace CalcEng;
namespace
{
QList<CellRange> formatAreas(QList<CellRange> areas, LineKind kind)
{
    for (auto &area : areas)
    {
        if (!area.isValid())
            continue; // keep invalid inputs for the guard
        if (kind == LineKind::Rows)
        {
            area.topLeft.col = 0;
            area.bottomRight.col = Sheet::kMaxCols - 1;
        }
        if (kind == LineKind::Columns)
        {
            area.topLeft.row = 0;
            area.bottomRight.row = Sheet::kMaxRows - 1;
        }
    }
    return areas;
}
QList<CellRange> styleUnion(QList<CellRange> areas)
{
    // Larger rectangles first keeps a whole-sheet/whole-line default sparse
    // when the selection also contains cells already covered by that default.
    std::stable_sort(areas.begin(), areas.end(),
                     [](const auto &a, const auto &b) { return a.cellCount() > b.cellCount(); });
    QList<CellRange> result;
    for (const auto &area : areas)
    {
        QList<CellRange> rest{area};
        for (const auto &prior : result)
            rest = subtractRange(rest, prior);
        result.append(rest);
    }
    return result;
}
void editSheetStyles(Workbook &book, qint32 index, const CellRange &area, const CellFormatEdit &edit)
{
    auto &sheet = book.sheetAt(index);
    const bool rows = area.topLeft.col == 0 && area.bottomRight.col == Sheet::kMaxCols - 1;
    const bool columns = area.topLeft.row == 0 && area.bottomRight.row == Sheet::kMaxRows - 1;
    if (!edit.usesCellValues)
    {
        editUniformStyles(book, index, area, [&](CellStyle &s) { edit.style(sheet, &s, -1, -1); });
        return;
    }
    if (!rows && !columns)
    {
        editStyles(book, index, area, LineKind::Cells,
                   [&](CellStyle *s, qint32 r, qint32 c) { edit.style(sheet, s, r, c); });
        return;
    }
    // A General number's decimal count depends on its cached value, even if
    // it has no own style. Save effective formats BEFORE editing defaults so
    // occupied cells get one adjustment, never an adjustment of a new default.
    QList<QPair<CellAddr, CellStyle>> occupied;
    for (auto it = sheet.cells().cbegin(); it != sheet.cells().cend(); ++it)
    {
        const CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
        if (!area.contains(at))
            continue;
        const auto *old = book.style(sheet.styleIdAt(at));
        auto style = old ? *old : CellStyle{};
        edit.style(sheet, &style, at.row, at.col);
        occupied.append({at, style});
    }
    editUniformStyles(book, index, area, [&](CellStyle &s) { edit.style(sheet, &s, -1, -1); });
    for (const auto &[at, style] : occupied)
        sheet.setStyleIdAt(at, book.addStyle(style));
}
bool editMerges(Sheet &sheet, const QList<CellRange> &areas, bool merge)
{
    const auto before = sheet.merges();
    auto after = before;
    for (const auto &area : areas)
    {
        if (merge && area.cellCount() < 2)
            continue;
        after.removeIf([&](const CellRange &old) { return rangesOverlap(old, area); });
        if (merge)
            after.append(area);
    }
    if (after == before)
        return false;
    sheet.replaceContents(sheet.cells(), sheet.styleIds(), sheet.columnWidths(), sheet.rowHeights(), after);
    return true;
}
} // namespace

void appendFormatEdit(WorkbookEditPlan &plan, qint32 index, const QList<CellRange> &selection, LineKind kind,
                      const CellFormatEdit &edit)
{
    if (selection.isEmpty() || (!edit.style && !edit.borders && !edit.merge))
        return;
    const auto areas = formatAreas(selection, kind);
    const auto styles = styleUnion(areas);
    plan.checks.append(
        [index, selection, areas, styles, edit](const Workbook &book)
        {
            for (const auto &area : selection)
                if (!area.isValid() || area.bottomRight.row >= Sheet::kMaxRows ||
                    area.bottomRight.col >= Sheet::kMaxCols)
                    return QObject::tr("The formatting selection is outside the worksheet.");
            const auto &sheet = book.sheetAt(index);
            if (sheet.isChartSheet())
                return QObject::tr("A chart sheet has no cells to format.");
            const auto denied = protectedActionRefusal(
                book, index, edit.touchesProtection || sheet.protection().formatCells, QObject::tr("format cells"));
            if (!denied.isEmpty())
                return denied;
            if (edit.style)
            {
                const auto expansion = formatExpansionRefusal(book, index, styles);
                if (!expansion.isEmpty())
                    return expansion;
            }
            if (edit.borders)
            {
                qint64 count = 0;
                for (const auto &area : areas)
                {
                    count += area.cellCount();
                    if (count > 4'000'000)
                        return QObject::tr("These borders would create too many explicit cell formats.");
                }
            }
            return QString();
        });
    plan.writes.append(
        [index, areas, styles, edit](Workbook &book)
        {
            if (edit.style)
                for (const auto &area : styles)
                    editSheetStyles(book, index, area, edit);
            if (edit.borders)
                for (const auto &area : areas)
                    bordersOnSheet(book, index, area, *edit.borders);
            const bool merged = edit.merge && editMerges(book.sheetAt(index), areas, *edit.merge);
            return bool(edit.style) || edit.borders.has_value() || merged;
        });
}

bool SpreadsheetDocument::editCellFormats(const QList<CellRange> &areas, LineKind kind, const CellFormatEdit &edit,
                                          const QString &text, QString *error)
{
    WorkbookEditPlan plan;
    for (const auto index : editingSheets())
        appendFormatEdit(plan, index, areas, kind, edit);
    return commitEditPlan(plan, text, error);
}
} // namespace QindaOffice::Apps::QindaCalc
