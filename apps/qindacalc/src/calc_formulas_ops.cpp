// SPDX-License-Identifier: GPL-3.0-or-later
// The document's M104 (D-121) operations: one undo step around an edit of the
// workbook that has no command of its own (names, calculation options, Show
// Formulas, Ignore Error, watches), and Calculate Now / Calculate Sheet.

#include "spreadsheet_document.h"

#include "calc_undo.h"

namespace QindaOffice::Apps::QindaCalc {

bool SpreadsheetDocument::editWorkbook(const std::function<bool(CalcEng::Workbook &)> &edit, const QString &undoText)
{
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    // AGENT-GUARD: `edit` validates before it writes — a refusal leaves the
    // workbook as it was, so there is nothing to take back.
    if (!edit(m_workbook)) {
        return false;
    }
    pushUndo(before, undoText);
    setDirty(true);
    emit contentChanged();
    return true;
}

void SpreadsheetDocument::calculateNow()
{
    m_workbook.calculateNow();
    emit contentChanged();
}

void SpreadsheetDocument::calculateSheet(qint32 sheet)
{
    m_workbook.calculateSheet(sheet);
    emit contentChanged();
}

} // namespace QindaOffice::Apps::QindaCalc
