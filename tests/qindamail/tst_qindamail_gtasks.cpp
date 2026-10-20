// SPDX-License-Identifier: GPL-3.0-or-later
// Google Tasks on QindaMail's Tasks board (D-114): which accounts build the
// provider, the account a new task goes to, write-through of add / edit /
// move / delete with the account's OAuth token (a stale token is refreshed
// and the request retried once), and a Tasks consent the user did not give
// being a notice - never the account's "needsSignIn".
// Everything runs against in-process servers on 127.0.0.1.

#include "mail_test_support.h"

#include "qindamail/src/account_runtime.h"

#include "google_tasks_fake_server.h"
#include "google_tasks_provider.h"
#include "oauth2_session.h"

#include <qindatk/local_productivity_store.h>

#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>

using namespace QindaOffice::Apps::Mail;

namespace {
QString q(const char *text) { return QString::fromLatin1(text); }
// One Google token: what the account's mail and calendar ask for (oauth2_profiles.cpp)...
const QString kBaseScopes = q("https://mail.google.com/ https://www.googleapis.com/auth/calendar");
// ...and with the Tasks box ticked on Google's consent page.
const QString kTasksScopes = kBaseScopes + q(" https://www.googleapis.com/auth/tasks");

int closedPort()
{
    QTcpServer probe;
    probe.listen(QHostAddress::LocalHost);
    const int port = probe.serverPort();
    probe.close();
    return port;
}

QVariantMap gmailDraft(MailService *service, bool tasks)
{
    QVariantMap draft = service->accountStore()->draftFor(q("gmail"), q("ada@gmail.com"));
    QVariantMap incoming = draft.value(q("incoming")).toMap();
    incoming.insert(q("host"), q("127.0.0.1"));         // mail has nobody to talk to: offline, not a sign-in
    incoming.insert(q("port"), closedPort());
    incoming.insert(q("security"), q("none"));
    draft.insert(q("incoming"), incoming);
    draft.insert(q("google"), QVariantMap{{q("tasks"), tasks}});
    // The preset's Google calendar and contacts would sync with Google's real servers.
    draft.insert(q("calendar"), QVariantMap{{q("protocol"), q("none")}});
    draft.insert(q("contacts"), QVariantMap{{q("protocol"), q("none")}});
    QVariantMap oauth = draft.value(q("oauth")).toMap();
    oauth.insert(q("clientId"), q("synthetic-client.apps.googleusercontent.com"));
    draft.insert(q("oauth"), oauth);
    return draft;
}

// A token endpoint that hands out the listed access tokens in turn.
struct TokenServer {
    explicit TokenServer(QStringList tokens, QString scope)
        : http([this](const FakeHttpServer::Request &) {
              FakeHttpServer::Reply reply;
              reply.headers.append(qMakePair(QByteArray("Content-Type"), QByteArray("application/json")));
              reply.body = QJsonDocument(QJsonObject{{q("access_token"), issued.value(qMin<int>(served++, issued.size() - 1))},
                                                     {q("token_type"), q("Bearer")}, {q("expires_in"), 3600},
                                                     {q("scope"), granted}}).toJson(QJsonDocument::Compact);
              return reply;
          })
        , issued(std::move(tokens)), granted(std::move(scope))
    {
    }
    FakeHttpServer http;
    QStringList issued;
    QString granted;
    int served = 0;
};
} // namespace

class TestMailGoogleTasks : public QObject {
    Q_OBJECT

    // The account's session pointed at the local token endpoint, signed in.
    static void signIn(AccountRuntime *rt, TokenServer &tokens)
    {
        QVERIFY(rt->oauth() != nullptr);
        rt->oauth()->setEndpoints(QUrl(tokens.http.origin() + q("/authorize")), QUrl(tokens.http.origin() + q("/token")));
        rt->oauth()->setRefreshToken(q("RT-synthetic-refresh"));
    }

private slots:
    void providerIsBuiltOnlyForGoogleSignInWithTasksOn()
    {
        MailTest::Env env;
        MailService *service = env.service.get();
        const QVariantMap on = service->addAccount(gmailDraft(service, true));
        QVERIFY2(on.value(q("ok")).toBool(), qPrintable(on.value(q("error")).toString()));
        AccountRuntime *rt = service->runtime(on.value(q("id")).toString());
        QVERIFY(rt != nullptr && rt->googleTasks() != nullptr);
        QCOMPARE(rt->googleTasks()->property("accountId").toString(), rt->id());
        QCOMPARE(rt->mechanismFor(q("gtasks")), q("bearer"));
        QVERIFY(rt->usesOAuth(q("gtasks")));
        QCOMPARE(AccountRuntime::oauthResourceFor(q("gtasks")), q("tasks"));
        QVERIFY(rt->oauth() != nullptr);

        // Tasks switched off: no provider.
        MailTest::Env off;
        const QVariantMap none = off.service->addAccount(gmailDraft(off.service.get(), false));
        QVERIFY(off.service->runtime(none.value(q("id")).toString())->googleTasks() == nullptr);

        // An app-password Gmail account is mail only (D-112), even with the switch saved on.
        MailTest::Env plain;
        QVariantMap draft = gmailDraft(plain.service.get(), true);
        QVariantMap incoming = draft.value(q("incoming")).toMap();
        incoming.insert(q("authMechanism"), q("plain"));
        draft.insert(q("incoming"), incoming);
        QVariantMap outgoing = draft.value(q("outgoing")).toMap();
        outgoing.insert(q("authMechanism"), q("plain"));
        draft.insert(q("outgoing"), outgoing);
        const QVariantMap added = plain.service->addAccount(draft, q("app-password"));
        QVERIFY2(added.value(q("ok")).toBool(), qPrintable(added.value(q("error")).toString()));
        AccountRuntime *mailOnly = plain.service->runtime(added.value(q("id")).toString());
        QVERIFY(mailOnly != nullptr && mailOnly->googleTasks() == nullptr);
        QVERIFY(mailOnly->oauth() == nullptr);
        QCOMPARE(plain.service->taskTargets().size(), 1);
        QCOMPARE(service->taskTargets().size(), 2);
    }

    void theBoardWritesThroughWithARefreshedToken()
    {
        MailTest::Env env;
        MailService *service = env.service.get();
        GoogleTasksFakeServer google;
        google.lists = {{q("L1"), q("My Tasks"), {}}};
        google.http.authorization = "Bearer tok-fresh";
        TokenServer tokens({q("tok-stale"), q("tok-fresh")}, kTasksScopes);
        const QString id = service->addAccount(gmailDraft(service, true)).value(q("id")).toString();
        AccountRuntime *rt = service->runtime(id);
        rt->googleTasks()->setProperty("baseUrl", google.baseUrl());
        signIn(rt, tokens);

        QSignalSpy finished(service, &MailService::operationFinished);
        // Nothing chosen: a new task stays on this computer and calls no server.
        const QString local = service->addTask(q("Stays here"));
        QVERIFY(!local.isEmpty());
        QCOMPARE(service->store()->record(q("tasks"), local).value(q("remoteAccount")).toString(), QString());
        QCOMPARE(google.http.requests.size(), 0);

        service->setTaskTarget(id);
        QCOMPARE(service->taskTarget(), id);
        const QString taskId = service->addTask(q("Call Ada"));
        QTRY_COMPARE(google.countOf("POST", q("/lists/L1/tasks")), 1);   // the stale token was refused, then the retry went out
        QCOMPARE(tokens.served, 2);
        QTRY_VERIFY(!service->store()->record(q("tasks"), taskId).value(q("remoteHref")).toString().isEmpty());
        QCOMPARE(service->store()->record(q("tasks"), taskId).value(q("remoteAccount")).toString(), id);
        QVERIFY(service->accountById(id).value(q("status")).toString() != q("needsSignIn"));

        QString request = service->updateTask({{q("taskId"), taskId}, {q("title"), q("Call Ada Lovelace")}});
        QCOMPARE(MailTest::waitState(finished, request).first, q("accepted"));
        QCOMPARE(google.countOf("PATCH"), 1);
        QCOMPARE(google.list(q("L1"))->tasks.first().title, q("Call Ada Lovelace"));

        // In progress has no Google equivalent: moving there is not a write.
        service->moveTask(q("mv-doing"), taskId, q("doing"), 0);
        QCOMPARE(MailTest::waitState(finished, q("mv-doing")).first, q("accepted"));
        QCOMPARE(google.countOf("PATCH"), 1);
        service->moveTask(q("mv-done"), taskId, q("done"), 0);
        QCOMPARE(MailTest::waitState(finished, q("mv-done")).first, q("accepted"));
        QCOMPARE(google.countOf("PATCH"), 2);
        QCOMPARE(google.list(q("L1"))->tasks.first().status, q("completed"));

        request = service->deleteTask(taskId);
        QCOMPARE(MailTest::waitState(finished, request).first, q("accepted"));
        QVERIFY(google.list(q("L1"))->tasks.isEmpty());
        QVERIFY(service->store()->record(q("tasks"), taskId).isEmpty());
        QVERIFY(!service->store()->record(q("tasks"), local).isEmpty());
    }

    void aSyncCycleBringsGoogleTasksOnTheBoard()
    {
        MailTest::Env env;
        MailService *service = env.service.get();
        GoogleTasksFakeServer google;
        google.lists = {{q("L1"), q("My Tasks"), {}}};
        google.http.authorization = "Bearer tok-1";
        google.add(q("L1"), q("t1"), q("Water plants")).due = q("2026-10-30T00:00:00.000Z");
        TokenServer tokens({q("tok-1")}, kTasksScopes);
        const QString id = service->addAccount(gmailDraft(service, true)).value(q("id")).toString();
        AccountRuntime *rt = service->runtime(id);
        rt->googleTasks()->setProperty("baseUrl", google.baseUrl());
        signIn(rt, tokens);

        QSignalSpy finished(service, &MailService::operationFinished);
        MailTest::waitState(finished, service->syncAccount(id));
        QTRY_VERIFY(service->store()->tasks().size() == 1);
        const QVariantList columns = service->taskColumns();
        QCOMPARE(columns.first().toMap().value(q("tasks")).toList().size(), 1);
        const QVariantMap card = columns.first().toMap().value(q("tasks")).toList().first().toMap();
        QCOMPARE(card.value(q("title")).toString(), q("Water plants"));
        QCOMPARE(card.value(q("dueDate")).toString(), q("2026-10-30"));
        QCOMPARE(card.value(q("accountId")).toString(), id);
        QCOMPARE(card.value(q("categories")).toStringList(), QStringList{q("My Tasks")});
    }

    void aMissingTasksConsentIsANoticeNotASignInFailure()
    {
        MailTest::Env env;
        MailService *service = env.service.get();
        GoogleTasksFakeServer google;
        google.lists = {{q("L1"), q("My Tasks"), {}}};
        TokenServer tokens({q("tok-1")}, kBaseScopes);   // the user unticked Google Tasks
        const QString id = service->addAccount(gmailDraft(service, true)).value(q("id")).toString();
        AccountRuntime *rt = service->runtime(id);
        rt->googleTasks()->setProperty("baseUrl", google.baseUrl());
        signIn(rt, tokens);
        service->setTaskTarget(id);

        QSignalSpy notices(service, &MailService::notify);
        QSignalSpy finished(service, &MailService::operationFinished);
        const QString taskId = service->addTask(q("Never leaves"));
        QTRY_VERIFY(!notices.isEmpty());
        QCOMPARE(notices.first().at(0).toString(), q("Google Tasks needs permission"));
        QVERIFY(notices.first().at(1).toString().contains(q("Google Tasks")));
        QCOMPARE(google.http.requests.size(), 0);                      // no request without the scope
        QVERIFY(!service->store()->record(q("tasks"), taskId).isEmpty());   // the task is kept
        QVERIFY(service->accountById(id).value(q("status")).toString() != q("needsSignIn"));
        QVERIFY(rt->lastError().isEmpty() || !rt->lastError().contains(q("Google Tasks")));

        // The sync cycle repeats the attempt but says it once.
        MailTest::waitState(finished, service->syncAccount(id));
        MailTest::waitState(finished, service->syncAccount(id));
        QCOMPARE(notices.size(), 1);
        QVERIFY(service->accountById(id).value(q("status")).toString() != q("needsSignIn"));
    }
};

MAIL_TEST_MAIN(TestMailGoogleTasks)
#include "tst_qindamail_gtasks.moc"
