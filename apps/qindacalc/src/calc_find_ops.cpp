// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetDocument's Replace All (M106, D-123): the edits calc_engine's
// find.h worked out, over every sheet they fall on, and a format laid over the
// cells found, as ONE undo step; a locked cell refuses the whole batch.

#include "spreadsheet_document.h"

#include "calc_undo.h"

#include "sheet.h"
#include "table_edit.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

bool patchIsEmpty(const StylePatch &p)
{
    return !p.bold && !p.italic && !p.underline && !p.strikeout && !p.script && !p.alignment && !p.vAlign && !p.numberFormat
        && !p.fontFamily && !p.fontSize && !p.fg && !p.bg && !p.wrap && !p.indent && !p.indentStep && !p.rotation
        && !p.shrinkToFit && !p.locked && !p.hiddenFormula;
}

} // namespace

int SpreadsheetDocument::applyReplacements(const QList<ReplaceEdit> &edits, const QList<FindHit> &restyle, const StylePatch &patch,
                                           const QString &undoText)
{
    const bool format = !patchIsEmpty(patch) && !restyle.isEmpty();
    if (edits.isEmpty() && !format) {
        return 0;
    }
    const qint32 active = m_activeSheet;
    // The whole batch or none: every cell passes the guards before the first changes.
    for (const ReplaceEdit &edit : edits) {
        m_activeSheet = edit.sheet;
        const bool refused = refuseCellEdit({edit.addr, edit.addr});
        m_activeSheet = active;
        if (refused) {
            return 0;
        }
    }
    if (format) for (const auto &hit : restyle) {
        m_activeSheet = hit.sheet;
        const bool locked = m_workbook.sheetAt(hit.sheet).protection().formatCells && refuseLockedCells({hit.addr, hit.addr}, false);
        m_activeSheet = active;
        if (locked) return 0;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    for (const ReplaceEdit &edit : edits) {
        setTableAwareInput(m_workbook, edit.sheet, edit.addr, edit.input);
    }
    if (format) {
        for (const FindHit &hit : restyle) {
            m_activeSheet = hit.sheet;
            restyleCells({hit.addr, hit.addr}, patch);
        }
        m_activeSheet = active;
    }
    pushUndo(before, undoText);
    setDirty(true);
    emit contentChanged();
    return qMax<int>(edits.size(), format ? restyle.size() : 0);
}

} // namespace QindaOffice::Apps::QindaCalc
