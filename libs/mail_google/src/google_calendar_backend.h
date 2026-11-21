// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Google Calendar REST v3 backend for CalendarSync / HostedCalendarProvider:
//   list:      GET /calendars/{id}/events?singleEvents=false&timeMin=…&timeMax=…
//   fetch:     GET /calendars/{id}/events/{eventId} (+ /instances for masters)
//   write:     POST /calendars/{id}/events, PATCH/DELETE with If-Match (412 -> conflict)
//   calendars: GET /users/me/calendarList
//
// AGENT-GUARD:
// - HttpTransport::setForbiddenPassThrough(true) lets this backend distinguish
//   a Google Calendar consent gap (insufficientPermissions -> consentRequired)
//   and a disabled API (accessNotConfigured) from a dead token (HTTP 401 ->
//   authRejected).
// - Pagination is bounded (`maxPages`): a truncated list fails instead of
//   treating unreached events as deleted.

#include "calendar_sync.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QUrl>
#include <QUrlQuery>

namespace QindaOffice::Mail {

struct GoogleCalendarConfig {
    QUrl baseUrl;                   // https://www.googleapis.com/calendar/v3
    QString calendarId;             // empty = "primary"
    QString defaultZone, secret;
    int timeoutMs = 15000;
    bool allowInsecureAuth = false;
    SyncWindow window;
    int pageSize = 250, maxPages = 50;
};

class GoogleCalendarBackend : public CalendarSync::Backend {
public:
    explicit GoogleCalendarBackend(const GoogleCalendarConfig &config);

    bool consentRequired() const override { return m_consent; }

    bool list(QMap<QString, CalendarSync::RemoteEvent> *out) override;
    bool fetch(const QStringList &ids, QMap<QString, CalendarSync::RemoteEvent> *out) override;
    CalendarSync::WriteOutcome create(const CalendarSync::LocalItem &item) override;
    CalendarSync::WriteOutcome update(const CalendarSync::LocalItem &item, const QString &version) override;
    CalendarSync::WriteOutcome remove(const CalendarSync::LocalItem &item, const QString &version) override;
    bool listCalendars(QVariantList *out) override;

private:
    QString encodedCalendarId() const;
    QString eventPath(const QString &eventId) const;
    QUrl url(const QString &path, const QUrlQuery &query = {}) const;

    struct Reply {
        int status = 0;
        QJsonObject json;
        QString message;
    };

    bool call(const QByteArray &method, const QUrl &target, const QJsonObject *body, const QByteArray &ifMatch,
              Reply *reply);
    bool getPaged(const QString &path, QUrlQuery query, QList<QJsonObject> *items, QJsonObject *firstPage = nullptr);
    bool fetchInstances(const QString &masterId, const QDateTime &fromUtc, const QDateTime &toUtc,
                        QList<QJsonObject> *out);
    CalendarSync::WriteOutcome applyOccurrences(const CalendarSync::LocalItem &item, const QString &remoteId,
                                                const QString &version, bool conditional);
    CalendarSync::WriteOutcome writeFailure(const Reply &reply, const QString &what);

    GoogleCalendarConfig m_config;
    QString m_calendarZone;
    bool m_readOnly = false;
    bool m_consent = false;
};

} // namespace QindaOffice::Mail
