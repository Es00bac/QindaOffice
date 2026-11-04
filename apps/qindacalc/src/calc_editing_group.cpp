// SPDX-License-Identifier: GPL-3.0-or-later
// CalcEditing's sheet grouping (calc_editing.h, M106, D-123): Ctrl+click and
// Shift+click on a sheet tab select several sheets, Select All Sheets and
// Ungroup Sheets on the tab menu, Fill ▸ Across Worksheets. The title says
// "[Group]" while they are grouped (CalcHost::title); the state is the
// sheets' own (SpreadsheetDocument::setSheetGroup).

#include "calc_editing.h"

#include "calc_host.h"
#include "spreadsheet_document.h"
#include "standard_actions.h"

#include "sheet.h"

#include <QGuiApplication>

#include <functional>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
namespace ActionId = Quick::ActionId;

// ---- the host's view of the group (declared in calc_host.h) ------------------------------

QVariantList CalcHost::sheetGroupFlags() const
{
    QVariantList flags;
    const bool grouped = m_document->isGrouped();
    for (qint32 i = 0; i < m_document->workbook()->sheetCount(); ++i) {
        if (!m_document->workbook()->sheetAt(i).isHidden()) {
            flags.append(grouped && m_document->workbook()->sheetAt(i).isTabSelected());
        }
    }
    return flags;
}

QString CalcHost::title() const
{
    return m_document->isGrouped() ? Quick::DocumentHost::title() + tr(" [Group]") : Quick::DocumentHost::title();
}

void CalcEditing::createGroupActions(Quick::ActionModel *model)
{
    const auto make = [this, model](const char *id, const QString &text, const char *icon, const std::function<void()> &run) {
        ActionEntry *entry = model->add(QString::fromLatin1(id), text, {}, QString::fromLatin1(icon));
        connect(entry, &ActionEntry::triggered, this, [this, run] {
            if (!m_host->m_syncing) {
                run();
            }
        });
    };
    make(ActionId::kCalcUngroupSheets, tr("&Ungroup Sheets"), "ungroup", [this] {
        m_host->m_document->setSheetGroup({});
        m_host->refreshGrid();
    });
    make(ActionId::kCalcSelectAllSheets, tr("Select &All Sheets"), "layers", [this] {
        QList<qint32> all;
        for (qint32 i = 0; i < m_host->m_document->workbook()->sheetCount(); ++i) {
            if (!m_host->m_document->workbook()->sheetAt(i).isHidden()) {
                all.append(i);
            }
        }
        m_host->m_document->setSheetGroup(all);
    });
    make(ActionId::kCalcFillAcrossSheets, tr("&Across Worksheets…"), "layers", [this] { emit fillAcrossRequested(); });
}

void CalcEditing::syncGroup(Quick::ActionModel *model)
{
    const bool grouped = m_host->m_document->isGrouped();
    model->setEnabled(QString::fromLatin1(ActionId::kCalcUngroupSheets), grouped);
    model->setEnabled(QString::fromLatin1(ActionId::kCalcFillAcrossSheets), grouped);
    model->setEnabled(QString::fromLatin1(ActionId::kCalcSelectAllSheets), m_host->m_document->workbook()->sheetCount() > 1);
}

bool CalcEditing::grouped() const
{
    return m_host->m_document->isGrouped();
}

void CalcEditing::sheetTabActivated(int viewIndex)
{
    const Qt::KeyboardModifiers keys = QGuiApplication::keyboardModifiers();
    const bool ctrl = (keys & Qt::ControlModifier) != 0;
    const bool shift = !ctrl && (keys & Qt::ShiftModifier) != 0;
    SpreadsheetDocument *doc = m_host->m_document;
    const qint32 clicked = m_host->engineSheetIndex(viewIndex);
    if (clicked < 0) {
        return;
    }
    const qint32 active = doc->activeSheet();
    QList<qint32> group = doc->groupedSheets();
    if (ctrl) {
        // Excel's: Ctrl+click adds a sheet to the group and shows it; on a sheet already in
        // the group it takes it out again; the sheet on show cannot leave.
        if (clicked == active) {
            return;
        }
        if (group.isEmpty()) {
            group = {active};
        }
        if (group.contains(clicked)) {
            group.removeAll(clicked);
            doc->setSheetGroup(group);
        } else {
            group.append(clicked);
            doc->setSheetGroup(group);
            m_host->setActiveSheet(viewIndex);
        }
    } else if (shift) {
        // Every visible sheet from the active one to the clicked one.
        QList<qint32> range;
        for (qint32 i = qMin(active, clicked); i <= qMax(active, clicked); ++i) {
            if (!doc->workbook()->sheetAt(i).isHidden()) {
                range.append(i);
            }
        }
        doc->setSheetGroup(range);
    } else {
        // Plain: the sheet is shown; a sheet of the group keeps it, any other ends it
        // (CalcHost::setActiveSheet).
        m_host->setActiveSheet(viewIndex);
        return;
    }
    m_host->refreshGrid();
    m_host->syncFromCursor(); // Ungroup Sheets and Fill Across Worksheets follow the group
}

QString CalcEditing::applyFillAcross(int what)
{
    QString refused;
    SpreadsheetDocument *doc = m_host->m_document;
    const QMetaObject::Connection connection =
        connect(doc, &SpreadsheetDocument::editRefused, this, [&refused](const QString &why) { refused = why; });
    const FillOutcome outcome = doc->fillAcrossSheets(m_host->selection(), what);
    disconnect(connection);
    m_host->refreshGrid();
    return outcome.ok ? QString() : (outcome.refusal.isEmpty() ? refused : outcome.refusal);
}

} // namespace QindaOffice::Apps::QindaCalc
