// SPDX-License-Identifier: GPL-3.0-or-later
// A filter through a structural edit (structure_internal.h, M108, D-125): its
// range follows the rows and columns it covers, its column criteria stay with
// their columns (inserting a column inside the range moves the criteria to
// its right along, removing one drops its criteria), and the sort state's
// ranges move with the cells they name.

#include "structure_internal.h"

#include "sheet_rules.h"

namespace QindaOffice::Calc::StructureMath {

namespace {

std::optional<CellRange> movedRangeOf(CellRange range, const StructureEdit &edit)
{
    const Band band = bandOf(edit);
    const bool rows = editsRows(edit);
    qint32 lo = rows ? range.topLeft.row : range.topLeft.col;
    qint32 hi = rows ? range.bottomRight.row : range.bottomRight.col;
    if (!movedSpan(lo, hi, band)) {
        return std::nullopt;
    }
    (rows ? range.topLeft.row : range.topLeft.col) = lo;
    (rows ? range.bottomRight.row : range.bottomRight.col) = hi;
    return range;
}

} // namespace

QMap<qint32, FilterColumn> movedFilterColumns(const QMap<qint32, FilterColumn> &columns, qint32 oldFirstColumn,
                                              qint32 newFirstColumn, const StructureEdit &edit)
{
    if (editsRows(edit)) {
        return columns;
    }
    const Band band = bandOf(edit);
    QMap<qint32, FilterColumn> out;
    for (auto it = columns.constBegin(); it != columns.constEnd(); ++it) {
        const qint32 moved = movedIndex(oldFirstColumn + it.key(), band);
        if (moved >= 0) {
            out.insert(moved - newFirstColumn, it.value());
        }
    }
    return out;
}

std::optional<SortState> movedSortState(const std::optional<SortState> &state, const StructureEdit &edit)
{
    if (!state.has_value()) {
        return std::nullopt;
    }
    SortState out = *state;
    const std::optional<CellRange> ref = movedRangeOf(state->ref, edit);
    if (!ref.has_value()) {
        return std::nullopt;
    }
    out.ref = *ref;
    out.conditions.clear();
    for (SortCondition condition : state->conditions) {
        if (const std::optional<CellRange> key = movedRangeOf(condition.ref, edit)) {
            condition.ref = *key;
            out.conditions.append(condition);
        }
    }
    if (out.conditions.isEmpty()) {
        return std::nullopt;
    }
    return out;
}

AutoFilter movedAutoFilter(const AutoFilter &filter, const StructureEdit &edit)
{
    AutoFilter out = filter;
    if (filter.range.isValid()) {
        const std::optional<CellRange> range = movedRangeOf(filter.range, edit);
        if (!range.has_value()) {
            return AutoFilter{}; // the whole filtered list went with the band
        }
        out.range = *range;
        out.columns = movedFilterColumns(filter.columns, filter.range.topLeft.col, range->topLeft.col, edit);
        if (!editsRows(edit)) {
            const Band band = bandOf(edit);
            out.allowed.clear();
            for (auto it = filter.allowed.constBegin(); it != filter.allowed.constEnd(); ++it) {
                const qint32 moved = movedIndex(it.key(), band);
                if (moved >= 0) {
                    out.allowed.insert(moved, it.value());
                }
            }
        }
    }
    out.sortState = movedSortState(filter.sortState, edit);
    return out;
}

} // namespace QindaOffice::Calc::StructureMath
