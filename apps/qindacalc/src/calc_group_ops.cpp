// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetDocument's sheet grouping (M106, D-123): Ctrl+click and
// Shift+click on sheet tabs select several; while they are selected what is
// typed, formatted, cleared, resized, pasted or inserted as rows and columns
// on one sheet is done on all of them — ONE undo step (the edit runs once per
// sheet, the one on show first, its steps children of a single command that is
// pushed when the visits are done; SpreadsheetDocument::pushUndo names the sheet
// on show in every step, so undo and redo both land back on it).
// Fill ▸ Across Worksheets copies a range to the same cells of the rest.

#include "spreadsheet_document.h"

#include "calc_clip_block.h"
#include "calc_paste.h"
#include "calc_undo.h"

#include "sheet.h"

#include <QUndoCommand>
#include <QUndoStack>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

QList<qint32> SpreadsheetDocument::groupedSheets() const
{
    QList<qint32> sheets;
    for (qint32 i = 0; i < m_workbook.sheetCount(); ++i) {
        if (m_workbook.sheetAt(i).isTabSelected()) {
            sheets.append(i);
        }
    }
    return sheets.size() >= 2 ? sheets : QList<qint32>{};
}

void SpreadsheetDocument::setSheetGroup(const QList<qint32> &sheets)
{
    QSet<qint32> wanted;
    for (const qint32 s : sheets) {
        if (s >= 0 && s < m_workbook.sheetCount()) {
            wanted.insert(s);
        }
    }
    wanted.insert(m_activeSheet);
    if (wanted.size() < 2) {
        wanted.clear(); // a lone tab is no group
    }
    bool changed = false;
    for (qint32 i = 0; i < m_workbook.sheetCount(); ++i) {
        Sheet &sheet = m_workbook.sheetAt(i);
        if (sheet.isTabSelected() != wanted.contains(i)) {
            sheet.setTabSelected(wanted.contains(i));
            changed = true;
        }
    }
    if (changed) {
        emit structureChanged(); // the tabs repaint and the title gains [Group]
    }
}

void SpreadsheetDocument::normalizeSheetGroup()
{
    QList<qint32> group;
    for (qint32 i = 0; i < m_workbook.sheetCount(); ++i) {
        if (m_workbook.sheetAt(i).isTabSelected()) {
            group.append(i);
        }
    }
    for (qint32 i = 0; i < m_workbook.sheetCount(); ++i) {
        m_workbook.sheetAt(i).setTabSelected(false);
    }
    if (group.size() >= 2) {
        for (const qint32 s : std::as_const(group)) {
            m_workbook.sheetAt(s).setTabSelected(true);
        }
        m_workbook.sheetAt(m_activeSheet).setTabSelected(true);
    }
}

bool SpreadsheetDocument::replayOnGroup(const std::function<void()> &op, const QString &undoText)
{
    if (m_groupReplay) {
        return false;
    }
    const QList<qint32> group = groupedSheets();
    if (group.size() < 2 || !group.contains(m_activeSheet)) {
        return false;
    }
    m_groupReplay = true;
    const qint32 active = m_activeSheet;
    m_groupHome = active;
    QList<qint32> order{active};
    for (const qint32 s : group) {
        if (s != active) {
            order.append(s);
        }
    }
    // The visits' steps are children of ONE command, pushed when every visit is done — and not
    // at all when every visit refused (an empty macro would be an undo step that does nothing).
    auto *macro = new QUndoCommand(undoText);
    m_groupMacro = macro;
    for (const qint32 s : std::as_const(order)) {
        m_activeSheet = s;
        op();
    }
    m_activeSheet = active;
    m_groupMacro = nullptr;
    m_groupReplay = false;
    if (macro->childCount() > 0) {
        m_undoStack.push(macro);
    } else {
        delete macro;
    }
    return true;
}

FillOutcome SpreadsheetDocument::fillAcrossSheets(const CellRange &range, int what)
{
    FillOutcome out;
    const QList<qint32> group = groupedSheets();
    if (!range.isValid() || group.size() < 2 || !group.contains(m_activeSheet)) {
        out.refusal = tr("Group the sheets first: Ctrl+click or Shift+click their tabs.");
        emit editRefused(out.refusal);
        return out;
    }
    const qint32 active = m_activeSheet;
    // Every target passes the guards before the first changes.
    for (const qint32 s : group) {
        if (s == active) {
            continue;
        }
        m_activeSheet = s;
        const bool refused = refuseCellEdit(range);
        m_activeSheet = active;
        if (refused) {
            return out;
        }
    }
    const ClipBlock clip = captureClip(*this, range);
    PasteOptions options;
    options.what = what == 1 ? PasteWhat::Formulas : what == 2 ? PasteWhat::Formats : PasteWhat::All;
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    for (const qint32 s : group) {
        if (s == active) {
            continue;
        }
        const PasteOutcome result = pasteClipInto(m_workbook, s, {range.topLeft, range.topLeft}, clip, options, ClipBlock::idOf(this));
        if (!result.ok) {
            restoreSnapshot(&m_workbook, before);
            out.refusal = result.refusal;
            emit editRefused(result.refusal);
            return out;
        }
    }
    pushUndo(before, tr("Fill across worksheets"));
    setDirty(true);
    emit contentChanged();
    out.ok = true;
    out.filled = range;
    return out;
}

} // namespace QindaOffice::Apps::QindaCalc
