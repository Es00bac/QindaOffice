// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetDocument's Paste Special (M106, D-123): the clipboard's block
// written into the active sheet as ONE undo step, after the protection and
// structure guards every cell edit asks (calc_table_ops.cpp).

#include "spreadsheet_document.h"

#include "calc_paste.h"
#include "calc_undo.h"

#include "sheet.h"

namespace QindaOffice::Apps::QindaCalc {

PasteOutcome SpreadsheetDocument::pasteClip(const ClipBlock &clip, const CalcEng::CellRange &target,
                                            const PasteOptions &options)
{
    PasteOutcome outcome;
    if (!m_groupReplay && isGrouped() && groupedSheets().contains(m_activeSheet)) {
        // Grouped sheets: the paste lands on every one; the active sheet's answer is the answer.
        PasteOutcome first;
        bool got = false;
        replayOnGroup([&] {
            const PasteOutcome here = pasteClip(clip, target, options);
            if (!got) {
                first = here;
                got = true;
            }
        }, tr("Paste"));
        return first;
    }
    if (clip.isEmpty() || !target.isValid()) {
        outcome.refusal = tr("There is nothing to paste.");
        return outcome;
    }
    const CalcEng::CellRange area = pasteArea(clip, target, options);
    if (area.bottomRight.row >= CalcEng::Sheet::kMaxRows || area.bottomRight.col >= CalcEng::Sheet::kMaxCols) {
        outcome.refusal = tr("The pasted cells would run past the end of the sheet.");
        emit editRefused(outcome.refusal);
        return outcome;
    }
    // The guards a typed edit meets: a chart sheet, a PivotTable's output, part
    // of an array or a data table, locked cells of a protected sheet.
    const auto protection = m_workbook.sheetAt(m_activeSheet).protection();
    if (m_workbook.sheetAt(m_activeSheet).isChartSheet()) {
        outcome.refusal = tr("A chart sheet has no cells to paste into."); emit editRefused(outcome.refusal); return outcome;
    }
    if ((options.what == PasteWhat::ColumnWidths && refuseOnProtectedSheet(protection.formatColumns, tr("paste column widths")))
        || (options.what == PasteWhat::Validation && refuseOnProtectedSheet(true, tr("change data validation")))
        || (options.what == PasteWhat::Formats && refuseOnProtectedSheet(protection.formatCells, tr("paste cell formats")))
        || (options.what != PasteWhat::Formats && options.what != PasteWhat::ColumnWidths && refuseCellEdit(area))) {
        return outcome;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    outcome = pasteClipInto(m_workbook, m_activeSheet, target, clip, options, ClipBlock::idOf(this));
    if (!outcome.ok) {
        emit editRefused(outcome.refusal);
        return outcome;
    }
    pushUndo(before, tr("Paste"));
    setDirty(true);
    emit contentChanged();
    return outcome;
}

} // namespace QindaOffice::Apps::QindaCalc
