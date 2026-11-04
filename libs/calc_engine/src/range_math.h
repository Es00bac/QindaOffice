// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Rectangle arithmetic shared by the edits that move or copy blocks of
// cells (M106, D-123): paste, fill, Insert / Delete Cells, drag and drop.
// A rule (conditional format, validation) is a set of rectangles; moving or
// overwriting part of the sheet means cutting rectangles apart and putting
// the pieces back, and these are the pieces' arithmetic. Header only, no
// state.

#include "value.h"

#include <QList>

#include <algorithm>
#include <optional>

namespace QindaOffice::Calc {

[[nodiscard]] inline bool rangesOverlap(const CellRange &a, const CellRange &b)
{
    return a.topLeft.row <= b.bottomRight.row && a.bottomRight.row >= b.topLeft.row
        && a.topLeft.col <= b.bottomRight.col && a.bottomRight.col >= b.topLeft.col;
}

[[nodiscard]] inline bool rangeContains(const CellRange &outer, const CellRange &inner)
{
    return outer.contains(inner.topLeft) && outer.contains(inner.bottomRight);
}

[[nodiscard]] inline std::optional<CellRange> intersectRanges(const CellRange &a, const CellRange &b)
{
    if (!rangesOverlap(a, b)) {
        return std::nullopt;
    }
    return CellRange{{std::max(a.topLeft.row, b.topLeft.row), std::max(a.topLeft.col, b.topLeft.col)},
                     {std::min(a.bottomRight.row, b.bottomRight.row), std::min(a.bottomRight.col, b.bottomRight.col)}};
}

[[nodiscard]] inline CellRange translatedRange(const CellRange &range, qint32 dr, qint32 dc)
{
    return {{range.topLeft.row + dr, range.topLeft.col + dc}, {range.bottomRight.row + dr, range.bottomRight.col + dc}};
}

// What is left of `from` once `cut` is taken out: up to four rectangles (the
// rows above, below, then the columns left and right of the cut), none
// overlapping another.
[[nodiscard]] inline QList<CellRange> subtractRange(const CellRange &from, const CellRange &cut)
{
    const std::optional<CellRange> inside = intersectRanges(from, cut);
    if (!inside.has_value()) {
        return {from};
    }
    QList<CellRange> out;
    if (inside->topLeft.row > from.topLeft.row) {
        out.append(CellRange{from.topLeft, {inside->topLeft.row - 1, from.bottomRight.col}});
    }
    if (inside->bottomRight.row < from.bottomRight.row) {
        out.append(CellRange{{inside->bottomRight.row + 1, from.topLeft.col}, from.bottomRight});
    }
    if (inside->topLeft.col > from.topLeft.col) {
        out.append(CellRange{{inside->topLeft.row, from.topLeft.col}, {inside->bottomRight.row, inside->topLeft.col - 1}});
    }
    if (inside->bottomRight.col < from.bottomRight.col) {
        out.append(CellRange{{inside->topLeft.row, inside->bottomRight.col + 1}, {inside->bottomRight.row, from.bottomRight.col}});
    }
    return out;
}

// The same for a list of rectangles.
[[nodiscard]] inline QList<CellRange> subtractRange(const QList<CellRange> &from, const CellRange &cut)
{
    QList<CellRange> out;
    for (const CellRange &range : from) {
        out += subtractRange(range, cut);
    }
    return out;
}

// True when every cell of `range` lies in one of `areas`.
[[nodiscard]] inline bool coveredBy(const CellRange &range, const QList<CellRange> &areas)
{
    QList<CellRange> rest{range};
    for (const CellRange &area : areas) {
        rest = subtractRange(rest, area);
        if (rest.isEmpty()) {
            return true;
        }
    }
    return rest.isEmpty();
}

} // namespace QindaOffice::Calc
