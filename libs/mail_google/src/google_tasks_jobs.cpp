// SPDX-License-Identifier: GPL-3.0-or-later
#include "google_tasks_jobs.h"

#include "exchange_common.h"
#include "google_tasks_mapping.h"

#include <QJsonArray>
#include <QSet>

namespace QindaOffice::Mail::GoogleTasks {
using Failure = QindaTK::Protocol::Failure;

QString LocalTask::listId() const
{
    QString list, task;
    if (splitHref(href, &list, &task)) return list;
    return record.value(QStringLiteral("remoteList")).toString();
}

namespace {

QString text(const QVariantMap &map, const char *key) { return map.value(QLatin1String(key)).toString(); }

class Engine {
public:
    explicit Engine(const Job &job) : m_job(job), m_client(job.config)
    {
        for (const LocalTask &item : job.items)
            if (!item.href.isEmpty()) m_byHref.insert(item.href, &item);
    }

    void sync()
    {
        QJsonArray lists;
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("maxResults"), QStringLiteral("100"));
        if (!m_client.getAll(QStringLiteral("/users/@me/lists"), query, &lists)) return;
        for (const QJsonValue &value : std::as_const(lists)) {
            const QJsonObject list = value.toObject();
            const QString id = list.value(QLatin1String("id")).toString();
            if (id.isEmpty()) continue;
            m_listNames.insert(id, list.value(QLatin1String("title")).toString());
            m_lists.append(QVariantMap{{QStringLiteral("id"), id}, {QStringLiteral("name"), m_listNames.value(id)}});
        }
        for (auto it = m_listNames.cbegin(); it != m_listNames.cend(); ++it)
            if (!pull(it.key())) return;
        // Every list was read: a record whose list is gone is gone with it.
        for (const LocalTask &item : m_job.items)
            if (!item.href.isEmpty() && !m_listNames.contains(item.listId()) && !m_handled.contains(item.id)) gone(item);
        push();
    }

    void remove()
    {
        QString list, task;
        if (!splitHref(m_job.target.href, &list, &task)) {
            m_errors.append(QStringLiteral("Task %1 is not synced with Google Tasks").arg(m_job.target.id));
            return;
        }
        Reply reply;
        if (!m_client.call("DELETE", QStringLiteral("/lists/%1/tasks/%2").arg(Client::encode(list), Client::encode(task)),
                           {}, nullptr, {}, &reply)) return;
        if (reply.status / 100 == 2 || reply.status == 404 || reply.status == 410)
            m_removed.append(QVariantMap{{QStringLiteral("id"), m_job.target.id}});
        else
            m_errors.append(failure(m_job.target, reply));
    }

    QVariantMap result()
    {
        HttpTransport &transport = m_client.transport();
        const Failure failure = transport.failure();
        const QString state = failure != Failure::None ? QindaTK::Protocol::failureState(failure)
            : !m_errors.isEmpty() ? QStringLiteral("rejected") : QStringLiteral("accepted");
        const QString error = failure != Failure::None ? transport.error() : m_errors.join(QStringLiteral("; "));
        QVariantMap out{{QStringLiteral("ok"), state == QLatin1String("accepted")}, {QStringLiteral("state"), state},
            {QStringLiteral("error"), transport.redact(error)}, {QStringLiteral("retryable"), failure == Failure::Offline},
            {QStringLiteral("fetched"), m_fetched}, {QStringLiteral("removed"), m_removed},
            {QStringLiteral("detached"), m_detached}, {QStringLiteral("pushed"), m_pushed},
            {QStringLiteral("markers"), m_markers}, {QStringLiteral("lists"), m_lists},
            {QStringLiteral("conflictNames"), m_conflictNames}, {QStringLiteral("created"), m_created},
            {QStringLiteral("updated"), m_updated}, {QStringLiteral("transcript"), transport.transcript()}};
        if (transport.retryAfterSeconds() >= 0) out.insert(QStringLiteral("retryAfterSeconds"), transport.retryAfterSeconds());
        if (transport.authRejected()) out.insert(QStringLiteral("authRejected"), true);
        if (m_client.consentRequired()) out.insert(QStringLiteral("consentRequired"), true);
        return out;
    }

private:
    bool failed() { return m_client.transport().failure() != Failure::None; }

    QString failure(const LocalTask &item, const Reply &reply) const
    {
        return QStringLiteral("%1: Google Tasks answered HTTP %2%3").arg(text(item.record, "title")).arg(reply.status)
            .arg(reply.message.isEmpty() ? QString() : QStringLiteral(": ") + reply.message);
    }

    // One list: everything on the first pull, then only what changed since
    // the newest `updated` the last complete pull saw.
    bool pull(const QString &listId)
    {
        const QString marker = m_job.markers.value(listId);
        QUrlQuery query;
        for (const char *flag : {"showCompleted", "showHidden", "showDeleted"})
            query.addQueryItem(QString::fromLatin1(flag), QStringLiteral("true"));
        query.addQueryItem(QStringLiteral("maxResults"), QStringLiteral("100"));
        if (!marker.isEmpty()) query.addQueryItem(QStringLiteral("updatedMin"), marker);
        QJsonArray items;
        if (!m_client.getAll(QStringLiteral("/lists/%1/tasks").arg(Client::encode(listId)), query, &items)) return false;
        QString newest = marker;
        QSet<QString> seen;
        for (const QJsonValue &value : std::as_const(items)) {
            const RemoteTask task = parseTask(listId, value.toObject());
            if (task.id.isEmpty()) continue;
            seen.insert(task.href());
            if (task.updated > newest) newest = task.updated;
            const LocalTask *local = m_byHref.value(task.href(), nullptr);
            if (task.deleted) {
                if (local) gone(*local);
            } else if (!local) {
                fetched(task, nullptr, false);
            } else if (task.etag != local->etag) {
                fetched(task, local, local->dirty);   // both sides changed: the server wins, the edit is kept as a copy
            }
        }
        if (marker.isEmpty())
            for (const LocalTask &item : m_job.items)
                if (!item.href.isEmpty() && item.listId() == listId && !seen.contains(item.href) && !m_handled.contains(item.id)) gone(item);
        if (!newest.isEmpty()) m_markers.insert(listId, newest);
        return true;
    }

    void fetched(const RemoteTask &task, const LocalTask *local, bool keepLocalCopy)
    {
        if (local) m_handled.insert(local->id);
        if (keepLocalCopy) m_conflictNames.append(text(local->record, "title"));
        m_fetched.append(QVariantMap{
            {QStringLiteral("id"), local ? local->id : localIdFor(QStringLiteral("gtask"), m_job.accountId, task.href())},
            {QStringLiteral("href"), task.href()}, {QStringLiteral("listId"), task.listId},
            {QStringLiteral("listName"), m_listNames.value(task.listId)}, {QStringLiteral("etag"), task.etag},
            {QStringLiteral("parent"), task.parent}, {QStringLiteral("updated"), task.updated},
            {QStringLiteral("completed"), task.completed}, {QStringLiteral("isNew"), local == nullptr},
            {QStringLiteral("localCopy"), keepLocalCopy},
            {QStringLiteral("fields"), syncedFields(task, local ? text(local->record, "status") : QString())}});
    }

    // The server no longer has this task.
    void gone(const LocalTask &item)
    {
        m_handled.insert(item.id);
        if (item.dirty) {
            m_conflictNames.append(text(item.record, "title"));
            m_detached.append(QVariantMap{{QStringLiteral("id"), item.id}});
        } else {
            m_removed.append(QVariantMap{{QStringLiteral("id"), item.id}});
        }
    }

    void push()
    {
        for (const LocalTask &item : m_job.items) {
            if (failed()) return;
            if (!item.dirty || m_handled.contains(item.id)) continue;
            if (item.href.isEmpty()) create(item);
            else patch(item);
        }
    }

    // "@default" is a path alias; the record must learn the list's real id.
    bool resolveDefault(QString *listId)
    {
        if (m_defaultList.isEmpty()) {
            Reply reply;
            if (!m_client.call("GET", QStringLiteral("/users/@me/lists/@default"), {}, nullptr, {}, &reply)) return false;
            m_defaultList = reply.json.value(QLatin1String("id")).toString();
            if (reply.status != 200 || m_defaultList.isEmpty()) {
                m_errors.append(QStringLiteral("Google Tasks has no default list (HTTP %1)").arg(reply.status));
                return false;
            }
            m_listNames.insert(m_defaultList, reply.json.value(QLatin1String("title")).toString());
        }
        *listId = m_defaultList;
        return true;
    }

    void create(const LocalTask &item)
    {
        QString list = text(item.record, "remoteList");
        if (list.isEmpty() || list == QLatin1String("@default")) {
            if (!resolveDefault(&list)) return;
        }
        const QJsonObject body = bodyOf(item.record);
        Reply reply;
        if (!m_client.call("POST", QStringLiteral("/lists/%1/tasks").arg(Client::encode(list)), {}, &body, {}, &reply)) return;
        const RemoteTask task = parseTask(list, reply.json);
        if (reply.status / 100 != 2 || task.id.isEmpty()) {
            m_errors.append(failure(item, reply));
            return;
        }
        ++m_created;
        pushed(item, task, true);
    }

    void patch(const LocalTask &item)
    {
        QString list, id;
        splitHref(item.href, &list, &id);
        const QJsonObject body = bodyOf(item.record);
        Reply reply;
        if (!m_client.call("PATCH", QStringLiteral("/lists/%1/tasks/%2").arg(Client::encode(list), Client::encode(id)), {},
                           &body, item.etag.toUtf8(), &reply)) return;
        if (reply.status / 100 == 2) {
            ++m_updated;
            pushed(item, parseTask(list, reply.json), false);
        } else if (reply.status == 404 || reply.status == 410) {
            gone(item);
        } else if (reply.status == 412) {
            reread(item, list, id);   // the server's copy changed after our pull
        } else {
            m_errors.append(failure(item, reply));
        }
    }

    // 412: read the server's current copy; it wins and the edit is kept as a copy.
    void reread(const LocalTask &item, const QString &list, const QString &id)
    {
        Reply reply;
        if (!m_client.call("GET", QStringLiteral("/lists/%1/tasks/%2").arg(Client::encode(list), Client::encode(id)), {},
                           nullptr, {}, &reply)) return;
        const RemoteTask task = parseTask(list, reply.json);
        if (reply.status == 200 && !task.deleted && !task.id.isEmpty()) fetched(task, &item, true);
        else if (reply.status == 404 || reply.status == 410 || task.deleted) gone(item);
        else m_errors.append(failure(item, reply));
    }

    void pushed(const LocalTask &item, const RemoteTask &task, bool created)
    {
        m_handled.insert(item.id);
        m_pushed.append(QVariantMap{{QStringLiteral("id"), item.id}, {QStringLiteral("href"), task.href()},
            {QStringLiteral("listId"), task.listId}, {QStringLiteral("listName"), m_listNames.value(task.listId)},
            {QStringLiteral("etag"), task.etag}, {QStringLiteral("updated"), task.updated},
            {QStringLiteral("completed"), task.completed}, {QStringLiteral("digest"), item.digest},
            {QStringLiteral("created"), created}});
    }

    const Job &m_job;
    Client m_client;
    QHash<QString, const LocalTask *> m_byHref;
    QSet<QString> m_handled;
    QMap<QString, QString> m_listNames;
    QString m_defaultList;
    QVariantList m_fetched, m_removed, m_detached, m_pushed, m_lists;
    QVariantMap m_markers;
    QStringList m_errors, m_conflictNames;
    int m_created = 0, m_updated = 0;
};

} // namespace

QVariantMap run(const Job &job)
{
    Engine engine(job);
    if (job.mode == Job::Mode::Sync) engine.sync();
    else engine.remove();
    return engine.result();
}

} // namespace QindaOffice::Mail::GoogleTasks
