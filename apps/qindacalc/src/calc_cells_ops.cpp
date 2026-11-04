// SPDX-License-Identifier: GPL-3.0-or-later
// Block operations prepare all grouped targets before one structural commit.
#include "calc_block_plan.h"
#include "calc_clip_block.h"
#include "calc_paste_plan.h"
#include "spreadsheet_document.h"
namespace QindaOffice::Apps::QindaCalc
{
using namespace CalcEng;

bool SpreadsheetDocument::insertCells(const CellRange &block, CellShiftKind kind)
{
    if (!block.isValid() || (kind != CellShiftKind::InsertRight && kind != CellShiftKind::InsertDown))
        return false;
    WorkbookEditPlan plan;
    for (const auto index : editingSheets())
        appendCellShift(plan, {index, block, kind});
    return commitEditPlan(plan, tr("Insert cells"));
}
bool SpreadsheetDocument::deleteCells(const CellRange &block, CellShiftKind kind)
{
    if (!block.isValid() || (kind != CellShiftKind::DeleteLeft && kind != CellShiftKind::DeleteUp))
        return false;
    WorkbookEditPlan plan;
    for (const auto index : editingSheets())
        appendCellShift(plan, {index, block, kind});
    return commitEditPlan(plan, tr("Delete cells"));
}
bool SpreadsheetDocument::insertClipCells(const ClipBlock &clip, const CellAddr &at, CellShiftKind kind)
{
    if (clip.isEmpty() || !at.isValid() || (kind != CellShiftKind::InsertRight && kind != CellShiftKind::InsertDown))
        return false;
    WorkbookEditPlan plan;
    for (const auto index : editingSheets())
        appendInsertedCopy(plan, index, clip, at, kind, clipDocumentId(this));
    return commitEditPlan(plan, clip.cut ? tr("Insert cut cells") : tr("Insert copied cells"));
}
bool SpreadsheetDocument::moveCells(const CellRange &from, const CellAddr &to, bool copy, bool insert,
                                    std::optional<CellShiftKind> insertKind, const std::function<bool()> &confirmMove)
{
    if (!from.isValid() || !to.isValid() || to == from.topLeft)
        return false;
    if (from.bottomRight.row >= Sheet::kMaxRows || from.bottomRight.col >= Sheet::kMaxCols ||
        qint64(to.row) + from.bottomRight.row - from.topLeft.row >= Sheet::kMaxRows ||
        qint64(to.col) + from.bottomRight.col - from.topLeft.col >= Sheet::kMaxCols) {
        emit editRefused(tr("The cells would run past the end of the worksheet."));
        return false;
    }
    const auto kind = insertKind.value_or(qAbs(to.col - from.topLeft.col) > qAbs(to.row - from.topLeft.row)
                                              ? CellShiftKind::InsertRight
                                              : CellShiftKind::InsertDown);
    WorkbookEditPlan plan;
    for (const auto index : editingSheets()) {
        if (copy) {
            const auto clip =
                CalcTransfer::captureClip(m_workbook, index, from, ClipShape::Cells, clipDocumentId(this));
            if (insert)
                appendInsertedCopy(plan, index, clip, to, kind, clipDocumentId(this));
            else
                appendPastePlan(plan, index, {to, to}, clip, {}, clipDocumentId(this));
        } else
            appendCellMove(plan, {index, from, to}, insert ? std::optional<CellShiftKind>(kind) : std::nullopt);
    }
    if (confirmMove)
        plan.validate = [this, confirmMove] {
            if (confirmMove())
                return true;
            emit editRefused(tr("The cut source changed before the move could complete."));
            return false;
        };
    return commitEditPlan(plan, copy ? (insert ? tr("Insert copied cells") : tr("Copy cells"))
                                     : (insert ? tr("Insert moved cells") : tr("Move cells")));
}
bool SpreadsheetDocument::moveCellsFromSheet(qint32 sourceSheet, const CellRange &from, const CellAddr &to,
                                             std::optional<CellShiftKind> insert,
                                             const std::function<bool()> &confirmMove)
{
    if (sourceSheet == m_activeSheet)
        return moveCells(from, to, false, insert.has_value(), insert, confirmMove);
    // A pending Cut still describes one source sheet. Do not infer a different
    // group or silently turn that one-sheet capability into a grouped deletion.
    if (isGrouped()) {
        emit editRefused(tr("Ungroup the worksheets before moving cut cells."));
        return false;
    }
    WorkbookEditPlan plan;
    appendCellMove(plan, {sourceSheet, from, to, m_activeSheet}, insert);
    if (confirmMove)
        plan.validate = [this, confirmMove] {
            if (confirmMove())
                return true;
            emit editRefused(tr("The cut source changed before the move could complete."));
            return false;
        };
    return commitEditPlan(plan, insert ? tr("Insert cut cells") : tr("Move cells"));
}
} // namespace QindaOffice::Apps::QindaCalc
