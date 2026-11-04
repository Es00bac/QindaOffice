// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Home ▸ Find & Select ▸ Go To Special (M106, D-123): select the cells of a
// kind — notes, constants, formulas (by the type of result), blanks, the
// current region or array, the cells that hold an object, row or column
// differences, the precedents or dependents of a formula (direct, or every
// level), the last cell, visible cells only, cells with conditional formats
// or data validation (all, or the same as the active cell's).
//
// The search runs in the selection when it is more than one cell, else in
// the whole used range, as Excel's does. The answer is a list of rectangles
// (neighbouring cells merged) for the grid's multi-area selection.
//
// Precedents and dependents read calc_engine's dependency index: what a
// formula's references name — directly, or through every formula they in turn
// hold. Only cells of the active sheet can be selected, as in Excel.

#include "value.h"

#include <QList>
#include <QString>

namespace QindaOffice::Calc {

class Workbook;

enum class SelectKind {
    Notes,
    Constants,
    Formulas,
    Blanks,
    CurrentRegion,
    CurrentArray,
    Objects,
    RowDifferences,
    ColumnDifferences,
    Precedents,
    Dependents,
    LastCell,
    VisibleCellsOnly,
    ConditionalFormats,
    DataValidation,
};

struct GoToSpecial {
    SelectKind kind = SelectKind::Constants;
    // Constants and Formulas: the types of value that count.
    bool numbers = true;
    bool text = true;
    bool logicals = true;
    bool errors = true;
    // Precedents and Dependents: every level, not only direct.
    bool allLevels = false;
    // Conditional formats and Data validation: the same as the active cell's, not all.
    bool same = false;
};

struct GoToResult {
    bool ok = false;
    QString message;            // why nothing was selected ("No cells were found.")
    QList<CellRange> areas;     // the cells, as rectangles
    qint64 cellCount = 0;       // how many cells they hold
    bool truncated = false;     // more areas than a selection can hold: the first ones are given
};

// `selection` is the active sheet's selected areas (the last holding `active`).
[[nodiscard]] GoToResult goToSpecial(Workbook &book, qint32 sheet, const QList<CellRange> &selection, const CellAddr &active,
                                     const GoToSpecial &spec);

// A set of cells as rectangles: runs along rows, runs of the same columns in
// neighbouring rows merged into one block. For every command that selects cells.
[[nodiscard]] QList<CellRange> rectanglesOf(const QList<CellAddr> &cells);

inline constexpr qsizetype kMaxSelectionAreas = 2000;

} // namespace QindaOffice::Calc
