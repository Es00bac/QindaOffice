// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Formula auditing's questions (M104, D-121): what a formula reads, what
// reads a cell, and the arrows Trace Precedents / Trace Dependents / Trace
// Error draw from the answers. Pure queries over the workbook's formulas and
// its dependency index; the app draws what they return.
//
// AGENT-CONTRACT (with apps/qindacalc calc_formulas_audit.cpp and the grid's
// audit overlay): an arrow runs from a precedent (a cell, or the range a
// formula reads) to the cell with the formula. `Level` counts as Excel's
// repeated commands do: level 1 is the direct precedents or dependents,
// level 2 adds theirs, and so on. A precedent on another sheet is drawn as
// Excel draws it, from a worksheet icon (the arrow is `otherSheet`).

#include "workbook.h"

#include <QList>

namespace QindaOffice::Calc {

// The ranges the formula in `cell` reads, in reading order — what Trace
// Precedents follows. A name or a structured reference is expanded to the
// cells it stands for; a whole column or row is cut to the sheet's used
// extent; the cell's own array block and spill are not precedents. Empty for
// a cell that holds no formula.
[[nodiscard]] QVector<DepTarget> precedentsOf(const Workbook &book, const CellKey &cell);

// The formula cells that read `cell` (directly), in sheet, row, column order.
[[nodiscard]] QVector<CellKey> dependentsOfCell(const Workbook &book, const CellKey &cell);

struct AuditArrow {
    qint32 fromSheet = 0;
    CellRange from;       // the precedent: a cell, or the range read
    CellKey to;           // the cell with the formula
    bool error = false;   // the precedent shows an error value: Excel draws it red
    bool otherSheet = false; // from and to are on different sheets
    bool operator==(const AuditArrow &) const = default;
};

// The arrows of tracing `root` back `level` steps: the precedents of the
// cell, then (level 2) of those that hold formulas, and so on. Each arrow
// once. `root` itself need not hold a formula (then there are none).
[[nodiscard]] QList<AuditArrow> tracePrecedents(const Workbook &book, const CellKey &root, int level);

// The same forward: the arrows to the cells that read `root`, then those that
// read them. An arrow's `from` is the cell being read.
[[nodiscard]] QList<AuditArrow> traceDependents(const Workbook &book, const CellKey &root, int level);

// Trace Error: when `root` shows an error value, the arrows from every
// precedent along the chain that carries the error back to its source (the
// precedents that show an error are followed; the others get an arrow but
// are not followed). Empty when `root` shows no error. `*source` receives the
// cells at the end of the chain — formula cells none of whose precedents
// show an error, or cells that hold the error as a value.
[[nodiscard]] QList<AuditArrow> traceError(const Workbook &book, const CellKey &root, QList<CellKey> *source = nullptr);

// How deep the chain behind `root` goes: the largest level at which
// tracePrecedents (or traceDependents) still adds an arrow. 0 when there is
// nothing to trace.
[[nodiscard]] int precedentDepth(const Workbook &book, const CellKey &root);
[[nodiscard]] int dependentDepth(const Workbook &book, const CellKey &root);

// A sheet's used extent: the bottom-right corner of its cells (invalid when
// it has none).
[[nodiscard]] CellRange usedExtent(const Workbook &book, qint32 sheet);

} // namespace QindaOffice::Calc
