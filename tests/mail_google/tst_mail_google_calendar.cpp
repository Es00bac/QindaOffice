// SPDX-License-Identifier: GPL-3.0-or-later
// Google Calendar REST v3 adapter tests (mail_google): listCalendars,
// two-way sync of timed/all-day/recurring events + overrides/exceptions,
// selective PATCH preserving server-only fields, If-Match conflicts and
// resolution, 401/403-scope/403-disabled/429 error classification, and
// bearer-token redaction across results, transcripts and store files.

#include "google_calendar_fake_server.h"
#include "google_calendar_provider.h"

#include <qindatk/local_productivity_store.h>

#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace QindaOffice::Mail;

namespace {

QString q(const char *s) { return QString::fromLatin1(s); }

QVariantMap waitFor(QSignalSpy &spy, const QString &requestId)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 5000) {
        for (const QList<QVariant> &args : std::as_const(spy)) {
            if (args.size() >= 2 && args.at(0).toString() == requestId) return args.at(1).toMap();
        }
        QTest::qWait(10);
    }
    return {};
}

QVariantMap findEventByTitle(const QindaTK::LocalProductivityStore &store, const QString &title)
{
    for (const QVariant &v : store.events()) {
        const QVariantMap row = v.toMap();
        if (row.value(q("title")).toString() == title) return row;
    }
    return {};
}

} // namespace

class TestGoogleCalendar : public QObject {
    Q_OBJECT

    static void setupProvider(GoogleCalendarProvider &provider, QindaTK::LocalProductivityStore &store,
                              const GoogleCalendarFakeServer &server, const QString &token = q("gcal-secret-token-xyz"),
                              const QString &calendarId = q("primary"))
    {
        provider.setStore(&store);
        provider.setProperty("accountId", q("acct-g"));
        provider.setProperty("calendarId", q("acct-g:") + calendarId);
        provider.setProperty("googleCalendarId", calendarId);
        provider.setProperty("baseUrl", server.baseUrl());
        provider.setProperty("defaultZone", q("America/Denver"));
        provider.setProperty("allowInsecureAuth", true);
        provider.setProperty("autoSave", !store.filePath().isEmpty());
        provider.setSecret(token, q("bearer"));
    }

private slots:
    void listCalendarsHandlesPaginationAndRoles()
    {
        GoogleCalendarFakeServer server;
        server.requiredBearer = q("tok-list");
        server.pageSize = 2;

        GoogleCalendarFakeServer::Calendar work;
        work.id = q("work@group.calendar.google.com");
        work.summary = q("Work");
        work.summaryOverride = q("Work Team");
        work.backgroundColor = q("#0B8043");
        work.accessRole = q("writer");
        work.selected = true;
        server.calendars.append(work);

        GoogleCalendarFakeServer::Calendar holidays;
        holidays.id = q("en.usa#holiday@group.v.calendar.google.com");
        holidays.summary = q("Holidays in United States");
        holidays.backgroundColor = q("#d50000");
        holidays.accessRole = q("reader");
        holidays.selected = false;
        server.calendars.append(holidays);

        QindaTK::LocalProductivityStore store;
        GoogleCalendarProvider provider;
        setupProvider(provider, store, server, q("tok-list"));

        QSignalSpy spy(&provider, &HostedCalendarProvider::calendarsFinished);
        QVERIFY(provider.listCalendars(q("c-1")));
        const QVariantMap res = waitFor(spy, q("c-1"));
        QVERIFY2(res.value(q("ok")).toBool(), qPrintable(res.value(q("error")).toString()));
        const QVariantList list = res.value(q("calendars")).toList();
        QCOMPARE(list.size(), 3);
        QCOMPARE(server.countOf("GET", q("/users/me/calendarList")), 2);

        QCOMPARE(list.at(0).toMap().value(q("id")).toString(), q("primary"));
        QCOMPARE(list.at(0).toMap().value(q("isDefault")).toBool(), true);
        QCOMPARE(list.at(0).toMap().value(q("color")).toString(), q("#4285f4"));
        QCOMPARE(list.at(0).toMap().value(q("readOnly")).toBool(), false);

        QCOMPARE(list.at(1).toMap().value(q("id")).toString(), work.id);
        QCOMPARE(list.at(1).toMap().value(q("name")).toString(), q("Work Team"));
        QCOMPARE(list.at(1).toMap().value(q("color")).toString(), q("#0b8043"));
        QCOMPARE(list.at(1).toMap().value(q("readOnly")).toBool(), false);

        QCOMPARE(list.at(2).toMap().value(q("id")).toString(), holidays.id);
        QCOMPARE(list.at(2).toMap().value(q("readOnly")).toBool(), true);
        QCOMPARE(list.at(2).toMap().value(q("selected")).toBool(), false);
    }

    void pullMapsTimedAllDayRecurringOverridesAndMeetings()
    {
        GoogleCalendarFakeServer server;
        server.pageSize = 2;

        const QDate today = QDate::currentDate();
        const QString d1 = today.addDays(1).toString(Qt::ISODate);
        const QString d2 = today.addDays(2).toString(Qt::ISODate);
        const QString d3 = today.addDays(3).toString(Qt::ISODate);
        const QString d8 = today.addDays(8).toString(Qt::ISODate);
        const QString d15 = today.addDays(15).toString(Qt::ISODate);

        GoogleCalendarFakeServer::Event timed;
        timed.id = q("e-timed");
        timed.summary = q("Design Sync");
        timed.description = q("Review mockups\r\n");
        timed.location = q("Room B");
        timed.start = {{q("dateTime"), d1 + q("T10:00:00-07:00")}, {q("timeZone"), q("America/Denver")}};
        timed.end = {{q("dateTime"), d1 + q("T11:00:00-07:00")}, {q("timeZone"), q("America/Denver")}};
        timed.organizer = {{q("displayName"), q("Ada")}, {q("email"), q("ada@gmail.com")}};
        timed.attendees = QJsonArray{QJsonObject{{q("displayName"), q("Grace")}, {q("email"), q("grace@example.com")},
                                                 {q("responseStatus"), q("accepted")}}};
        timed.hangoutLink = q("https://meet.google.com/abc-defg-hij");
        server.addEvent(q("primary"), timed);

        GoogleCalendarFakeServer::Event allDay;
        allDay.id = q("e-allday");
        allDay.summary = q("Offsite");
        allDay.start = {{q("date"), d2}};
        allDay.end = {{q("date"), d3}};
        server.addEvent(q("primary"), allDay);

        GoogleCalendarFakeServer::Event series;
        series.id = q("e-series");
        series.summary = q("Weekly Standup");
        series.start = {{q("dateTime"), d1 + q("T09:00:00-07:00")}, {q("timeZone"), q("America/Denver")}};
        series.end = {{q("dateTime"), d1 + q("T09:30:00-07:00")}, {q("timeZone"), q("America/Denver")}};
        series.recurrence = {q("RRULE:FREQ=WEEKLY;COUNT=5")};
        server.addEvent(q("primary"), series);

        GoogleCalendarFakeServer::Event cancelled;
        cancelled.id = q("e-series_") + d8;
        cancelled.recurringEventId = q("e-series");
        cancelled.status = q("cancelled");
        cancelled.originalStartTime = {{q("dateTime"), d8 + q("T09:00:00-07:00")}, {q("timeZone"), q("America/Denver")}};
        server.addEvent(q("primary"), cancelled);

        GoogleCalendarFakeServer::Event moved;
        moved.id = q("e-series_") + d15;
        moved.recurringEventId = q("e-series");
        moved.summary = q("Weekly Standup (Late)");
        moved.originalStartTime = {{q("dateTime"), d15 + q("T09:00:00-07:00")}, {q("timeZone"), q("America/Denver")}};
        moved.start = {{q("dateTime"), d15 + q("T10:30:00-07:00")}, {q("timeZone"), q("America/Denver")}};
        moved.end = {{q("dateTime"), d15 + q("T11:00:00-07:00")}, {q("timeZone"), q("America/Denver")}};
        server.addEvent(q("primary"), moved);

        QindaTK::LocalProductivityStore store;
        GoogleCalendarProvider provider;
        setupProvider(provider, store, server);

        QSignalSpy spy(&provider, &HostedCalendarProvider::syncFinished);
        QVERIFY(provider.sync(q("s-1")));
        const QVariantMap res = waitFor(spy, q("s-1"));
        QVERIFY2(res.value(q("ok")).toBool(), qPrintable(res.value(q("error")).toString()));
        QCOMPARE(store.events().size(), 3);

        const QVariantMap tRow = findEventByTitle(store, q("Design Sync"));
        QVERIFY(!tRow.isEmpty());
        QCOMPARE(tRow.value(q("allDay")).toBool(), false);
        QCOMPARE(tRow.value(q("zone")).toString(), q("America/Denver"));
        QCOMPARE(tRow.value(q("location")).toString(), q("Room B"));
        QCOMPARE(tRow.value(q("description")).toString(), q("Review mockups"));
        QCOMPARE(tRow.value(q("isOnlineMeeting")).toBool(), true);
        QCOMPARE(tRow.value(q("onlineMeetingUrl")).toString(), q("https://meet.google.com/abc-defg-hij"));
        QCOMPARE(tRow.value(q("attendees")).toList().size(), 1);
        QCOMPARE(tRow.value(q("attendees")).toList().first().toMap().value(q("address")).toString(),
                 q("grace@example.com"));

        const QVariantMap aRow = findEventByTitle(store, q("Offsite"));
        QCOMPARE(aRow.value(q("allDay")).toBool(), true);
        QCOMPARE(aRow.value(q("startLocal")).toString(), d2);
        QCOMPARE(aRow.value(q("endLocal")).toString(), d3);

        const QVariantMap sRow = findEventByTitle(store, q("Weekly Standup"));
        QCOMPARE(sRow.value(q("recurrenceRule")).toMap().value(q("frequency")).toString(), q("weekly"));
        QCOMPARE(sRow.value(q("recurrenceRule")).toMap().value(q("count")).toInt(), 5);
        QCOMPARE(sRow.value(q("exceptions")).toStringList(), QStringList{d8 + q("T09:00:00")});
        QCOMPARE(sRow.value(q("overrides")).toList().size(), 1);
        QCOMPARE(sRow.value(q("overrides")).toList().first().toMap().value(q("title")).toString(),
                 q("Weekly Standup (Late)"));
    }

    void createPatchPreservesServerFieldsAndDelete()
    {
        GoogleCalendarFakeServer server;
        QindaTK::LocalProductivityStore store;
        GoogleCalendarProvider provider;
        setupProvider(provider, store, server);

        const QString day = QDate::currentDate().addDays(2).toString(Qt::ISODate);
        QVariantMap local{
            {q("id"), q("event:local-1")}, {q("title"), q("Coffee Chat")},
            {q("startLocal"), day + q("T14:00:00")}, {q("endLocal"), day + q("T14:30:00")},
            {q("zone"), q("America/Denver")}, {q("allDay"), false},
            {q("calendarId"), q("acct-g:primary")}, {q("remoteAccount"), q("acct-g")},
        };
        QVERIFY(store.upsert(q("events"), local).value(q("ok")).toBool());

        QSignalSpy syncSpy(&provider, &HostedCalendarProvider::syncFinished);
        QVERIFY(provider.sync(q("s-create")));
        const QVariantMap created = waitFor(syncSpy, q("s-create"));
        QVERIFY2(created.value(q("ok")).toBool(), qPrintable(created.value(q("error")).toString()));
        QCOMPARE(created.value(q("created")).toInt(), 1);
        QCOMPARE(server.calendar(q("primary")).events.size(), 1);

        const QString remoteId = server.calendar(q("primary")).events.first().id;
        // Attach a server-only Meet link to confirm selective PATCH preserves it.
        server.calendar(q("primary")).events.first().hangoutLink = q("https://meet.google.com/keep-me");

        QVariantMap edited = findEventByTitle(store, q("Coffee Chat"));
        edited.insert(q("title"), q("Coffee Chat (Updated)"));
        QVERIFY(store.upsert(q("events"), edited).value(q("ok")).toBool());

        QVERIFY(provider.sync(q("s-patch")));
        const QVariantMap patched = waitFor(syncSpy, q("s-patch"));
        QVERIFY2(patched.value(q("ok")).toBool(), qPrintable(patched.value(q("error")).toString()));
        QCOMPARE(patched.value(q("updated")).toInt(), 1);
        QCOMPARE(server.findEvent(q("primary"), remoteId)->summary, q("Coffee Chat (Updated)"));
        QCOMPARE(server.findEvent(q("primary"), remoteId)->hangoutLink, q("https://meet.google.com/keep-me"));

        QSignalSpy changeSpy(&provider, &HostedCalendarProvider::changeFinished);
        const QString id = findEventByTitle(store, q("Coffee Chat (Updated)")).value(q("id")).toString();
        QVERIFY(provider.removeRemote(q("d-1"), q("events"), id));
        const QVariantMap removed = waitFor(changeSpy, q("d-1"));
        QVERIFY2(removed.value(q("ok")).toBool(), qPrintable(removed.value(q("error")).toString()));
        QVERIFY(server.calendar(q("primary")).events.isEmpty());
        QVERIFY(store.events().isEmpty());
    }

    void conflictAndResolveBothDirections()
    {
        GoogleCalendarFakeServer server;
        const QString day = QDate::currentDate().addDays(3).toString(Qt::ISODate);
        GoogleCalendarFakeServer::Event e;
        e.id = q("e-conf");
        e.summary = q("Original");
        e.start = {{q("dateTime"), day + q("T11:00:00-07:00")}, {q("timeZone"), q("America/Denver")}};
        e.end = {{q("dateTime"), day + q("T12:00:00-07:00")}, {q("timeZone"), q("America/Denver")}};
        server.addEvent(q("primary"), e);

        QindaTK::LocalProductivityStore store;
        GoogleCalendarProvider provider;
        setupProvider(provider, store, server);

        QSignalSpy syncSpy(&provider, &HostedCalendarProvider::syncFinished);
        QVERIFY(provider.sync(q("s-1")));
        QVERIFY(waitFor(syncSpy, q("s-1")).value(q("ok")).toBool());

        // Edit locally and trigger a concurrent server edit right before PATCH -> HTTP 412 conflict.
        QVariantMap row = findEventByTitle(store, q("Original"));
        row.insert(q("title"), q("Local Edit"));
        QVERIFY(store.upsert(q("events"), row).value(q("ok")).toBool());
        server.beforePatch = [&server] {
            server.editEvent(q("primary"), q("e-conf"), [](GoogleCalendarFakeServer::Event &ev) {
                ev.summary = q("Remote Edit");
            });
        };

        QVERIFY(provider.sync(q("s-2")));
        const QVariantMap conf = waitFor(syncSpy, q("s-2"));
        QCOMPARE(conf.value(q("state")).toString(), q("conflict"));
        QCOMPARE(provider.conflicts().size(), 1);

        // Resolve choosing local -> overwrites server with new If-Match.
        QSignalSpy changeSpy(&provider, &HostedCalendarProvider::changeFinished);
        QVERIFY(provider.resolveConflict(q("r-1"), q("events"), row.value(q("id")).toString(), q("local")));
        const QVariantMap resolved = waitFor(changeSpy, q("r-1"));
        QVERIFY2(resolved.value(q("ok")).toBool(), qPrintable(resolved.value(q("error")).toString()));
        QCOMPARE(server.findEvent(q("primary"), q("e-conf"))->summary, q("Local Edit"));
        QCOMPARE(provider.conflicts().size(), 0);
    }

    void errorsClassifiedAndSecretsRedacted()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString token = q("ya29.super-secret-google-calendar-token");
        GoogleCalendarFakeServer server;
        server.requiredBearer = token;

        QindaTK::LocalProductivityStore store;
        store.setFilePath(dir.filePath(q("store.json")));
        GoogleCalendarProvider provider;
        setupProvider(provider, store, server, token);

        QSignalSpy spy(&provider, &HostedCalendarProvider::syncFinished);

        // 1. 401 -> authRejected
        provider.setSecret(q("wrong-token"), q("bearer"));
        QVERIFY(provider.sync(q("e-401")));
        const QVariantMap r401 = waitFor(spy, q("e-401"));
        QCOMPARE(r401.value(q("state")).toString(), q("rejected"));
        QCOMPARE(r401.value(q("authRejected")).toBool(), true);
        QCOMPARE(r401.value(q("consentRequired")).toBool(), false);

        // 2. 403 insufficient scope -> consentRequired (NOT authRejected)
        provider.setSecret(token, q("bearer"));
        server.scopeMissing = true;
        QVERIFY(provider.sync(q("e-scope")));
        const QVariantMap rScope = waitFor(spy, q("e-scope"));
        QCOMPARE(rScope.value(q("state")).toString(), q("rejected"));
        QCOMPARE(rScope.value(q("consentRequired")).toBool(), true);
        QCOMPARE(rScope.value(q("authRejected")).toBool(), false);
        server.scopeMissing = false;

        // 3. 403 API disabled -> actionable message mentioning Google Calendar API
        server.apiDisabled = true;
        QVERIFY(provider.sync(q("e-api")));
        const QVariantMap rApi = waitFor(spy, q("e-api"));
        QCOMPARE(rApi.value(q("state")).toString(), q("rejected"));
        QCOMPARE(rApi.value(q("authRejected")).toBool(), false);
        QVERIFY(rApi.value(q("error")).toString().contains(q("Google Calendar API")));
        server.apiDisabled = false;

        // 4. 429 throttled -> offline + retryAfterSeconds
        server.throttled = true;
        QVERIFY(provider.sync(q("e-429")));
        const QVariantMap r429 = waitFor(spy, q("e-429"));
        QCOMPARE(r429.value(q("state")).toString(), q("offline"));
        QCOMPARE(r429.value(q("retryable")).toBool(), true);
        QCOMPARE(r429.value(q("retryAfterSeconds")).toInt(), 45);
        server.throttled = false;

        // 5. Successful sync + secret redaction check across result, transcript, and store file.
        QVERIFY(provider.sync(q("e-ok")));
        const QVariantMap rOk = waitFor(spy, q("e-ok"));
        QVERIFY(rOk.value(q("ok")).toBool());
        QVERIFY(!rOk.value(q("transcript")).toStringList().join(QLatin1Char('\n')).contains(token));
        QFile saved(store.filePath());
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QVERIFY(!saved.readAll().contains(token.toUtf8()));
    }
};

QTEST_MAIN(TestGoogleCalendar)

#include "tst_mail_google_calendar.moc"
