// SPDX-License-Identifier: GPL-3.0-or-later
// GoogleTasksProvider against an in-process Google Tasks service (D-114):
// first sync over three lists (two pages of lists) with paging and completed/hidden/deleted tasks,
// incremental updatedMin sync, the "doing" column rule, create/patch/delete
// write-through with If-Match, 412 and both-sides-changed conflicts, a missing
// scope (consentRequired), a dead token, throttling, and a leak audit.
#include "google_tasks_fake_server.h"
#include "google_tasks_mapping.h"
#include "google_tasks_provider.h"

#include "exchange_test_support.h"

#include <qindatk/local_productivity_store.h>

#include <QJsonDocument>
#include <QTemporaryDir>

using namespace QindaOffice::Mail;
using namespace ExchangeTest;

namespace {
const QString kToken = QStringLiteral("ya29.google-Tasks_Access.Token-4242");
QString q(const char *text) { return QString::fromLatin1(text); }

struct Fixture {
    Fixture()
    {
        server.lists = {{q("L1"), q("My Tasks"), {}}, {q("L2"), q("Work"), {}}, {q("L3"), q("Someday"), {}}};
        server.http.authorization = "Bearer " + kToken.toUtf8();
        auto &shop = server.add(q("L1"), q("a1"), q("Buy milk"));
        shop.notes = q("2 litres");
        shop.due = q("2026-10-25T00:00:00.000Z");
        auto &done = server.add(q("L1"), q("a2"), q("Pay rent"));
        done.status = q("completed");
        done.completed = q("2026-10-18T09:00:00.000Z");
        done.hidden = true;
        auto &sub = server.add(q("L1"), q("a3"), q("Pick brand"));
        sub.parent = q("a1");
        server.add(q("L2"), q("b1"), q("Write report"));
        server.add(q("L2"), q("b2"), q("Gone before we met")).deleted = true;
        store.setFilePath(dir.filePath(QStringLiteral("store.json")));
        provider.setProperty("accountId", q("g1"));
        provider.setProperty("baseUrl", server.baseUrl());
        provider.setStore(&store);
        provider.setSecret(kToken, q("bearer"));
    }
    QVariantMap sync()
    {
        QSignalSpy spy(&provider, &GoogleTasksProvider::syncFinished);
        provider.sync(q("sync"));
        return waitFor(spy);
    }
    QVariantMap remove(const QString &id)
    {
        QSignalSpy spy(&provider, &GoogleTasksProvider::changeFinished);
        provider.removeRemote(q("rm"), q("tasks"), id);
        return waitFor(spy);
    }
    QVariantMap task(const QString &title) const { return byTitle(store.tasks(), title); }
    void edit(const QString &title, const QVariantMap &changes)
    {
        QVariantMap row = task(title);
        for (auto it = changes.cbegin(); it != changes.cend(); ++it) row.insert(it.key(), it.value());
        store.upsert(q("tasks"), row);
    }
    QTemporaryDir dir;
    GoogleTasksFakeServer server;
    QindaTK::LocalProductivityStore store;
    GoogleTasksProvider provider;
};
} // namespace

class GoogleTasksTest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { LogCapture::install(); }

    void mappingKeepsDatesAndDoingApart()
    {
        using namespace GoogleTasks;
        QCOMPARE(dueDateOf(q("2026-10-25T00:00:00.000Z")), q("2026-10-25"));
        QCOMPARE(dueStampOf(q("2026-10-25")), q("2026-10-25T00:00:00.000Z"));
        QVERIFY(dueStampOf(QString()).isEmpty());
        QCOMPARE(boardStatus(q("needsAction"), q("doing")), q("doing"));
        QCOMPARE(boardStatus(q("needsAction"), q("done")), q("todo"));
        QCOMPARE(boardStatus(q("completed"), q("doing")), q("done"));
        const QVariantMap todo{{q("title"), q("x")}, {q("status"), q("todo")}};
        QVariantMap doing = todo;
        doing.insert(q("status"), q("doing"));
        QCOMPARE(digest(todo), digest(doing));   // To do <-> In progress is not an edit
        doing.insert(q("status"), q("done"));
        QVERIFY(digest(todo) != digest(doing));
    }

    void firstSyncPagesTwoListsAndMapsFields()
    {
        Fixture f;
        const QVariantMap result = f.sync();
        QVERIFY2(result.value(q("ok")).toBool(), qPrintable(errorOf(result)));
        QCOMPARE(result.value(q("fetched")).toInt(), 4);          // the deleted b2 is not created
        QCOMPARE(f.store.tasks().size(), 4);
        int pages = 0;
        for (const FakeHttpServer::Request &request : f.server.http.requests) {
            pages += request.query.hasQueryItem(q("pageToken"));
            if (request.path.endsWith(q("/tasks"))) {
                QCOMPARE(request.query.queryItemValue(q("showCompleted")), q("true"));
                QCOMPARE(request.query.queryItemValue(q("showHidden")), q("true"));
                QCOMPARE(request.query.queryItemValue(q("showDeleted")), q("true"));
                QVERIFY(!request.query.hasQueryItem(q("updatedMin")));   // the first pull reads everything
            }
        }
        QVERIFY(pages >= 2);                                       // lists and L1's tasks both paged
        const QVariantMap milk = f.task(q("Buy milk"));
        QVERIFY(milk.value(q("id")).toString().startsWith(q("gtask:g1:")));
        QCOMPARE(milk.value(q("description")).toString(), q("2 litres"));
        QCOMPARE(milk.value(q("dueDate")).toString(), q("2026-10-25"));
        QCOMPARE(milk.value(q("status")).toString(), q("todo"));
        QCOMPARE(milk.value(q("remoteHref")).toString(), q("L1/a1"));
        QCOMPARE(milk.value(q("remoteAccount")).toString(), q("g1"));
        QCOMPARE(milk.value(q("remoteEtag")).toString(), q("\"v1\""));
        QCOMPARE(milk.value(q("categories")).toStringList(), QStringList{q("My Tasks")});
        QCOMPARE(f.task(q("Pay rent")).value(q("status")).toString(), q("done"));   // completed + hidden
        QCOMPARE(f.task(q("Pick brand")).value(q("remoteParent")).toString(), q("a1"));
        QCOMPARE(f.task(q("Write report")).value(q("categories")).toStringList(), QStringList{q("Work")});
        QVERIFY(f.task(q("Gone before we met")).isEmpty());
    }

    void incrementalSyncAsksForChangesAndKeepsDoing()
    {
        Fixture f;
        QVERIFY(f.sync().value(q("ok")).toBool());
        f.edit(q("Buy milk"), {{q("status"), q("doing")}});          // a board move, not an edit
        f.server.http.requests.clear();
        QVariantMap again = f.sync();
        QVERIFY(again.value(q("ok")).toBool());
        QCOMPARE(again.value(q("fetched")).toInt(), 0);
        QCOMPARE(f.server.countOf("PATCH"), 0);
        QCOMPARE(f.server.countOf("POST"), 0);
        for (const FakeHttpServer::Request &request : f.server.http.requests)
            if (request.path.endsWith(q("/tasks")) && !request.path.contains(q("/L3/")))   // L3 is empty: no stamp to resume from
                QVERIFY2(request.query.hasQueryItem(q("updatedMin")), qPrintable(request.rawTarget));

        f.server.edit(q("L1"), q("a1"), [](GoogleTasksFakeServer::Task &t) { t.title = q("Buy oat milk"); });
        f.server.edit(q("L2"), q("b1"), [](GoogleTasksFakeServer::Task &t) { t.deleted = true; });
        again = f.sync();
        QCOMPARE(again.value(q("fetched")).toInt(), 1);
        QCOMPARE(again.value(q("deleted")).toInt(), 1);
        QCOMPARE(f.task(q("Buy oat milk")).value(q("status")).toString(), q("doing"));   // still needsAction there
        QVERIFY(f.task(q("Write report")).isEmpty());
        // Completed remotely: it moves to Done; reopened remotely: back to To do.
        f.server.edit(q("L1"), q("a1"), [](GoogleTasksFakeServer::Task &t) { t.status = q("completed"); });
        QVERIFY(f.sync().value(q("ok")).toBool());
        QCOMPARE(f.task(q("Buy oat milk")).value(q("status")).toString(), q("done"));
        f.server.edit(q("L1"), q("a1"), [](GoogleTasksFakeServer::Task &t) { t.status = q("needsAction"); });
        QVERIFY(f.sync().value(q("ok")).toBool());
        QCOMPARE(f.task(q("Buy oat milk")).value(q("status")).toString(), q("todo"));
    }

    void fullSyncRemovesWhatTheServerForgot()
    {
        Fixture f;
        QVERIFY(f.sync().value(q("ok")).toBool());
        f.server.lists[1].tasks.clear();                              // purged, no tombstone
        GoogleTasksProvider fresh;                                    // a new process: no markers
        fresh.setProperty("accountId", q("g1"));
        fresh.setProperty("baseUrl", f.server.baseUrl());
        fresh.setStore(&f.store);
        fresh.setSecret(kToken, q("bearer"));
        QSignalSpy spy(&fresh, &GoogleTasksProvider::syncFinished);
        fresh.sync(q("fresh"));
        const QVariantMap result = waitFor(spy);
        QVERIFY2(result.value(q("ok")).toBool(), qPrintable(errorOf(result)));
        QCOMPARE(result.value(q("deleted")).toInt(), 1);
        QVERIFY(f.task(q("Write report")).isEmpty());
    }

    void writeThroughCreatesPatchesAndDeletes()
    {
        Fixture f;
        QVERIFY(f.sync().value(q("ok")).toBool());
        f.store.upsert(q("tasks"), {{q("id"), q("task:new")}, {q("title"), q("Call Ada")}, {q("status"), q("todo")},
                                    {q("dueDate"), q("2026-11-02")}, {q("remoteAccount"), q("g1")}});
        QVariantMap result = f.sync();
        QVERIFY2(result.value(q("ok")).toBool(), qPrintable(errorOf(result)));
        QCOMPARE(result.value(q("pushed")).toInt(), 1);
        QCOMPARE(f.server.countOf("POST", q("/lists/L1/tasks")), 1);   // @default resolved to the first list
        const QVariantMap created = f.task(q("Call Ada"));
        QCOMPARE(created.value(q("id")).toString(), q("task:new"));    // keeps its local identity
        QVERIFY(created.value(q("remoteHref")).toString().startsWith(q("L1/srv")));
        QCOMPARE(f.server.list(q("L1"))->tasks.last().due, q("2026-11-02T00:00:00.000Z"));
        f.server.http.requests.clear();
        QCOMPARE(f.sync().value(q("pushed")).toInt(), 0);              // nothing dirty, nothing re-sent
        QCOMPARE(f.server.countOf("POST") + f.server.countOf("PATCH"), 0);

        f.edit(q("Call Ada"), {{q("title"), q("Call Ada Lovelace")}, {q("dueDate"), QString()}, {q("status"), q("done")}});
        f.server.http.requests.clear();
        result = f.sync();
        QVERIFY2(result.value(q("ok")).toBool(), qPrintable(errorOf(result)));
        QCOMPARE(f.server.countOf("PATCH"), 1);
        const FakeHttpServer::Request &patch = f.server.http.requests.last().method == "PATCH" ? f.server.http.requests.last()
                                                                                                : f.server.http.requests.first();
        QVERIFY(patch.headers.value("if-match").startsWith("\"v"));
        const QJsonObject body = QJsonDocument::fromJson(patch.body).object();
        QVERIFY(body.value(q("due")).isNull() && body.contains(q("due")));
        QCOMPARE(body.value(q("status")).toString(), q("completed"));
        QCOMPARE(f.server.list(q("L1"))->tasks.last().title, q("Call Ada Lovelace"));
        QCOMPARE(f.task(q("Call Ada Lovelace")).value(q("syncState")).toString(), q("synced"));

        const QString id = f.task(q("Call Ada Lovelace")).value(q("id")).toString();
        const int before = f.server.list(q("L1"))->tasks.size();
        result = f.remove(id);
        QVERIFY2(result.value(q("ok")).toBool(), qPrintable(errorOf(result)));
        QCOMPARE(f.server.list(q("L1"))->tasks.size(), before - 1);
        QVERIFY(f.task(q("Call Ada Lovelace")).isEmpty());
        QVERIFY(!f.remove(q("task:nope")).value(q("ok")).toBool());   // not synced: refused, no request
    }

    void overlappingSyncsRunOneAfterAnotherAndNeverCreateTwice()
    {
        Fixture f;
        QVERIFY(f.sync().value(q("ok")).toBool());
        f.store.upsert(q("tasks"), {{q("id"), q("task:once")}, {q("title"), q("Only once")}, {q("status"), q("todo")}, {q("remoteAccount"), q("g1")}});
        QSignalSpy spy(&f.provider, &GoogleTasksProvider::syncFinished);
        for (const char *id : {"a", "b", "c"}) QVERIFY(f.provider.sync(q(id)));   // three write-throughs in a row
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 3, 20000);
        QCOMPARE(f.server.countOf("POST"), 1);
        QStringList ids;
        for (const QList<QVariant> &args : std::as_const(spy)) {
            ids.append(args.at(0).toString());
            QVERIFY2(args.at(1).toMap().value(q("ok")).toBool(), qPrintable(errorOf(args.at(1).toMap())));
        }
        QCOMPARE(ids, (QStringList{q("a"), q("b"), q("c")}));
    }

    void anEditLosingTheRaceKeepsTheServerAndTheCopy()
    {
        Fixture f;
        QVERIFY(f.sync().value(q("ok")).toBool());
        f.edit(q("Buy milk"), {{q("title"), q("Buy milk and eggs")}});
        // Another client edits after our pull, before our PATCH: 412.
        f.server.beforePatch = [&f] {
            f.server.edit(q("L1"), q("a1"), [](GoogleTasksFakeServer::Task &t) { t.title = q("Buy cheese"); });
        };
        QVariantMap result = f.sync();
        QVERIFY2(result.value(q("ok")).toBool(), qPrintable(errorOf(result)));
        QCOMPARE(result.value(q("conflictNames")).toStringList(), QStringList{q("Buy milk and eggs")});
        QCOMPARE(f.task(q("Buy cheese")).value(q("remoteHref")).toString(), q("L1/a1"));   // the server's wins
        const QVariantMap copy = f.task(q("Buy milk and eggs"));                           // the edit is kept
        QVERIFY(copy.value(q("remoteAccount")).toString().isEmpty());
        QVERIFY(copy.value(q("categories")).toStringList().contains(q("Sync conflict")));
        QCOMPARE(f.server.list(q("L1"))->tasks.first().title, q("Buy cheese"));

        // Both sides changed before the pull: the same policy, no write at all.
        f.edit(q("Buy cheese"), {{q("title"), q("Buy brie")}});
        f.server.edit(q("L1"), q("a1"), [](GoogleTasksFakeServer::Task &t) { t.title = q("Buy feta"); });
        f.server.http.requests.clear();
        result = f.sync();
        QCOMPARE(result.value(q("conflictNames")).toStringList(), QStringList{q("Buy brie")});
        QCOMPARE(f.server.countOf("PATCH"), 0);
        QVERIFY(!f.task(q("Buy feta")).isEmpty());

        // Deleted on the server while edited here: it stays, as a local task.
        f.edit(q("Write report"), {{q("title"), q("Write the report")}});
        f.server.edit(q("L2"), q("b1"), [](GoogleTasksFakeServer::Task &t) { t.deleted = true; });
        result = f.sync();
        QCOMPARE(result.value(q("conflictNames")).toStringList(), QStringList{q("Write the report")});
        QVERIFY(f.task(q("Write the report")).value(q("remoteHref")).toString().isEmpty());
    }

    void aMissingScopeIsAConsentGapNotASignInFailure()
    {
        Fixture f;
        f.server.scopeMissing = true;
        const QVariantMap result = f.sync();
        QVERIFY(!result.value(q("ok")).toBool());
        QCOMPARE(result.value(q("state")).toString(), q("rejected"));
        QVERIFY(result.value(q("consentRequired")).toBool());
        QVERIFY(!result.value(q("authRejected")).toBool());
        QVERIFY(errorOf(result).contains(q("Google Tasks")));
        QVERIFY(f.store.tasks().isEmpty());
    }

    void aDeadTokenIsAnAuthRejectionAndThrottlingIsOffline()
    {
        Fixture f;
        f.provider.setSecret(q("expired-token-0001"), q("bearer"));
        QVariantMap result = f.sync();
        QVERIFY(result.value(q("authRejected")).toBool());
        QVERIFY(!result.value(q("consentRequired")).toBool());
        QVERIFY(errorOf(result).contains(q("HTTP 401")));
        f.provider.setSecret(kToken, q("bearer"));                  // the host's one retry with a fresh token
        QVERIFY(f.sync().value(q("ok")).toBool());

        f.server.throttled = true;
        result = f.sync();
        QCOMPARE(result.value(q("state")).toString(), q("offline"));
        QVERIFY(result.value(q("retryable")).toBool());
        QCOMPARE(result.value(q("retryAfterSeconds")).toInt(), 17);
        QCOMPARE(f.store.tasks().size(), 4);                          // nothing lost
    }

    void theTokenNeverAppearsAnywhere()
    {
        Fixture f;
        QVERIFY(f.sync().value(q("ok")).toBool());
        f.store.upsert(q("tasks"), {{q("id"), q("task:n")}, {q("title"), q("Leak check")}, {q("status"), q("todo")}, {q("remoteAccount"), q("g1")}});
        QVERIFY(f.sync().value(q("ok")).toBool());
        f.provider.setSecret(q("expired-token-0001"), q("bearer"));
        f.sync();
        f.server.scopeMissing = true;
        f.provider.setSecret(kToken, q("bearer"));
        f.sync();
        QVERIFY(f.store.save());
        for (const QString &secret : {kToken, q("expired-token-0001")}) {
            QCOMPARE(f.provider.property("lastError").toString().contains(secret), false);
        }
        auditSecrets({kToken.toUtf8(), QByteArray("expired-token-0001"), kToken.toUtf8().toBase64()}, f.store.filePath());
        // The token reached the server only in the Authorization header.
        for (const FakeHttpServer::Request &request : f.server.http.requests)
            QVERIFY(!request.rawTarget.contains(kToken) && !request.body.contains(kToken.toUtf8()));
    }
};

QTEST_MAIN(GoogleTasksTest)
#include "tst_mail_google_tasks.moc"
