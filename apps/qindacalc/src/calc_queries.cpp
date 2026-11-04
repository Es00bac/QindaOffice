// SPDX-License-Identifier: GPL-3.0-or-later
// Data ▸ From Text/CSV, Refresh, Refresh All, Connections: the commands, the
// menu and the consent notice (calc_queries.h, M108, D-125). The preview and
// Load are calc_queries_import.cpp; Refresh and the Connections dialog's
// model are calc_queries_refresh.cpp.

#include "calc_queries.h"

#include "calc_host.h"
#include "standard_actions.h"

#include <algorithm>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
namespace ActionId = Quick::ActionId;

CalcQueries::CalcQueries(CalcHost *host)
    : QObject(host)
    , m_host(host)
{
    m_timer.setInterval(60 * 1000);
    connect(&m_timer, &QTimer::timeout, this, [this] { refreshDue(QDateTime::currentDateTime()); });
}

int CalcQueries::count() const
{
    return int(m_host->spreadsheetDocument()->workbook()->textQueries.size());
}

void CalcQueries::createActions(Quick::ActionModel *model)
{
    connect(model->add(QString::fromLatin1(ActionId::kCalcFromTextCsv), tr("From &Text/CSV…"), {}, QStringLiteral("file-text")),
            &ActionEntry::triggered, this, [this] {
                if (!m_host->m_syncing) {
                    emit textImportRequested();
                }
            });
    connect(model->add(QString::fromLatin1(ActionId::kCalcRefresh), tr("&Refresh"), {}, QStringLiteral("refresh-ccw")),
            &ActionEntry::triggered, this, [this] {
                if (m_host->m_syncing) {
                    return;
                }
                // The query of the table the cursor is in; with one query, that one.
                const Workbook &book = *m_host->spreadsheetDocument()->workbook();
                qint32 id = 0;
                if (const TableSpec *table = m_host->sheet().tableCovering(m_host->cursor())) {
                    id = table->queryId;
                }
                if (id == 0 && book.textQueries.size() == 1) {
                    id = book.textQueries.first().id;
                }
                if (id == 0) {
                    m_host->showStatusMessage(tr("Select a cell in a table made from a text file to refresh it, or use Refresh All."), 8000);
                    return;
                }
                const QString problem = refresh(id);
                if (!problem.isEmpty()) {
                    m_host->showStatusMessage(problem, 12000);
                }
            });
    connect(model->add(QString::fromLatin1(ActionId::kCalcRefreshAll), tr("Refresh &All"), {}, QStringLiteral("refresh-cw")),
            &ActionEntry::triggered, this, [this] {
                if (m_host->m_syncing) {
                    return;
                }
                const QString problem = refreshAll();
                if (!problem.isEmpty()) {
                    m_host->showStatusMessage(problem, 12000);
                }
            });
    connect(model->add(QString::fromLatin1(ActionId::kCalcConnections), tr("Connections…"), {}, QStringLiteral("database")),
            &ActionEntry::triggered, this, [this] {
                if (!m_host->m_syncing) {
                    emit connectionsRequested();
                }
            });
}

void CalcQueries::insertMenus(Quick::MenuTree *tree)
{
    // AGENT-GUARD: four entries in the merged tree's Data menu (the menu
    // budget, D-125); the Connections dialog and the ribbon carry the rest.
    tree->appendTo(QStringLiteral("calcDataMenu"), Quick::MenuNode::separator());
    for (const char *id : {ActionId::kCalcFromTextCsv, ActionId::kCalcRefresh, ActionId::kCalcRefreshAll, ActionId::kCalcConnections}) {
        tree->appendTo(QStringLiteral("calcDataMenu"), Quick::MenuNode::action(QString::fromLatin1(id)));
    }
}

void CalcQueries::sync(Quick::ActionModel *model, bool worksheet)
{
    const bool any = count() > 0;
    model->setEnabled(QString::fromLatin1(ActionId::kCalcFromTextCsv), worksheet);
    model->setEnabled(QString::fromLatin1(ActionId::kCalcConnections), worksheet);
    model->setEnabled(QString::fromLatin1(ActionId::kCalcRefresh), worksheet && any);
    model->setEnabled(QString::fromLatin1(ActionId::kCalcRefreshAll), worksheet && any);
}

void CalcQueries::setPrompt(bool on)
{
    if (m_prompt != on) {
        m_prompt = on;
        emit refreshPromptChanged();
    }
}

void CalcQueries::documentOpened()
{
    m_status.clear();
    m_refreshed.clear();
    m_automatic = false;
    m_timer.stop();
    closeFile();
    const auto &queries = m_host->spreadsheetDocument()->workbook()->textQueries;
    // AGENT-CONTRACT (consent): a workbook that refreshes by itself reads
    // nothing until the notice bar is answered.
    setPrompt(std::any_of(queries.begin(), queries.end(), [](const TextQuery &q) { return q.refreshOnOpen || q.refreshMinutes > 0; }));
    emit queriesChanged();
}

void CalcQueries::answerPrompt(bool enable)
{
    setPrompt(false);
    m_automatic = enable;
    if (!enable) {
        m_timer.stop();
        return;
    }
    QList<qint32> onOpen;
    bool timed = false;
    for (const TextQuery &q : m_host->spreadsheetDocument()->workbook()->textQueries) {
        if (q.refreshOnOpen) {
            onOpen.append(q.id);
        }
        timed = timed || q.refreshMinutes > 0;
    }
    const QDateTime now = QDateTime::currentDateTime();
    for (const TextQuery &q : m_host->spreadsheetDocument()->workbook()->textQueries) {
        m_refreshed.insert(q.id, now); // the clock of "every N minutes" starts now
    }
    if (!onOpen.isEmpty()) {
        const QString problem = refreshQueries(onOpen, tr("Refresh"));
        if (!problem.isEmpty()) {
            m_host->showStatusMessage(problem, 12000);
        }
    }
    if (timed) {
        m_timer.start();
    }
}

void CalcQueries::refreshDue(const QDateTime &now)
{
    if (!m_automatic) {
        return;
    }
    QList<qint32> due;
    for (const TextQuery &q : m_host->spreadsheetDocument()->workbook()->textQueries) {
        if (q.refreshMinutes > 0 && m_refreshed.value(q.id, now).secsTo(now) >= qint64(q.refreshMinutes) * 60) {
            due.append(q.id);
        }
    }
    if (!due.isEmpty()) {
        const QString problem = refreshQueries(due, tr("Refresh"));
        if (!problem.isEmpty()) {
            m_host->showStatusMessage(problem, 12000);
        }
    }
}

} // namespace QindaOffice::Apps::QindaCalc
