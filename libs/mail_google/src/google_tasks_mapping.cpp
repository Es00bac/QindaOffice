// SPDX-License-Identifier: GPL-3.0-or-later
#include "google_tasks_mapping.h"

#include <QCryptographicHash>
#include <QDate>
#include <QJsonDocument>

namespace QindaOffice::Mail::GoogleTasks {
namespace {
QString str(const QJsonObject &o, const char *key) { return o.value(QLatin1String(key)).toString(); }
QString field(const QVariantMap &m, const char *key) { return m.value(QLatin1String(key)).toString(); }
} // namespace

QString RemoteTask::hrefOf(const QString &listId, const QString &taskId)
{
    return listId + QLatin1Char('/') + taskId;
}

RemoteTask parseTask(const QString &listId, const QJsonObject &json)
{
    RemoteTask task;
    task.listId = listId;
    task.id = str(json, "id");
    task.etag = str(json, "etag");
    task.title = str(json, "title");
    task.notes = str(json, "notes");
    task.status = str(json, "status");
    task.due = str(json, "due");
    task.completed = str(json, "completed");
    task.parent = str(json, "parent");
    task.updated = str(json, "updated");
    task.deleted = json.value(QLatin1String("deleted")).toBool();
    return task;
}

bool splitHref(const QString &href, QString *listId, QString *taskId)
{
    const qsizetype slash = href.indexOf(QLatin1Char('/'));
    if (slash <= 0 || slash == href.size() - 1) return false;
    *listId = href.left(slash);
    *taskId = href.mid(slash + 1);
    return true;
}

QString dueDateOf(const QString &stamp)
{
    const QDate date = QDate::fromString(stamp.left(10), Qt::ISODate);
    return date.isValid() ? date.toString(Qt::ISODate) : QString();
}

QString dueStampOf(const QString &date)
{
    const QDate parsed = QDate::fromString(date.left(10), Qt::ISODate);
    return parsed.isValid() ? parsed.toString(Qt::ISODate) + QStringLiteral("T00:00:00.000Z") : QString();
}

QString wireStatus(const QString &localStatus)
{
    return localStatus == QLatin1String("done") ? QStringLiteral("completed") : QStringLiteral("needsAction");
}

QString boardStatus(const QString &wire, const QString &currentLocal)
{
    if (wire == QLatin1String("completed")) return QStringLiteral("done");
    return currentLocal == QLatin1String("doing") ? currentLocal : QStringLiteral("todo");
}

QString digest(const QVariantMap &record)
{
    const QJsonObject canonical{{QStringLiteral("t"), field(record, "title")},
                                {QStringLiteral("n"), field(record, "description")},
                                {QStringLiteral("d"), dueDateOf(field(record, "dueDate"))},
                                {QStringLiteral("s"), wireStatus(field(record, "status"))}};
    return QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(canonical).toJson(QJsonDocument::Compact),
                                                        QCryptographicHash::Sha1).toHex());
}

QVariantMap syncedFields(const RemoteTask &task, const QString &currentLocal)
{
    return {{QStringLiteral("title"), task.title},
            {QStringLiteral("description"), task.notes},
            {QStringLiteral("dueDate"), dueDateOf(task.due)},
            {QStringLiteral("status"), boardStatus(task.status, currentLocal)}};
}

QJsonObject bodyOf(const QVariantMap &record)
{
    const auto orNull = [](const QString &value) { return value.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(value); };
    const bool done = wireStatus(field(record, "status")) == QLatin1String("completed");
    QJsonObject body{{QStringLiteral("title"), field(record, "title")},
                     {QStringLiteral("notes"), orNull(field(record, "description"))},
                     {QStringLiteral("due"), orNull(dueStampOf(field(record, "dueDate")))},
                     {QStringLiteral("status"), wireStatus(field(record, "status"))}};
    // Reopening a completed task: Google keeps `completed` until it is cleared.
    if (!done) body.insert(QStringLiteral("completed"), QJsonValue(QJsonValue::Null));
    return body;
}

} // namespace QindaOffice::Mail::GoogleTasks
