// SPDX-License-Identifier: GPL-3.0-or-later
#include "google_tasks_provider.h"

#include "google_tasks_mapping.h"

#include <qindatk/protocol_client.h>

#include <QUrl>
#include <utility>

namespace QindaOffice::Mail {
using namespace GoogleTasks;

namespace {
QString text(const QVariantMap &map, const char *key) { return map.value(QLatin1String(key)).toString(); }

QVariantMap rejection(const QString &error)
{
    return {{QStringLiteral("ok"), false}, {QStringLiteral("state"), QStringLiteral("rejected")},
            {QStringLiteral("error"), error}, {QStringLiteral("retryable"), false}};
}
} // namespace

GoogleTasksProvider::GoogleTasksProvider(QObject *parent) : QObject(parent) {}

GoogleTasksProvider::~GoogleTasksProvider()
{
    m_secret.fill(QLatin1Char('\0'));
}

void GoogleTasksProvider::setStore(QindaTK::LocalProductivityStore *store)
{
    if (m_store == store) return;
    m_store = store;
    emit configChanged();
}

void GoogleTasksProvider::setSecret(const QString &secret, const QString &)
{
    m_secret.fill(QLatin1Char('\0'));
    m_secret = secret;
    emit secretChanged();
}

void GoogleTasksProvider::clearSecret()
{
    m_secret.fill(QLatin1Char('\0'));
    m_secret.clear();
    emit secretChanged();
}

bool GoogleTasksProvider::owns(const QVariantMap &row) const
{
    return text(row, "remoteAccount") == m_accountId;
}

QVariantMap GoogleTasksProvider::findRecord(const QString &id) const
{
    return m_store ? m_store->record(QStringLiteral("tasks"), id) : QVariantMap();
}

LocalTask GoogleTasksProvider::localTask(const QVariantMap &row) const
{
    LocalTask task;
    task.id = text(row, "id");
    task.href = text(row, "remoteHref");
    task.etag = text(row, "remoteEtag");
    task.digest = digest(row);
    task.dirty = task.href.isEmpty() || task.digest != text(row, "syncDigest");
    task.record = row;
    return task;
}

bool GoogleTasksProvider::sync(const QString &requestId)
{
    if (m_syncRunning) {
        m_queuedSyncs.append(requestId);
        return true;
    }
    return runSync({requestId});
}

bool GoogleTasksProvider::runSync(const QStringList &requestIds)
{
    Job job;
    job.mode = Job::Mode::Sync;
    if (m_store)
        for (const QVariant &value : m_store->tasks())
            if (owns(value.toMap())) job.items.append(localTask(value.toMap()));
    job.markers = m_markers;
    return start(Signal::Sync, requestIds, job);
}

bool GoogleTasksProvider::removeRemote(const QString &requestId, const QString &collection, const QString &recordId)
{
    const QVariantMap row = findRecord(recordId);
    if (collection != QLatin1String("tasks") || !owns(row) || text(row, "remoteHref").isEmpty()) {
        deliver(Signal::Change, requestId, rejection(QStringLiteral("Task %1 is not synced with Google Tasks").arg(recordId)));
        return false;
    }
    Job job;
    job.mode = Job::Mode::Delete;
    job.target = localTask(row);
    return start(Signal::Change, {requestId}, job);
}

bool GoogleTasksProvider::start(Signal signal, const QStringList &requestIds, Job job)
{
    QString error;
    const QUrl url(m_baseUrl);
    if (!m_store) error = QStringLiteral("No local store is configured for Google Tasks sync");
    else if (!url.isValid() || url.host().isEmpty() || (url.scheme() != QLatin1String("https") && url.scheme() != QLatin1String("http")))
        error = QStringLiteral("The Google Tasks URL must be an http or https URL");
    if (!error.isEmpty()) {
        for (const QString &requestId : requestIds) deliver(signal, requestId, rejection(error));
        return false;
    }
    job.accountId = m_accountId;
    job.config = {url, m_secret, m_timeoutMs, m_allowInsecureAuth};
    ++m_pending;
    m_syncRunning = m_syncRunning || signal == Signal::Sync;
    m_state = QStringLiteral("working");
    emit stateChanged();
    QindaTK::Protocol::startWorker(this, [job] { return run(job); },
        [this, signal, requestIds](const QVariantMap &result) {
            QVariantMap completed = result;
            if (m_store) {
                apply(result);
                completed = persist(completed);
            }
            --m_pending;
            if (signal == Signal::Sync) m_syncRunning = false;
            for (const QString &requestId : requestIds) deliver(signal, requestId, completed);
            if (signal == Signal::Sync && !m_queuedSyncs.isEmpty()) runSync(std::exchange(m_queuedSyncs, {}));
        });
    return true;
}

QVariantMap GoogleTasksProvider::persist(QVariantMap result)
{
    if (!m_autoSave || !m_store || m_store->save()) return result;
    result.insert(QStringLiteral("ok"), false);
    result.insert(QStringLiteral("state"), m_store->status() == QLatin1String("conflict")
                                               ? QStringLiteral("conflict") : QStringLiteral("rejected"));
    result.insert(QStringLiteral("error"), m_store->lastError());
    return result;
}

void GoogleTasksProvider::deliver(Signal signal, const QString &requestId, QVariantMap result)
{
    // Counts replace the job's record lists (docs/mail.md result table).
    result.insert(QStringLiteral("fetched"), result.value(QStringLiteral("fetched")).toList().size());
    result.insert(QStringLiteral("deleted"), result.take(QStringLiteral("removed")).toList().size());
    result.insert(QStringLiteral("pushed"), result.value(QStringLiteral("pushed")).toList().size());
    result.remove(QStringLiteral("detached"));
    result.remove(QStringLiteral("markers"));
    result.remove(QStringLiteral("lists"));
    result.insert(QStringLiteral("requestId"), requestId);
    const QStringList secrets{m_secret};
    result.insert(QStringLiteral("error"), QindaTK::Protocol::redact(text(result, "error"), secrets));
    QStringList transcript;
    for (const QString &line : result.value(QStringLiteral("transcript")).toStringList())
        transcript.append(QindaTK::Protocol::redact(line, secrets));
    result.insert(QStringLiteral("transcript"), transcript);
    m_state = text(result, "state");
    m_lastError = text(result, "error");
    emit stateChanged();
    // Synchronous rejections are delivered on the next event-loop turn, like
    // network results, so callers can connect after calling.
    QMetaObject::invokeMethod(this, [this, signal, requestId, result] {
        if (signal == Signal::Sync) emit syncFinished(requestId, result);
        else emit changeFinished(requestId, result);
    }, Qt::QueuedConnection);
}

} // namespace QindaOffice::Mail
