// SPDX-License-Identifier: GPL-3.0-or-later
// End-to-end Gmail + Google Calendar integration in QindaMail:
// - Full Google account lifecycle against in-process OAuth token server,
//   IMAP XOAUTH2 server (with Gmail SPECIAL-USE folders including localized
//   \All archive), SMTP XOAUTH2 server (serverFilesSentMail), and Google
//   Calendar REST v3 server (primary + secondary + read-only calendars).
// - Automatic token refresh + single retry after auth rejection.
// - Multi-calendar discovery via refreshCalendars() and write-through of
//   event create/update/delete.
// - Calendar consent gap isolation (unticked Calendar box emits a notice
//   while Gmail keeps syncing cleanly).
// - AccountDialog fixes: Google Workspace custom domains keep the Google
//   preset, legacy Google CalDAV accounts upgrade to gcal on save, and
//   cancelSignIn aborts a pending browser OAuth flow.

#include "fake_imap_server.h"
#include "fake_mail_server.h"
#include "mail_test_support.h"

#include "qindamail/src/account_runtime.h"
#include "qindamail/src/mail_host.h"

#include "google_calendar_fake_server.h"
#include "google_calendar_provider.h"
#include "oauth2_session.h"

#include <qindatk/local_productivity_store.h>

#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickWindow>

#include "support/quick_dump.h"

#include <algorithm>

using namespace QindaOffice::Apps::Mail;

namespace {

QString q(const char *s) { return QString::fromLatin1(s); }

QQuickItem *findNamed(QQuickItem *root, const QString &name)
{
    if (root == nullptr) return nullptr;
    if (root->objectName() == name) return root;
    for (QQuickItem *child : root->childItems()) {
        if (QQuickItem *found = findNamed(child, name)) return found;
    }
    return nullptr;
}

const QString kFullScopes = q("https://mail.google.com/ https://www.googleapis.com/auth/calendar");
const QString kMailOnlyScopes = q("https://mail.google.com/");

struct TokenServer {
    explicit TokenServer(QStringList tokens, QString scope)
        : http([this](const FakeHttpServer::Request &) {
              FakeHttpServer::Reply reply;
              reply.headers.append(qMakePair(QByteArray("Content-Type"), QByteArray("application/json")));
              const QString tok = issued.value(qMin<int>(served++, int(issued.size()) - 1));
              reply.body = QJsonDocument(QJsonObject{
                  {q("access_token"), tok}, {q("token_type"), q("Bearer")},
                  {q("expires_in"), 3600}, {q("scope"), granted}
              }).toJson(QJsonDocument::Compact);
              return reply;
          })
        , issued(std::move(tokens))
        , granted(std::move(scope))
    {
    }
    FakeHttpServer http;
    QStringList issued;
    QString granted;
    int served = 0;
};

QVariantMap gmailAccount(MailService *service, quint16 imapPort, quint16 smtpPort,
                         const QString &address = q("ada@gmail.com"))
{
    QVariantMap draft = service->accountStore()->draftFor(q("gmail"), address, q("Ada Lovelace"));
    QVariantMap in = draft.value(q("incoming")).toMap();
    in.insert(q("host"), q("127.0.0.1"));
    in.insert(q("port"), imapPort);
    in.insert(q("security"), q("none"));
    draft.insert(q("incoming"), in);
    QVariantMap out = draft.value(q("outgoing")).toMap();
    out.insert(q("host"), q("127.0.0.1"));
    out.insert(q("port"), smtpPort);
    out.insert(q("security"), q("none"));
    draft.insert(q("outgoing"), out);
    QVariantMap oauth = draft.value(q("oauth")).toMap();
    oauth.insert(q("clientId"), q("synthetic-client.apps.googleusercontent.com"));
    draft.insert(q("oauth"), oauth);
    draft.insert(q("contacts"), QVariantMap{{q("protocol"), q("none")}});
    draft.insert(q("google"), QVariantMap{{q("tasks"), false}, {q("drive"), false}});
    return draft;
}

void pointGoogleCalendars(AccountRuntime *rt, const GoogleCalendarFakeServer &gcal)
{
    for (const CalendarBinding &b : rt->calendars()) {
        if (b.service == QLatin1String("gcal") && b.provider != nullptr) {
            b.provider->setProperty("baseUrl", gcal.baseUrl());
            b.provider->setProperty("allowInsecureAuth", true);
        }
    }
}

void configureTokenEndpoint(MailTest::Env &env, AccountRuntime *rt, const QString &accountId, TokenServer &tokens)
{
    QVERIFY(rt != nullptr && rt->oauth() != nullptr);
    rt->oauth()->setEndpoints(QUrl(tokens.http.origin() + q("/authorize")), QUrl(tokens.http.origin() + q("/token")));
    env.secrets->write(accountId + q("/oauth-refresh-google"), q("RT-google-synthetic"), [](const auto &) {});
}

} // namespace

class TestQindaMailGoogle : public QObject {
    Q_OBJECT

private slots:
    void gmailImapSmtpAndGoogleCalendarEndToEnd()
    {
        MailTest::Env env;
        MailService *service = env.service.get();

        // First token is stale ("stale-tok"), forcing refresh + single retry to "fresh-tok".
        TokenServer tokens({q("stale-tok"), q("fresh-tok")}, kFullScopes);

        MailTest::FakeImapServer imap("unused-password");
        imap.xoauth2Token = "fresh-tok";
        imap.inbox.append({101,
                           "From: Grace <grace@example.com>\r\nTo: Ada <ada@gmail.com>\r\n"
                           "Subject: Welcome to Gmail\r\nDate: Fri, 20 Nov 2026 10:00:00 +0000\r\n\r\nHello Gmail!\r\n",
                           false, false});
        // Localized Gmail archive (\All) + Sent Mail + Trash.
        imap.folders.insert(q("[Google Mail]/Alle Nachrichten"), {});
        imap.folderFlags.insert(q("[Google Mail]/Alle Nachrichten"), "\\All");
        imap.folders.insert(q("[Google Mail]/Gesendet"), {});
        imap.folderFlags.insert(q("[Google Mail]/Gesendet"), "\\Sent");
        imap.folders.insert(q("[Google Mail]/Papierkorb"), {});
        imap.folderFlags.insert(q("[Google Mail]/Papierkorb"), "\\Trash");

        MailTest::FakeMailServer smtp(MailTest::FakeMailServer::Kind::Smtp, "unused-password");
        smtp.xoauth2Token = "fresh-tok";

        GoogleCalendarFakeServer gcal;
        gcal.requiredBearer = q("fresh-tok");
        const QString tomorrow = QDate::currentDate().addDays(1).toString(Qt::ISODate);
        GoogleCalendarFakeServer::Event remoteEv;
        remoteEv.id = q("g-evt-1");
        remoteEv.summary = q("Google Team Meeting");
        remoteEv.start = {{q("dateTime"), tomorrow + q("T10:00:00-07:00")}, {q("timeZone"), q("America/Denver")}};
        remoteEv.end = {{q("dateTime"), tomorrow + q("T11:00:00-07:00")}, {q("timeZone"), q("America/Denver")}};
        gcal.addEvent(q("primary"), remoteEv);

        GoogleCalendarFakeServer::Calendar work;
        work.id = q("work@group.calendar.google.com");
        work.summary = q("Work");
        work.backgroundColor = q("#0b8043");
        work.accessRole = q("writer");
        work.selected = true;
        GoogleCalendarFakeServer::Event workEv;
        workEv.id = q("g-work-1");
        workEv.summary = q("Sprint Planning");
        workEv.start = {{q("dateTime"), tomorrow + q("T13:00:00-07:00")}, {q("timeZone"), q("America/Denver")}};
        workEv.end = {{q("dateTime"), tomorrow + q("T14:00:00-07:00")}, {q("timeZone"), q("America/Denver")}};
        work.events.append(workEv);
        gcal.calendars.append(work);

        GoogleCalendarFakeServer::Calendar holidays;
        holidays.id = q("en.usa#holiday@group.v.calendar.google.com");
        holidays.summary = q("US Holidays");
        holidays.backgroundColor = q("#d50000");
        holidays.accessRole = q("reader");
        holidays.selected = true;
        gcal.calendars.append(holidays);

        const QVariantMap added = service->addAccount(gmailAccount(service, imap.port(), smtp.port()));
        QVERIFY2(added.value(q("ok")).toBool(), qPrintable(added.value(q("error")).toString()));
        const QString id = added.value(q("id")).toString();

        AccountRuntime *rt = service->runtime(id);
        configureTokenEndpoint(env, rt, id, tokens);
        pointGoogleCalendars(rt, gcal);

        // 1. Sync Gmail + primary Google Calendar (stale token triggers refresh & retry).
        QSignalSpy opSpy(service, &MailService::operationFinished);
        const auto [state, err] = MailTest::waitState(opSpy, service->syncAccount(id));
        QVERIFY2(state == QLatin1String("accepted"), qPrintable(state + q(": ") + err));
        QCOMPARE(service->accountById(id).value(q("status")).toString(), q("idle"));
        QCOMPARE(service->store()->messages().size(), 1);
        QCOMPARE(service->store()->events().size(), 1);
        QCOMPARE(service->store()->events().first().toMap().value(q("title")).toString(), q("Google Team Meeting"));

        // Localized Gmail archive resolves to \All mailbox, not hardcoded English fallback.
        QCOMPARE(rt->specialMailbox(q("archive")), q("[Google Mail]/Alle Nachrichten"));
        QCOMPARE(rt->specialMailbox(q("sent")), q("[Google Mail]/Gesendet"));
        QCOMPARE(rt->specialMailbox(q("trash")), q("[Google Mail]/Papierkorb"));

        // Archive message -> moves to localized \All mailbox.
        const QString msgId = service->store()->messages().first().toMap().value(q("id")).toString();
        QCOMPARE(MailTest::waitState(opSpy, service->archive({msgId})).first, q("accepted"));
        QCOMPARE(imap.folders.value(q("[Google Mail]/Alle Nachrichten")).size(), 1);

        // 2. Send mail over SMTP XOAUTH2 (Gmail files Sent Mail server-side).
        const QVariantMap draftPayload{
            {q("accountId"), id},
            {q("to"), QStringList{q("grace@example.com")}},
            {q("subject"), q("Hi from QindaMail")},
            {q("body"), q("Sent via Gmail XOAUTH2")},
        };
        const QVariantMap draft = service->saveDraft(draftPayload);
        QVERIFY(draft.value(q("ok")).toBool());
        QVariantMap toSend = draftPayload;
        toSend.insert(q("id"), draft.value(q("id")));
        QSignalSpy sendSpy(service, &MailService::sendFinished);
        const QString sendRid = service->send(toSend);
        QTRY_VERIFY(!sendSpy.isEmpty());
        QVariantMap sent;
        for (const auto &args : sendSpy) {
            if (args.at(0).toString() == sendRid) sent = args.at(1).toMap();
        }
        QVERIFY2(sent.value(q("ok")).toBool(), qPrintable(sent.value(q("error")).toString()));
        QCOMPARE(sent.value(q("sentCopy")).toString(), q("server"));
        QCOMPARE(smtp.delivered.size(), 1);

        // 3. Discover all Google calendars (primary + Work + read-only US Holidays).
        QObject::connect(service, &MailService::accountsChanged, service, [&] {
            if (AccountRuntime *rebuilt = service->runtime(id)) {
                rebuilt->oauth()->setEndpoints(QUrl(tokens.http.origin() + q("/authorize")),
                                               QUrl(tokens.http.origin() + q("/token")));
                pointGoogleCalendars(rebuilt, gcal);
            }
        });
        const auto [refState, refErr] = MailTest::waitState(opSpy, service->refreshCalendars(id));
        QVERIFY2(refState == QLatin1String("accepted"), qPrintable(refState + q(": ") + refErr));

        // All 3 Google calendars are now registered.
        AccountRuntime *rebuilt = service->runtime(id);
        QVERIFY(rebuilt != nullptr);
        QCOMPARE(rebuilt->calendars().size(), 3);
        QCOMPARE(rebuilt->calendars().at(0).id, id + q(":primary"));
        QCOMPARE(rebuilt->calendars().at(1).id, id + q(":work@group.calendar.google.com"));
        QCOMPARE(rebuilt->calendars().at(1).color, q("#0b8043"));
        QCOMPARE(rebuilt->calendars().at(2).readOnly, true);

        // Syncing now pulls events from BOTH primary and Work calendars.
        QTRY_COMPARE(service->store()->events().size(), 2);

        // 4. Create an event on the secondary Work calendar -> writes through to Google Calendar v3!
        QSignalSpy eventSpy(service, &MailService::eventChangeFinished);
        const QString createRid = service->createEvent({
            {q("calendarId"), id + q(":work@group.calendar.google.com")},
            {q("title"), q("Release Review")},
            {q("startLocal"), tomorrow + q("T15:00:00")},
            {q("endLocal"), tomorrow + q("T16:00:00")},
            {q("zone"), q("America/Denver")},
        });
        QTRY_VERIFY(std::any_of(eventSpy.begin(), eventSpy.end(), [&](const QList<QVariant> &a) {
            return a.at(0).toString() == createRid;
        }));
        QCOMPARE(gcal.calendar(q("work@group.calendar.google.com")).events.size(), 2);

        // Read-only US Holidays calendar refuses local event creation.
        const QString roRid = service->createEvent({
            {q("calendarId"), id + q(":en.usa#holiday@group.v.calendar.google.com")},
            {q("title"), q("Should Fail")},
            {q("startLocal"), tomorrow + q("T12:00:00")},
            {q("endLocal"), tomorrow + q("T13:00:00")},
            {q("zone"), q("America/Denver")},
        });
        QTRY_VERIFY(std::any_of(eventSpy.begin(), eventSpy.end(), [&](const QList<QVariant> &a) {
            return a.at(0).toString() == roRid && a.at(1).toString() == QLatin1String("rejected");
        }));
    }

    void untickedCalendarScopeNotifiesWithoutBreakingGmail()
    {
        MailTest::Env env;
        MailService *service = env.service.get();

        TokenServer tokens({q("mail-only-tok")}, kMailOnlyScopes);
        MailTest::FakeImapServer imap("unused");
        imap.xoauth2Token = "mail-only-tok";
        MailTest::FakeMailServer smtp(MailTest::FakeMailServer::Kind::Smtp, "unused");
        smtp.xoauth2Token = "mail-only-tok";
        GoogleCalendarFakeServer gcal;
        gcal.requiredBearer = q("mail-only-tok");

        const QVariantMap added = service->addAccount(gmailAccount(service, imap.port(), smtp.port()));
        const QString id = added.value(q("id")).toString();
        AccountRuntime *rt = service->runtime(id);
        configureTokenEndpoint(env, rt, id, tokens);
        pointGoogleCalendars(rt, gcal);

        QSignalSpy notifySpy(service, &MailService::notify);
        QSignalSpy opSpy(service, &MailService::operationFinished);
        const auto [state, err] = MailTest::waitState(opSpy, service->syncAccount(id));
        QVERIFY2(state == QLatin1String("accepted"), qPrintable(state + q(": ") + err));
        QCOMPARE(service->accountById(id).value(q("status")).toString(), q("idle"));
        QCOMPARE(notifySpy.size(), 1);
        QVERIFY(notifySpy.first().at(0).toString().contains(q("Google Calendar")));
    }

    void accountDialogWorkspaceLegacyCalDavUpgradeAndCancelSignIn()
    {
        MailTest::Env env;
        MailService *service = env.service.get();
        MailHost host(service);
        QQmlApplicationEngine engine;
        engine.addImportPath(QStringLiteral(QQO_QINDATK_QML_ROOT));
        QQmlComponent component(&engine, QUrl(q("qrc:/qt/qml/QindaOffice/Mail/App/MailWindow.qml")));
        std::unique_ptr<QObject> root(component.createWithInitialProperties({{q("host"), QVariant::fromValue(&host)}}));
        QVERIFY2(root != nullptr, qPrintable(component.errorString()));
        auto *window = qobject_cast<QQuickWindow *>(root.get());
        host.attachWindow(window);
        window->resize(1280, 800);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        QObject *dialog = root->findChild<QObject *>(q("accountDialog"));
        QVERIFY(dialog != nullptr);

        // 1. Choosing Google with a Workspace custom domain keeps Google preset and gcal protocol.
        QMetaObject::invokeMethod(dialog, "openFor", Q_ARG(QVariant, QString()));
        QMetaObject::invokeMethod(dialog, "choose", Q_ARG(QVariant, q("gmail")));
        auto *body = dialog->property("contentItem").value<QQuickItem *>();
        QVERIFY(body != nullptr);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QQuickItem *emailField = findNamed(body, q("accountEmail"));
        QQuickItem *gcalSwitch = findNamed(body, q("accountGoogleCalendar"));
        QVERIFY(emailField != nullptr && gcalSwitch != nullptr);
        QVERIFY(gcalSwitch->isVisible());
        QVERIFY(gcalSwitch->property("checked").toBool());
        emailField->setProperty("text", q("ada@workspace.example"));
        QMetaObject::invokeMethod(dialog, "lookup");
        QTest::qWait(50);
        QindaOffice::Test::saveGrab(window, q("qindamail_google_account_dialog_1280"));
        QVariant collectedVar;
        QMetaObject::invokeMethod(dialog, "collect", Q_RETURN_ARG(QVariant, collectedVar));
        const QVariantMap ws = collectedVar.toMap();
        QCOMPARE(ws.value(q("kind")).toString(), q("gmail"));
        QCOMPARE(ws.value(q("incoming")).toMap().value(q("host")).toString(), q("imap.gmail.com"));
        QCOMPARE(ws.value(q("calendar")).toMap().value(q("protocol")).toString(), q("gcal"));
        QCOMPARE(ws.value(q("oauth")).toMap().value(q("provider")).toString(), q("google"));

        // 1b. Choosing IMAP and typing a @gmail.com address auto-switches to Google sign-in.
        QMetaObject::invokeMethod(dialog, "choose", Q_ARG(QVariant, q("imap")));
        emailField->setProperty("text", q("someone@gmail.com"));
        QMetaObject::invokeMethod(dialog, "lookup");
        QTRY_COMPARE(dialog->property("kind").toString(), q("gmail"));
        QVERIFY(gcalSwitch->isVisible());

        // 2. Legacy Gmail account with apidata CalDAV URL upgrades to gcal on collect().
        QVariantMap legacy = service->accountStore()->draftFor(q("gmail"), q("legacy@gmail.com"));
        legacy.insert(q("calendar"), QVariantMap{
            {q("protocol"), q("caldav")},
            {q("authMechanism"), q("bearer")},
            {q("url"), q("https://apidata.googleusercontent.com/caldav/v2//events/")},
        });
        const QVariantMap legacyAdded = service->addAccount(legacy);
        QVERIFY2(legacyAdded.value(q("ok")).toBool(), qPrintable(legacyAdded.value(q("error")).toString()));
        const QString legacyId = legacyAdded.value(q("id")).toString();
        // Normalized repaired the broken //events/ URL even before opening the dialog!
        QCOMPARE(service->accountStore()->accountById(legacyId).value(q("calendar")).toMap().value(q("url")).toString(),
                 q("https://apidata.googleusercontent.com/caldav/v2/legacy@gmail.com/events/"));

        QMetaObject::invokeMethod(dialog, "openFor", Q_ARG(QVariant, legacyId));
        QMetaObject::invokeMethod(dialog, "collect", Q_RETURN_ARG(QVariant, collectedVar));
        QCOMPARE(collectedVar.toMap().value(q("calendar")).toMap().value(q("protocol")).toString(), q("gcal"));

        // 3. Starting browser sign-in and calling cancelSignIn cleanly stops authorization.
        QVariantMap oauthDraft = service->accountStore()->draftFor(q("gmail"), q("cancel@gmail.com"));
        QVariantMap oauth = oauthDraft.value(q("oauth")).toMap();
        oauth.insert(q("clientId"), q("synthetic-client.apps.googleusercontent.com"));
        oauthDraft.insert(q("oauth"), oauth);
        const QString cancelId = service->addAccount(oauthDraft).value(q("id")).toString();
        AccountRuntime *cancelRt = service->runtime(cancelId);
        QVERIFY(cancelRt != nullptr && cancelRt->oauth() != nullptr);
        cancelRt->oauth()->setBrowserOpener([](const QUrl &) { return true; });
        QSignalSpy opSpy(service, &MailService::operationFinished);
        const QString signInBatch = service->signIn(cancelId);
        QVERIFY(cancelRt->oauth()->authorizing());
        service->cancelSignIn(cancelId);
        QCOMPARE(MailTest::waitState(opSpy, signInBatch).first, q("rejected"));
        QVERIFY(!cancelRt->oauth()->authorizing());
    }
};

MAIL_TEST_MAIN(TestQindaMailGoogle)

#include "tst_qindamail_google.moc"
