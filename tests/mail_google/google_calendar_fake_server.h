// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// An in-process Google Calendar REST v3 service on 127.0.0.1 (over
// FakeHttpServer): calendarList and per-calendar events with etags,
// pageToken paging, recurring events + instances, If-Match on PATCH/DELETE,
// and fault injection (401, 403 insufficient scope, 403 disabled API, 429).
// No real network is ever used.

#include "fake_http_server.h"

#include <QJsonArray>
#include <QJsonObject>
#include <functional>

class GoogleCalendarFakeServer {
public:
    struct Event {
        QString id, summary, description, location;
        QJsonObject start, end;
        QStringList recurrence;
        QString recurringEventId;
        QJsonObject originalStartTime;
        QString status = QStringLiteral("confirmed");
        QString iCalUID, hangoutLink;
        QJsonObject organizer, conferenceData;
        QJsonArray attendees;
        bool locked = false;
        int version = 1;
    };

    struct Calendar {
        QString id, summary, summaryOverride, backgroundColor;
        QString timeZone = QStringLiteral("America/Denver");
        QString accessRole = QStringLiteral("owner");
        bool primary = false;
        bool selected = true;
        QList<Event> events;
    };

    GoogleCalendarFakeServer();
    QString baseUrl() const { return http.origin() + QStringLiteral("/calendar/v3"); }

    Calendar &calendar(const QString &id);
    Event &addEvent(const QString &calendarId, const Event &event);
    Event *findEvent(const QString &calendarId, const QString &eventId);
    void editEvent(const QString &calendarId, const QString &eventId, const std::function<void(Event &)> &change);
    int countOf(const QByteArray &method, const QString &needle = {}) const;

    FakeHttpServer http;
    QList<Calendar> calendars;       // the first one is primary ("ada@gmail.com")
    int pageSize = 2;
    QString requiredBearer;          // non-empty: enforce Authorization: Bearer <token>
    bool scopeMissing = false;       // 403 ACCESS_TOKEN_SCOPE_INSUFFICIENT
    bool apiDisabled = false;        // 403 accessNotConfigured
    bool throttled = false;          // 429 Retry-After: 45
    std::function<void()> beforePatch;

private:
    Calendar *findCalendar(const QString &id);
    FakeHttpServer::Reply handle(const FakeHttpServer::Request &request);
    QJsonObject eventJson(const Event &e) const;
    QJsonObject calendarJson(const Calendar &c) const;
    static FakeHttpServer::Reply reply(int status, const QJsonObject &body);
    int m_nextId = 1;
};
