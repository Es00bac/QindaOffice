// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_objects.h"
#include "line_edits.h"
#include "structure_internal.h"
#include "workbook.h"
#include <algorithm>
namespace QindaOffice::Calc
{
qint32 StructureMath::lastOccupiedLine(const Workbook &book, qint32 sheet, bool rows)
{
    qint32 last = -1;
    for (auto it = book.sheetAt(sheet).cells().cbegin(); it != book.sheetAt(sheet).cells().cend(); ++it)
        if (it->hasFormula() || !isBlank(it->value))
            last = qMax(last, rows ? qint32(it.key() & 0xffffffffu) : qint32(it.key() >> 32));
    const auto &target = book.sheetAt(sheet);
    const auto position = [rows](quint64 key) { return rows ? qint32(key & 0xffffffffu) : qint32(key >> 32); };
    for (auto it = target.styleIds().cbegin(); it != target.styleIds().cend(); ++it)
        last = qMax(last, position(it.key()));
    const auto &defaults = rows ? target.rowStyleIds() : target.columnStyleIds();
    for (auto it = defaults.cbegin(); it != defaults.cend(); ++it)
        last = qMax(last, it.key());
    for (auto it = target.comments().cbegin(); it != target.comments().cend(); ++it)
        last = qMax(last, position(it.key()));
    for (const auto &comment : target.threadedComments().comments)
        last = qMax(last, rows ? comment.cell.row : comment.cell.col);
    const auto &sizes = rows ? target.rowHeights() : target.columnWidths();
    for (auto it = sizes.cbegin(); it != sizes.cend(); ++it)
        last = qMax(last, it.key());
    for (const auto &chart : book.charts)
        if (chart.sheet == sheet)
            last = qMax(last, rows ? chart.anchorRow : chart.anchorCol);
    for (const DrawingAnchor &image : drawingAnchors(book))
        if (image.sheet == sheet && image.placement != ImageSpec::Placement::Free) {
            last = qMax(last, rows ? image.anchorRow : image.anchorCol);
            if (image.placement == ImageSpec::Placement::MoveAndSize)
                last = qMax(last, rows ? image.endRow : image.endCol);
        }
    return last;
}
namespace
{
QList<QPair<qint32, qint32>> bandsOf(const QList<CellRange> &areas, bool rows)
{
    QList<QPair<qint32, qint32>> bands;
    for (const auto &area : areas)
        bands.append({rows ? area.topLeft.row : area.topLeft.col, rows ? area.bottomRight.row : area.bottomRight.col});
    std::sort(bands.begin(), bands.end());
    QList<QPair<qint32, qint32>> result;
    for (const auto &band : bands)
    {
        if (!result.isEmpty() && band.first <= result.last().second + 1)
            result.last().second = qMax(result.last().second, band.second);
        else
            result.append(band);
    }
    return result;
}
CellRange lineArea(qint32 first, qint32 last, bool rows)
{
    return rows ? CellRange{{first, 0}, {last, Sheet::kMaxCols - 1}}
                : CellRange{{0, first}, {Sheet::kMaxRows - 1, last}};
}
} // namespace
std::optional<LineEditPlan> planLineEdits(const Workbook &book, qint32 sheet, const QList<CellRange> &selection,
                                          bool rows, bool insert, bool below, QString *error)
{
    const auto fail = [error](const QString &why) -> std::optional<LineEditPlan>
    {
        if (error)
            *error = why;
        return std::nullopt;
    };
    if (sheet < 0 || sheet >= book.sheetCount() || selection.isEmpty())
        return fail(QStringLiteral("There are no rows or columns to edit."));
    for (const auto &area : selection)
        if (!area.isValid() || area.bottomRight.row >= Sheet::kMaxRows || area.bottomRight.col >= Sheet::kMaxCols)
            return fail(QStringLiteral("The edit is outside the worksheet."));
    LineEditPlan plan;
    plan.sheet = sheet;
    plan.sheetIdentity = book.sheetAt(sheet).identity();
    plan.revision = book.rangeRevision();
    plan.rows = rows;
    plan.insert = insert;
    const auto bands = bandsOf(selection, rows);
    for (const auto &[lo, hi] : bands) plan.areas.append(lineArea(lo, hi, rows));
    // Keep the original selection shape and order. A cell selection stays a
    // cell selection; callers expand header gestures to full lines beforehand.
    for (auto area : selection) {
        const auto first = rows ? area.topLeft.row : area.topLeft.col;
        qint32 offset = 0;
        for (const auto &[lo, hi] : bands) if (hi < first) offset += (insert ? 1 : -1) * (hi - lo + 1);
        if (rows) { area.topLeft.row += offset; area.bottomRight.row += offset; }
        else { area.topLeft.col += offset; area.bottomRight.col += offset; }
        plan.selectionAfter.append(area);
    }
    // Multiple individually legal insertions can overflow together. Stored
    // formatting and annotations count too, even if the cell has no value.
    if (insert)
    {
        const qint32 last = StructureMath::lastOccupiedLine(book, sheet, rows);
        qint64 at = last;
        for (const auto &[lo, hi] : bands)
            if (lo <= last)
                at += hi - lo + 1;
        if (last >= 0 && at >= (rows ? Sheet::kMaxRows : Sheet::kMaxCols))
            return fail(QStringLiteral("Cannot shift nonblank cells off of the worksheet."));
    }
    qint64 styled = 0;
    for (auto it = bands.crbegin(); it != bands.crend(); ++it)
    {
        const StructureEdit edit{rows ? (insert ? StructureOp::InsertRows : StructureOp::RemoveRows)
                                      : (insert ? StructureOp::InsertColumns : StructureOp::RemoveColumns),
                                 sheet, it->first, it->second - it->first + 1};
        if (const auto why = structureEditRefusal(book, edit); !why.isEmpty())
            return fail(why);
        plan.edits.append(edit);
        if (insert)
        {
            QString why;
            const auto formats =
                insertionFormats(book.sheetAt(sheet), lineArea(it->first, it->second, rows), rows, true, below, &why);
            if (!formats)
                return fail(why);
            styled += formats->explicitCellCount();
            if (styled > 4'000'000)
                return fail(QStringLiteral("The inserted formatting is too large"));
            plan.formats.append(*formats);
        }
    }
    // Keep the visible selection in bounds when blank trailing lines are
    // replaced.
    for (auto &area : plan.selectionAfter)
    {
        area.topLeft.row = qMin(area.topLeft.row, Sheet::kMaxRows - 1);
        area.bottomRight.row = qMin(area.bottomRight.row, Sheet::kMaxRows - 1);
        area.topLeft.col = qMin(area.topLeft.col, Sheet::kMaxCols - 1);
        area.bottomRight.col = qMin(area.bottomRight.col, Sheet::kMaxCols - 1);
    }
    return plan;
}
void applyLineEdits(Workbook &book, const LineEditPlan &plan)
{
    book.beginBulkLoad();
    for (qsizetype i = 0; i < plan.edits.size(); ++i)
    {
        applyStructureEdit(book, plan.edits.at(i));
        if (plan.insert)
            plan.formats.at(i).apply(book.sheetAt(plan.sheet));
    }
    book.endBulkLoad();
}
} // namespace QindaOffice::Calc
