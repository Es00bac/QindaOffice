// SPDX-License-Identifier: GPL-3.0-or-later
#include "google_tasks_fake_server.h"

#include <QDateTime>
#include <QTimeZone>
#include <algorithm>
#include <utility>
#include <QJsonArray>
#include <QJsonDocument>

namespace {
QString s(const char *text) { return QString::fromLatin1(text); }
}

GoogleTasksFakeServer::GoogleTasksFakeServer()
    : http([this](const FakeHttpServer::Request &request) { return handle(request); })
{
}

QString GoogleTasksFakeServer::stamp()
{
    return QDateTime(QDate(2026, 10, 19), QTime(12, 0), QTimeZone::UTC).addSecs(++m_clock)
        .toString(QStringLiteral("yyyy-MM-dd'T'HH:mm:ss.000'Z'"));
}

GoogleTasksFakeServer::Task &GoogleTasksFakeServer::task(const QString &listId, const QString &taskId)
{
    for (List &list : lists)
        if (list.id == listId)
            for (Task &task : list.tasks)
                if (task.id == taskId) return task;
    static Task none;
    return none;
}

void GoogleTasksFakeServer::edit(const QString &listId, const QString &taskId, const std::function<void(Task &)> &change)
{
    Task &target = task(listId, taskId);
    change(target);
    ++target.version;
    target.updated = stamp();
}

GoogleTasksFakeServer::Task &GoogleTasksFakeServer::add(const QString &listId, const QString &id, const QString &title)
{
    for (List &list : lists) {
        if (list.id != listId) continue;
        Task task;
        task.id = id;
        task.title = title;
        task.updated = stamp();
        list.tasks.append(task);
        return list.tasks.last();
    }
    static Task none;
    return none;
}

const GoogleTasksFakeServer::List *GoogleTasksFakeServer::list(const QString &id) const
{
    for (const List &list : lists)
        if (list.id == id) return &list;
    return nullptr;
}

int GoogleTasksFakeServer::countOf(const QByteArray &method, const QString &needle) const
{
    int n = 0;
    for (const FakeHttpServer::Request &request : http.requests) n += request.method == method && request.path.contains(needle);
    return n;
}

QJsonObject GoogleTasksFakeServer::json(const Task &task) const
{
    QJsonObject out{{s("kind"), s("tasks#task")}, {s("id"), task.id}, {s("etag"), QStringLiteral("\"v%1\"").arg(task.version)},
                    {s("title"), task.title}, {s("status"), task.status}, {s("updated"), task.updated}};
    if (!task.notes.isEmpty()) out.insert(s("notes"), task.notes);
    if (!task.due.isEmpty()) out.insert(s("due"), task.due);
    if (!task.completed.isEmpty()) out.insert(s("completed"), task.completed);
    if (!task.parent.isEmpty()) out.insert(s("parent"), task.parent);
    if (task.deleted) out.insert(s("deleted"), true);
    if (task.hidden) out.insert(s("hidden"), true);
    return out;
}

FakeHttpServer::Reply GoogleTasksFakeServer::reply(int status, const QJsonObject &body)
{
    FakeHttpServer::Reply out;
    out.status = status;
    out.headers.append(qMakePair(QByteArray("Content-Type"), QByteArray("application/json")));
    if (status != 204) out.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    return out;
}

FakeHttpServer::Reply GoogleTasksFakeServer::handle(const FakeHttpServer::Request &request)
{
    if (scopeMissing)
        return reply(403, {{s("error"), QJsonObject{{s("code"), 403}, {s("message"), s("Request had insufficient authentication scopes.")},
            {s("errors"), QJsonArray{QJsonObject{{s("reason"), s("insufficientPermissions")}}}}, {s("status"), s("PERMISSION_DENIED")}}}});
    if (throttled) {
        FakeHttpServer::Reply busy = reply(429, {});
        busy.headers.append(qMakePair(QByteArray("Retry-After"), QByteArray("17")));
        return busy;
    }
    const QString prefix = QStringLiteral("/tasks/v1");
    const QStringList parts = request.path.mid(prefix.size()).split(QLatin1Char('/'), Qt::SkipEmptyParts);
    const auto paged = [&](const QJsonArray &items) {
        const int size = qMin(pageSize, request.query.queryItemValue(s("maxResults")).toInt() > 0
                                            ? request.query.queryItemValue(s("maxResults")).toInt() : 100);
        const int from = request.query.queryItemValue(s("pageToken")).toInt();
        QJsonArray page;
        for (int i = from; i < qMin<int>(items.size(), from + size); ++i) page.append(items.at(i));
        QJsonObject body{{s("items"), page}};
        if (from + size < items.size()) body.insert(s("nextPageToken"), QString::number(from + size));
        return reply(200, body);
    };
    if (parts.size() == 3 && parts[0] == s("users") && parts[2] == s("lists") && request.method == "GET") {
        QJsonArray items;
        for (const List &list : lists) items.append(QJsonObject{{s("id"), list.id}, {s("title"), list.title}});
        return paged(items);
    }
    if (parts.size() == 4 && parts[3] == s("@default") && !lists.isEmpty())
        return reply(200, {{s("id"), lists.first().id}, {s("title"), lists.first().title}});
    if (parts.value(0) != s("lists") || list(parts.value(1)) == nullptr) return reply(404, {{s("error"), QJsonObject{{s("message"), s("Not Found")}}}});
    List &target = *std::find_if(lists.begin(), lists.end(), [&](const List &l) { return l.id == parts[1]; });
    if (parts.size() == 3 && request.method == "GET") {
        const QString min = request.query.queryItemValue(s("updatedMin"));
        const bool deleted = request.query.queryItemValue(s("showDeleted")) == s("true");
        const bool completed = request.query.queryItemValue(s("showCompleted")) != s("false");
        const bool hidden = request.query.queryItemValue(s("showHidden")) == s("true");
        QJsonArray items;
        for (const Task &task : std::as_const(target.tasks)) {
            if ((task.deleted && !deleted) || (task.hidden && !hidden) || (task.status == s("completed") && !completed)) continue;
            if (!min.isEmpty() && task.updated < min) continue;
            items.append(json(task));
        }
        return paged(items);
    }
    if (parts.size() == 3 && request.method == "POST") {
        const QJsonObject body = QJsonDocument::fromJson(request.body).object();
        Task &created = add(target.id, QStringLiteral("srv%1").arg(m_nextId++), body.value(s("title")).toString());
        created.notes = body.value(s("notes")).toString();
        created.due = body.value(s("due")).toString();
        created.status = body.value(s("status")).toString(s("needsAction"));
        if (created.status == s("completed")) created.completed = stamp();
        return reply(200, json(created));
    }
    if (parts.size() == 4) {
        Task &item = task(target.id, parts[3]);
        if (item.id.isEmpty()) return reply(404, {{s("error"), QJsonObject{{s("message"), s("Not Found")}}}});
        if (request.method == "GET") return reply(200, json(item));
        if (request.method == "DELETE") {
            target.tasks.removeIf([&](const Task &t) { return t.id == parts[3]; });
            return reply(204, {});
        }
        if (request.method == "PATCH") {
            if (beforePatch) std::exchange(beforePatch, nullptr)();
            Task &now = task(target.id, parts[3]);
            const QByteArray match = request.headers.value("if-match");
            if (!match.isEmpty() && match != QStringLiteral("\"v%1\"").arg(now.version).toUtf8())
                return reply(412, {{s("error"), QJsonObject{{s("message"), s("Precondition Failed")}}}});
            const QJsonObject body = QJsonDocument::fromJson(request.body).object();
            ++now.version;
            now.updated = stamp();
            if (body.contains(s("title"))) now.title = body.value(s("title")).toString();
            if (body.contains(s("notes"))) now.notes = body.value(s("notes")).toString();
            if (body.contains(s("due"))) now.due = body.value(s("due")).toString();
            if (body.contains(s("status"))) now.status = body.value(s("status")).toString();
            now.completed = now.status == s("completed") ? stamp() : QString();
            return reply(200, json(now));
        }
    }
    return reply(400, {{s("error"), QJsonObject{{s("message"), s("Bad Request")}}}});
}
