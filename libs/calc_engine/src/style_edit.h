// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Editing the formats of a range of cells (M107, D-124): the one routine every
// format command goes through, so a selection made of whole rows or whole
// columns is formatted the way Excel formats it — the row's (column's) default
// format is edited, so a cell nobody formatted alone takes it, and so does one
// typed there later — instead of writing a style into a million cells.
//
//  * Cells: every cell of the range takes the edit (a cell with no format of
//    its own starts from its row's, then its column's, as it is shown).
//  * Rows / Columns: the selected lines' default formats are edited and so is
//    every cell the lines hold with a format of its own. Where a line crosses a
//    line of the other axis that has a default format of its own — a formatted
//    column under a formatted row — the cell at the crossing gets a format of
//    its own, the edit laid over what it showed, so the latest format wins there
//    as it does in Excel.
//
// Callers own undo (a snapshot around the call). Qt Core only.

#include "named_styles.h"
#include "value.h"

#include <functional>

namespace QindaOffice::Calc {

class Workbook;

enum class LineKind { Cells, Rows, Columns };

// The edit of one cell format: `row` and `col` are the cell's position, -1 where the
// format is a line's default (a row's has no column, a column's no row).
using StyleEditFn = std::function<void(CellStyle *style, qint32 row, qint32 col)>;

void editStyles(Workbook &book, qint32 sheet, const CellRange &range, LineKind kind, const StyleEditFn &edit);

// Coordinate-independent edit, with a sparse whole-sheet path. Caller validates
// area size/crossing expansion before invoking; no Undo or recalculation here.
void editUniformStyles(Workbook &, qint32 sheet, const CellRange &, const std::function<void(CellStyle &)> &);

// Applies named style `index` to the range (appliedNamedStyle on each format).
void applyNamedStyleToRange(Workbook &book, qint32 sheet, const CellRange &range, LineKind kind, qint32 index);

} // namespace QindaOffice::Calc
