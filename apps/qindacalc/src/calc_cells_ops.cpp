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
#include "calc_edit_access.h"

#include "range_math.h"
#include "sheet.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

bool SpreadsheetDocument::moveCellsFromSheet(qint32 sourceSheet,const CellRange &from,const CellAddr &to,
                                            std::optional<CellShiftKind> insertKind, const std::function<bool()> &confirmMove)
{
    if(sourceSheet==m_activeSheet) return moveCells(from,to,false,insertKind.has_value(),insertKind,confirmMove);
    const CellMove move{sourceSheet,from,to,m_activeSheet};
    const auto refuse=[this](const QString &why) { if(!why.isEmpty()) emit editRefused(why); return !why.isEmpty(); };
    if(sourceSheet<0 || sourceSheet>=m_workbook.sheetCount() || !from.isValid() || !to.isValid()) return false;
    if(isGrouped()) { emit editRefused(tr("Ungroup the worksheets before moving cut cells.")); return false; }
    if(refuse(cellMoveRefusal(m_workbook,{sourceSheet,from,from.topLeft}))) return false;
    if(qint64(to.row)+from.bottomRight.row-from.topLeft.row>=Sheet::kMaxRows
       || qint64(to.col)+from.bottomRight.col-from.topLeft.col>=Sheet::kMaxCols) {
        emit editRefused(tr("The cells would run past the end of the worksheet.")); return false;
    }
    const auto destination=translatedRange(from,to.row-from.topLeft.row,to.col-from.topLeft.col);
    // A prospective Insert Cut Cells is preflighted on a detached workbook.
    // It has no macro provider, so planning cannot run user code or emit UI events.
    const auto plan=takeSnapshot(m_workbook,m_activeSheet);
    std::optional<CellShiftEdit> shift;
    if(insertKind) {
        if(*insertKind!=CellShiftKind::InsertDown && *insertKind!=CellShiftKind::InsertRight) return false;
        const auto &p=m_workbook.sheetAt(m_activeSheet).protection();
        if(refuseOnProtectedSheet(*insertKind==CellShiftKind::InsertDown ? p.insertRows : p.insertColumns,tr("insert cells"))) return false;
        shift=CellShiftEdit{m_activeSheet,destination,*insertKind};
        if(refuse(cellShiftRefusal(m_workbook,*shift))) return false;
        Workbook trial; restoreSnapshot(&trial,plan);
        // Retain the target's cached spill footprint without evaluating its
        // UDF provider. Planning may not erase a spill and then authorize a
        // write into one of its children. These fixed extents are trial-only.
        for(auto it=m_workbook.sheetAt(m_activeSheet).cells().cbegin();it!=m_workbook.sheetAt(m_activeSheet).cells().cend();++it) {
            if(!it->hasFormula()) continue;
            const CellAddr at{qint32(it.key() & 0xffffffffu),qint32(it.key() >> 32)};
            if(const auto spill=m_workbook.spillExtent(m_activeSheet,at)) trial.sheetAt(m_activeSheet).ensureCell(at).arrayRange=*spill;
        }
        applyCellShift(trial,*shift);
        if(refuse(cellMoveRefusal(trial,move))) return false;
    } else if(refuse(cellMoveRefusal(m_workbook,move))) return false;
    if(refuse(m_editAccess->authorize(sourceSheet,from)) || refuse(m_editAccess->authorize(m_activeSheet,destination))) return false;
    if(confirmMove && !confirmMove()) { emit editRefused(tr("The cut source changed before the move could complete.")); return false; }
    const auto before=takeSnapshot(m_workbook,m_activeSheet);
    if(shift) applyCellShift(m_workbook,*shift);
    applyCellMove(m_workbook,move);
    pushUndo(before,insertKind ? tr("Insert cut cells") : tr("Move cells"));
    setDirty(true); emit contentChanged(); return true;
}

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
    const PasteOutcome outcome = pasteClipInto(m_workbook, m_activeSheet, {at, at}, clip, options, clipDocumentId(this));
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

bool SpreadsheetDocument::moveCells(const CellRange &from, const CellAddr &to, bool copy, bool insert, std::optional<CellShiftKind> insertKind, const std::function<bool()> &confirmMove)
{
    if (!from.isValid() || !to.isValid() || to == from.topLeft) {
        return false;
    }
    bool first = false;
    bool got = false;
    if (replayOnGroup([&] {
            const bool here = moveCells(from, to, copy, insert, insertKind, confirmMove);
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
    if(confirmMove && !confirmMove()) { emit editRefused(tr("The cut source changed before the move could complete.")); return false; }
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
