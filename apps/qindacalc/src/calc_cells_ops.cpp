// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetDocument's Insert / Delete Cells, drag and drop, and Insert
// Copied / Cut Cells (M106, D-123): the engine's structure_cells.h inside one
// undo step, after the protection guards. A refusal (the engine's words for a
// table or merged cell cut in two, part of an array, the edge of the sheet…)
// leaves the sheet as it was.

#include "spreadsheet_document.h"

#include "calc_clip_block.h"
#include "calc_paste.h"
#include "calc_undo.h"

#include "range_math.h"
#include "sheet.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

bool SpreadsheetDocument::insertCells(const CellRange &block, CellShiftKind kind)
{
    if (!block.isValid() || (kind != CellShiftKind::InsertRight && kind != CellShiftKind::InsertDown)) {
        return false;
    }
    bool first = false;
    bool got = false;
    if (replayOnGroup([&] {
            const bool here = insertCells(block, kind);
            if (!got) {
                first = here;
                got = true;
            }
        }, tr("Insert cells"))) {
        return first; // on every grouped sheet (M106); the sheet on show answers
    }
    const SheetProtection &protection = m_workbook.sheetAt(m_activeSheet).protection();
    if (refuseOnProtectedSheet(kind == CellShiftKind::InsertRight ? protection.insertColumns : protection.insertRows, tr("insert cells"))) {
        return false;
    }
    const CellShiftEdit edit{m_activeSheet, block, kind};
    if (const QString why = cellShiftRefusal(m_workbook, edit); !why.isEmpty()) {
        emit editRefused(why);
        return false;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    applyCellShift(m_workbook, edit);
    pushUndo(before, tr("Insert cells"));
    setDirty(true);
    emit contentChanged();
    return true;
}

bool SpreadsheetDocument::deleteCells(const CellRange &block, CellShiftKind kind)
{
    if (!block.isValid() || (kind != CellShiftKind::DeleteLeft && kind != CellShiftKind::DeleteUp)) {
        return false;
    }
    bool first = false;
    bool got = false;
    if (replayOnGroup([&] {
            const bool here = deleteCells(block, kind);
            if (!got) {
                first = here;
                got = true;
            }
        }, tr("Delete cells"))) {
        return first; // on every grouped sheet (M106); the sheet on show answers
    }
    const SheetProtection &protection = m_workbook.sheetAt(m_activeSheet).protection();
    if (refuseOnProtectedSheet(kind == CellShiftKind::DeleteLeft ? protection.deleteColumns : protection.deleteRows, tr("delete cells"))
        || refuseLockedCells(block)) {
        return false;
    }
    const CellShiftEdit edit{m_activeSheet, block, kind};
    if (const QString why = cellShiftRefusal(m_workbook, edit); !why.isEmpty()) {
        emit editRefused(why);
        return false;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    applyCellShift(m_workbook, edit);
    pushUndo(before, tr("Delete cells"));
    setDirty(true);
    emit contentChanged();
    return true;
}

bool SpreadsheetDocument::insertClipCells(const ClipBlock &clip, const CellAddr &at, CellShiftKind kind)
{
    if (clip.isEmpty() || !at.isValid() || (kind != CellShiftKind::InsertRight && kind != CellShiftKind::InsertDown)) {
        return false;
    }
    bool first = false;
    bool got = false;
    if (replayOnGroup([&] {
            const bool here = insertClipCells(clip, at, kind);
            if (!got) {
                first = here;
                got = true;
            }
        }, tr("Insert cells"))) {
        return first; // on every grouped sheet (M106); the sheet on show answers
    }
    const PasteOptions options;
    const CellRange area = pasteArea(clip, {at, at}, options);
    if (area.bottomRight.row >= Sheet::kMaxRows || area.bottomRight.col >= Sheet::kMaxCols) {
        emit editRefused(tr("The pasted cells would run past the end of the sheet."));
        return false;
    }
    const SheetProtection &protection = m_workbook.sheetAt(m_activeSheet).protection();
    if (refuseOnProtectedSheet(kind == CellShiftKind::InsertRight ? protection.insertColumns : protection.insertRows, tr("insert cells"))) {
        return false;
    }
    const CellShiftEdit edit{m_activeSheet, area, kind};
    if (const QString why = cellShiftRefusal(m_workbook, edit); !why.isEmpty()) {
        emit editRefused(why);
        return false;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    applyCellShift(m_workbook, edit);
    const PasteOutcome outcome = pasteClipInto(m_workbook, m_activeSheet, {at, at}, clip, options, ClipBlock::idOf(this));
    if (!outcome.ok) {
        restoreSnapshot(&m_workbook, before);
        emit editRefused(outcome.refusal);
        return false;
    }
    pushUndo(before, clip.cut ? tr("Insert cut cells") : tr("Insert copied cells"));
    setDirty(true);
    emit contentChanged();
    return true;
}

bool SpreadsheetDocument::moveCells(const CellRange &from, const CellAddr &to, bool copy, bool insert, std::optional<CellShiftKind> insertKind)
{
    if (!from.isValid() || !to.isValid() || to == from.topLeft) {
        return false;
    }
    bool first = false;
    bool got = false;
    if (replayOnGroup([&] {
            const bool here = moveCells(from, to, copy, insert, insertKind);
            if (!got) {
                first = here;
                got = true;
            }
        }, tr("Move cells"))) {
        return first; // on every grouped sheet (M106); the sheet on show answers
    }
    const qint32 dr = to.row - from.topLeft.row;
    const qint32 dc = to.col - from.topLeft.col;
    const CellRange dest = translatedRange(from, dr, dc);
    if (dest.bottomRight.row >= Sheet::kMaxRows || dest.bottomRight.col >= Sheet::kMaxCols) {
        emit editRefused(tr("The cells would run past the end of the worksheet."));
        return false;
    }
    if (copy) {
        // Ctrl: a copy of the block (formulas shifted as in any copy), over the target or
        // — with Shift — inserted there.
        const ClipBlock clip = captureClip(*this, from);
        if (insert) {
            return insertClipCells(clip, to, qAbs(dc) > qAbs(dr) ? CellShiftKind::InsertRight : CellShiftKind::InsertDown);
        }
        return pasteClip(clip, {to, to}, PasteOptions{}).ok;
    }
    if (refuseCellEdit(from) || refuseCellEdit(dest)) {
        return false;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    CellRange source = from;
    if (insert) {
        // Shift shifts the target aside first: the cells there, and beyond, move right or down.
        const bool horizontal = insertKind.has_value() ? *insertKind == CellShiftKind::InsertRight : qAbs(dc) > qAbs(dr);
        const CellShiftKind kind = horizontal ? CellShiftKind::InsertRight : CellShiftKind::InsertDown;
        const CellShiftEdit edit{m_activeSheet, dest, kind};
        const QString why = cellShiftRefusal(m_workbook, edit);
        if (!why.isEmpty()) {
            emit editRefused(why);
            return false;
        }
        // The source follows the shift when it lies wholly in the cells that move; it may not be cut by it.
        const CellRange moved = horizontal ? CellRange{{dest.topLeft.row, dest.topLeft.col}, {dest.bottomRight.row, Sheet::kMaxCols - 1}}
                                           : CellRange{{dest.topLeft.row, dest.topLeft.col}, {Sheet::kMaxRows - 1, dest.bottomRight.col}};
        if (rangeContains(moved, source)) {
            source = horizontal ? translatedRange(source, 0, dest.bottomRight.col - dest.topLeft.col + 1)
                                : translatedRange(source, dest.bottomRight.row - dest.topLeft.row + 1, 0);
        } else if (rangesOverlap(moved, source) || rangesOverlap(dest, source)) {
            emit editRefused(tr("To do this, all the merged cells need to be the same size."));
            return false;
        }
        applyCellShift(m_workbook, edit);
    }
    const CellMove move{m_activeSheet, source, to};
    if (const QString why = cellMoveRefusal(m_workbook, move); !why.isEmpty()) {
        if (insert) {
            restoreSnapshot(&m_workbook, before);
        }
        emit editRefused(why);
        return false;
    }
    applyCellMove(m_workbook, move);
    pushUndo(before, insert ? tr("Insert moved cells") : tr("Move cells"));
    setDirty(true);
    emit contentChanged();
    return true;
}

} // namespace QindaOffice::Apps::QindaCalc
