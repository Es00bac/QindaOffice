// SPDX-License-Identifier: GPL-3.0-or-later
// Shared preflight/authorization and one commit over the whole sheet group.
#include "spreadsheet_document.h"
#include "calc_paste_plan.h"
#include "calc_clip_block.h"
namespace QindaOffice::Apps::QindaCalc {
PasteOutcome SpreadsheetDocument::pasteClip(const ClipBlock &clip, const CalcEng::CellRange &target,
                                            const PasteOptions &options)
{
    WorkbookEditPlan plan;
    for (const auto sheet : editingSheets()) appendPastePlan(plan, sheet, target, clip, options, clipDocumentId(this));
    PasteOutcome outcome;
    outcome.ok = commitEditPlan(plan, tr("Paste"), &outcome.refusal);
    if (outcome.ok) outcome.area = pasteArea(clip, target, options);
    return outcome;
}
} // namespace QindaOffice::Apps::QindaCalc
