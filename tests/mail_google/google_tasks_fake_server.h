// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// An in-process Google Tasks v1 service on 127.0.0.1 (over FakeHttpServer):
// task lists and tasks with etags and `updated` stamps, pageToken paging,
// the show* / updatedMin filters, If-Match on PATCH, and fault injection
// (a missing scope, throttling). No real network is ever used.

#include "fake_http_server.h"

#include <QJsonObject>
#include <functional>

class GoogleTasksFakeServer {
public:
    struct Task {
        QString id, title, notes, status = QStringLiteral("needsAction"), due, completed, parent, updated;
        bool deleted = false, hidden = false;
        int version = 1;
    };
    struct List {
        QString id, title;
        QList<Task> tasks;
    };

    GoogleTasksFakeServer();
    QString baseUrl() const { return http.origin() + QStringLiteral("/tasks/v1"); }

    // Test-side edits, as another client would make them (bump etag + updated).
    Task &task(const QString &listId, const QString &taskId);
    void edit(const QString &listId, const QString &taskId, const std::function<void(Task &)> &change);
    Task &add(const QString &listId, const QString &id, const QString &title);
    const List *list(const QString &id) const;
    int countOf(const QByteArray &method, const QString &needle = {}) const;

    FakeHttpServer http;
    QList<List> lists;               // the first one is "@default"
    int pageSize = 2;
    // 403 "insufficient scopes" for every request / 429 with Retry-After.
    bool scopeMissing = false, throttled = false;
    // Runs once, just before the next PATCH is evaluated (a concurrent edit).
    std::function<void()> beforePatch;

private:
    FakeHttpServer::Reply handle(const FakeHttpServer::Request &request);
    QJsonObject json(const Task &task) const;
    static FakeHttpServer::Reply reply(int status, const QJsonObject &body);
    QString stamp();
    int m_clock = 0, m_nextId = 1;
};
