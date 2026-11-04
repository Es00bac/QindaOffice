// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Insert and Delete Cells with shifting, and moving a block of cells (M106,
// D-123): the structural edits that move PART of a sheet, where
// structure.h's move whole rows and columns. Everything that addresses the
// moved cells follows, by Excel's rules:
//  * a reference to a cell that moved moves with it; a range moves (or
//    grows, or shrinks) only when the shift affects the rows (columns) it
//    lies in as a whole — a range only partly inside the shifted stripe is
//    left alone, the way Excel decides;
//  * a reference into cells that are deleted, or overwritten by a move,
//    becomes #REF!;
//  * formats, notes, links, conditional formats and validations travel with
//    the cells, a rule's rectangle cut into the pieces that moved and those
//    that did not; named ranges, chart ranges and anchors, and formulas on
//    every sheet are rewritten.
// What cannot follow is refused BEFORE anything changes, in Excel's words:
// a table cut in two, a merged cell cut in two, part of an array formula, a
// PivotTable, a data table, rules QindaCalc keeps as written, cells pushed
// off the edge of the sheet.
//
// AGENT-CONTRACT: callers own undo (calc_undo.h snapshots). The apply
// functions assume the refusal function answered an empty string for the
// same arguments.

#include "value.h"

#include <QString>

namespace QindaOffice::Calc {

class Workbook;

// What Insert / Delete does to the cells around the block: Insert pushes the
// cells at and beyond the block right (down) by its width (height); Delete
// pulls the cells beyond the block left (up) over it.
enum class CellShiftKind { InsertRight, InsertDown, DeleteLeft, DeleteUp };

struct CellShiftEdit {
    qint32 sheet = 0;
    CellRange block;
    CellShiftKind kind = CellShiftKind::InsertRight;
};

// Why the edit cannot be done, in Excel's words; empty when it can.
[[nodiscard]] QString cellShiftRefusal(const Workbook &book, const CellShiftEdit &edit);
void applyCellShift(Workbook &book, const CellShiftEdit &edit);

// A block of cells moved within a workbook (drag and drop, a cut pasted by moving):
// everything in `from` lands with its top-left at `to`, the cells it covers
// there are overwritten, the vacated cells are empty.
struct CellMove {
    qint32 sheet = 0;
    CellRange from;
    CellAddr to;
    qint32 targetSheet = -1; // -1: same sheet; otherwise a sheet in this workbook
};
// UI-only protection exemptions are explicit, per sheet, supplied only by
// an authorized macro session. Cell-content authorization remains the caller's.
[[nodiscard]] QString cellMoveRefusal(const Workbook &book, const CellMove &move,
                                      bool sourceInterfaceOnly = false, bool targetInterfaceOnly = false);
void applyCellMove(Workbook &book, const CellMove &move);

} // namespace QindaOffice::Calc
