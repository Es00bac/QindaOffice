// SPDX-License-Identifier: GPL-3.0-or-later
// GoogleTasksProvider: applying a finished job's confirmed facts to the store
// (GUI thread). See google_tasks_jobs.h for the result map.
#include "google_tasks_provider.h"

#include "google_tasks_mapping.h"

#include <QUuid>

namespace QindaOffice::Mail {
using namespace GoogleTasks;

namespace {
QString text(const QVariantMap &map, const char *key) { return map.value(QLatin1String(key)).toString(); }

const QStringList &remoteKeys()
{
    static const QStringList keys{QStringLiteral("remoteAccount"), QStringLiteral("remoteHref"), QStringLiteral("remoteEtag"),
                                  QStringLiteral("remoteList"), QStringLiteral("remoteListName"), QStringLiteral("remoteParent"),
                                  QStringLiteral("remoteUpdated"), QStringLiteral("remoteCompleted"), QStringLiteral("syncDigest")};
    return keys;
}

// A task that stays on this computer only: the kept-aside edit of a conflict.
QVariantMap localOnly(QVariantMap row)
{
    for (const QString &key : remoteKeys()) row.remove(key);
    QStringList categories = row.value(QStringLiteral("categories")).toStringList();
    const QString marker = QLatin1String(GoogleTasksProvider::kConflictCategory);
    if (!categories.contains(marker)) categories.append(marker);
    row.insert(QStringLiteral("categories"), categories);
    row.insert(QStringLiteral("syncState"), QStringLiteral("local"));
    return row;
}
} // namespace

QVariantMap GoogleTasksProvider::fetchedRow(const QVariantMap &entry, const QVariantMap &existing,
                                            QHash<QString, int> *nextOrder) const
{
    QVariantMap row = existing;
    const QVariantMap fields = entry.value(QStringLiteral("fields")).toMap();
    for (auto it = fields.cbegin(); it != fields.cend(); ++it) row.insert(it.key(), it.value());
    row.insert(QStringLiteral("id"), text(entry, "id"));
    if (existing.isEmpty()) {
        const QString status = text(fields, "status");
        row.insert(QStringLiteral("order"), (*nextOrder)[status]++);
        row.insert(QStringLiteral("priority"), QStringLiteral("Normal"));
        row.insert(QStringLiteral("assignee"), QString());
        // The Google list shows on the card as its category.
        if (!text(entry, "listName").isEmpty()) row.insert(QStringLiteral("categories"), QStringList{text(entry, "listName")});
    }
    row.insert(QStringLiteral("remoteAccount"), m_accountId);
    row.insert(QStringLiteral("remoteHref"), text(entry, "href"));
    row.insert(QStringLiteral("remoteEtag"), text(entry, "etag"));
    row.insert(QStringLiteral("remoteList"), text(entry, "listId"));
    row.insert(QStringLiteral("remoteListName"), text(entry, "listName"));
    row.insert(QStringLiteral("remoteParent"), text(entry, "parent"));
    row.insert(QStringLiteral("remoteUpdated"), text(entry, "updated"));
    row.insert(QStringLiteral("remoteCompleted"), text(entry, "completed"));
    row.insert(QStringLiteral("syncState"), QStringLiteral("synced"));
    row.insert(QStringLiteral("syncDigest"), digest(row));
    return row;
}

QVariantMap GoogleTasksProvider::pushedRow(const QVariantMap &entry, QVariantMap row) const
{
    row.insert(QStringLiteral("remoteAccount"), m_accountId);
    row.insert(QStringLiteral("remoteHref"), text(entry, "href"));
    row.insert(QStringLiteral("remoteEtag"), text(entry, "etag"));
    row.insert(QStringLiteral("remoteList"), text(entry, "listId"));
    row.insert(QStringLiteral("remoteListName"), text(entry, "listName"));
    row.insert(QStringLiteral("remoteUpdated"), text(entry, "updated"));
    row.insert(QStringLiteral("remoteCompleted"), text(entry, "completed"));
    // AGENT-NOTE: the digest of what was SENT, not of the row now: a task
    // edited during the upload keeps its edit and stays dirty for the next sync.
    row.insert(QStringLiteral("syncDigest"), text(entry, "digest"));
    row.insert(QStringLiteral("syncState"), QStringLiteral("synced"));
    return row;
}

void GoogleTasksProvider::apply(const QVariantMap &result)
{
    const QVariantMap markers = result.value(QStringLiteral("markers")).toMap();
    for (auto it = markers.cbegin(); it != markers.cend(); ++it) m_markers.insert(it.key(), it.value().toString());

    QHash<QString, int> nextOrder;   // per board column, for tasks new from the server
    for (const QVariant &value : m_store->tasks()) {
        const QVariantMap row = value.toMap();
        const QString status = text(row, "status");
        nextOrder[status] = qMax(nextOrder.value(status), row.value(QStringLiteral("order")).toInt() + 1);
    }
    QVariantList upserts;
    for (const QVariant &value : result.value(QStringLiteral("fetched")).toList()) {
        const QVariantMap entry = value.toMap();
        const QVariantMap existing = findRecord(text(entry, "id"));
        if (entry.value(QStringLiteral("localCopy")).toBool() && !existing.isEmpty()) {
            QVariantMap copy = localOnly(existing);
            copy.insert(QStringLiteral("id"), QStringLiteral("task:") + QUuid::createUuid().toString(QUuid::WithoutBraces));
            upserts.append(copy);
        }
        upserts.append(fetchedRow(entry, existing, &nextOrder));
    }
    for (const QVariant &value : result.value(QStringLiteral("detached")).toList()) {
        const QVariantMap row = findRecord(text(value.toMap(), "id"));
        if (!row.isEmpty()) upserts.append(localOnly(row));
    }
    for (const QVariant &value : result.value(QStringLiteral("pushed")).toList()) {
        const QVariantMap entry = value.toMap();
        const QVariantMap row = findRecord(text(entry, "id"));
        if (!row.isEmpty()) upserts.append(pushedRow(entry, row));
    }
    if (!upserts.isEmpty()) m_store->upsertMany(QStringLiteral("tasks"), upserts);
    for (const QVariant &value : result.value(QStringLiteral("removed")).toList())
        m_store->remove(QStringLiteral("tasks"), text(value.toMap(), "id"));
}

} // namespace QindaOffice::Mail
