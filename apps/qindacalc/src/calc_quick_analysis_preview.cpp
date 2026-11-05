// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_quick_analysis.h"
#include "calc_host.h"
#include "calc_edit_plan.h"
#include "calc_edit_access.h"
#include "calc_undo.h"
#include <QSignalBlocker>
#include <QUndoStack>
namespace QindaOffice::Apps::QindaCalc {
QString CalcQuickAnalysis::preview(const QString &id)
{
    clearPreview();
    if (const auto problem = selectionProblem(); !problem.isEmpty()) return problem;
    if (id == u"calcQuickPivot" || id == u"calcQuickMoreCharts" || id == u"calcQuickMoreRules") return {};
    if (!m_preview) m_preview = std::make_unique<SpreadsheetDocument>();
    auto *source = m_host->spreadsheetDocument();
    const auto selection = m_host->grid()->selectionRange();
    Calc::CellRange access;
    if (id == u"calcQuickTable") {
        access = selection;
        const auto &sheet = source->workbook()->sheetAt(source->activeSheet());
        for (auto it = sheet.cells().cbegin(); it != sheet.cells().cend(); ++it) {
            const Calc::CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if (selection.contains(at) && (it->dynamicArray || it->isSpilled() || it->arrayRange.isValid()))
                return tr("A table cannot contain an array formula or a spill.");
        }
    }
    else if (id.endsWith(QLatin1String("Below")))
        access = {{selection.bottomRight.row + 1, selection.topLeft.col}, {selection.bottomRight.row + 1, selection.bottomRight.col}};
    else if (id.endsWith(QLatin1String("Right")) || id.startsWith(QLatin1String("calcQuickSpark")))
        access = {{selection.topLeft.row, selection.bottomRight.col + 1}, {selection.bottomRight.row, selection.bottomRight.col + 1}};
    const auto originalProtection = source->workbook()->sheetAt(source->activeSheet()).protection();
    if (access.isValid()) {
        const auto error = cellWriteRefusal(*source->workbook(), source->activeSheet(), access);
        if (!error.isEmpty()) return error;
        if (!source->editAccess()->canEdit(source->activeSheet(), access))
            return tr("Unlock the destination before previewing this option.");
        if (id.startsWith(QLatin1String("calcQuickPercent")) && originalProtection.isProtected() && originalProtection.formatCells)
            return tr("Unprotect cell formatting before adding percentage totals.");
    }
    auto snapshot = takeSnapshot(*source->workbook(), source->activeSheet());
    // Freeze only the detached snapshot before the normal restore rebuilds
    // dependencies. Runtime VBA providers never belong to a snapshot, so
    // hovering cannot re-enter the original macro session or reevaluate its
    // live input formulas. New preview totals use these cached input values.
    for (auto &sheet : snapshot.sheets) for (auto it = sheet.cells.begin(); it != sheet.cells.end(); ++it) {
        it->formula.clear(); it->ast.reset(); it->isVolatile = false;
        it->dynamicArray = false; it->spillAnchor = {}; it->arrayRange = {};
    }
    restoreSnapshot(m_preview->workbook(), snapshot);
    auto *book = m_preview->workbook();
    m_preview->adoptPath(source->canonicalPath());
    m_preview->setActiveSheet(source->activeSheet());
    if (access.isValid()) {
        // The original host's current session grant was checked read-only.
        // The preview has no reason to prompt or ask Winbind for an identity.
        auto protection = originalProtection; protection.enabled = false;
        book->sheetAt(source->activeSheet()).setProtection(protection);
    }
    m_preview->undoStack()->clear();
    // This detached document has no host, macro engine, journal, external
    // refresh hooks or unlock UI. Only its painted result reaches the grid.
    const QSignalBlocker quiet(m_preview.get());
    const auto problem = applyTo(m_preview.get(), m_host->grid()->selectionRange(), id);
    if (!problem.isEmpty()) return problem;
    book->calculateNow();
    m_host->grid()->setVisualPreview(m_preview.get());
    return {};
}
void CalcQuickAnalysis::clearPreview()
{
    if (m_host->grid()) m_host->grid()->setVisualPreview(nullptr);
}
}
