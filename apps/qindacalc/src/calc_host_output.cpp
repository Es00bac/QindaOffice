// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_host.h"
#include <QScopedValueRollback>
namespace QindaOffice::Apps::QindaCalc {
bool CalcHost::prepareDocumentOutput()
{
    // A typed entry can trigger Worksheet_Change, whose VBA may request a
    // save. Refuse that nested preparation instead of recursively committing
    // the same editor; the outer output still sees the completed transaction.
    if (m_preparingOutput) return false;
    QScopedValueRollback<bool> preparing(m_preparingOutput, true);
    bool accepted = true;
    QObject guard;
    connect(m_document, &SpreadsheetDocument::editRefused, &guard, [&] { accepted = false; });
    connect(m_document, &SpreadsheetDocument::inputRejected, &guard, [&] { accepted = false; });
    connect(m_document, &SpreadsheetDocument::inputQuestioned, &guard, [&] { accepted = false; });
    // QML handlers run synchronously on the GUI thread. They flush the cell
    // and formula editors through their ordinary validation/Undo paths.
    emit flushEditorsRequested();
    if (!accepted) return false;
    return !m_shapes || m_shapes->finishText(true);
}
}
