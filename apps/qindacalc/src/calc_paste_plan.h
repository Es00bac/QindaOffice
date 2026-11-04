// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "calc_edit_plan.h"
#include "cell_paste.h"
namespace QindaOffice::Apps::QindaCalc
{
// Appends a detached source and a prepared write. On each check pass the
// immutable preparation is replaced, so the write uses post-prompt metadata.
// Multiple requests in one sheet must have disjoint destinations and compatible
// source author identities; AutoFill derives them all from one source clip.
void appendPastePlan(WorkbookEditPlan &, qint32 sheet, const QindaOffice::Calc::CellRange &target,
                     const QindaOffice::CalcTransfer::ClipBlock &, const QindaOffice::CalcTransfer::PasteOptions &,
                     const QString &documentId);
} // namespace QindaOffice::Apps::QindaCalc
