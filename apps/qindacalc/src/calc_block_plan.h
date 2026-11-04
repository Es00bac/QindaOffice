// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "calc_edit_plan.h"
#include "cell_paste.h"
#include "structure_cells.h"
namespace QindaOffice::Apps::QindaCalc
{
// All preparation is detached, with calculation suppressed. Writes only use
// the post-authorization plans captured by the latest check pass.
void appendCellShift(WorkbookEditPlan &, const CalcEng::CellShiftEdit &);
void appendInsertedCopy(WorkbookEditPlan &, qint32 sheet, const CalcTransfer::ClipBlock &, const CalcEng::CellAddr &,
                        CalcEng::CellShiftKind, const QString &documentId);
void appendCellMove(WorkbookEditPlan &, const CalcEng::CellMove &, std::optional<CalcEng::CellShiftKind> insert);
} // namespace QindaOffice::Apps::QindaCalc
