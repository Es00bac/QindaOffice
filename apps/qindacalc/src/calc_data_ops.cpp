// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetDocument's Data-tab tools (M108, D-125): one entry point that
// runs an engine edit as ONE undo step. Sort, filter, Advanced Filter,
// Subtotal, Forecast Sheet, the Analysis ToolPak and text imports are
// engine functions over the Workbook (calc_engine); the app's part is the
// snapshot around them, the refusal to the user and the notifications —
// the same shape as every other document mutation.

#include "spreadsheet_document.h"

#include "calc_undo.h"

namespace QindaOffice::Apps::QindaCalc {

bool SpreadsheetDocument::editWorkbook(const QString &undoText, const WorkbookEdit &edit, bool sheetsChanged,
                                       QString *errorOut)
{
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    qint32 active = m_activeSheet;
    const QString error = edit(m_workbook, &active);
    if (!error.isEmpty()) {
        // The edit may have changed the workbook before it refused: put it back.
        applySnapshot(before);
        if (errorOut != nullptr) {
            *errorOut = error;
        } else {
            emit editRefused(error);
        }
        return false;
    }
    if (active != m_activeSheet) {
        setActiveSheet(active);
    }
    pushUndo(before, undoText);
    setDirty(true);
    emit contentChanged();
    if (sheetsChanged) {
        emit structureChanged();
    }
    return true;
}

} // namespace QindaOffice::Apps::QindaCalc
