// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "insertion_formats.h"
#include "range_revision.h"
namespace QindaOffice::Calc
{
class Workbook;
struct LineEditPlan
{
    qint32 sheet = -1;
    QUuid sheetIdentity;
    RangeRevision revision;
    bool rows = true, insert = true;
    QList<StructureEdit> edits;      // descending original coordinates, no overlaps
    QList<InsertionFormats> formats; // same order, for insertion only
    QList<CellRange> areas;          // full lines, ascending, for authorization
    QList<CellRange> selectionAfter;
};
// Projects every selected area to whole rows/columns and coalesces overlapping
// or adjacent bands. Pure preflight: no workbook writes, recalculation or UDFs.
// Nullopt with error on invalid bounds, partial arrays/Pivots/data tables,
// cumulative overflow or an oversized explicit-format expansion.
[[nodiscard]] std::optional<LineEditPlan> planLineEdits(const Workbook &, qint32 sheet,
                                                        const QList<CellRange> &selection, bool rows, bool insert,
                                                        bool copyFromBelow = false, QString *error = nullptr);
// Caller owns protection, undo and plan freshness. Applies the whole plan and
// recalculates once. May be nested inside an outer workbook bulk operation.
void applyLineEdits(Workbook &, const LineEditPlan &);
} // namespace QindaOffice::Calc
