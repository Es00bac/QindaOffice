// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Two-way sync of one Google Calendar over Google Calendar REST API v3 with
// LocalProductivityStore. Same QObject surface as GraphCalendarProvider and
// QindaTK::CalDavProvider (HostedCalendarProvider, docs/mail.md).
//
// Configure: accountId, calendarId, store, googleCalendarId (empty or
// "primary" = the account's primary calendar; secondary calendar ids come
// from listCalendars), and setSecret(accessToken, "bearer"). baseUrl is
// injectable for tests.

#include "hosted_calendar_provider.h"

#include <QtQml/qqmlregistration.h>

namespace QindaOffice::Mail {

class GoogleCalendarProvider : public HostedCalendarProvider {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString baseUrl MEMBER m_baseUrl NOTIFY configChanged)
    Q_PROPERTY(QString googleCalendarId MEMBER m_googleCalendarId NOTIFY configChanged)
public:
    explicit GoogleCalendarProvider(QObject *parent = nullptr);

protected:
    QString idPrefix() const override { return QStringLiteral("gcal"); }
    QString versionField() const override { return QStringLiteral("remoteEtag"); }
    QString validate() const override;
    BackendFactory backendFactory(const SyncWindow &window) const override;

private:
    QString m_baseUrl = QStringLiteral("https://www.googleapis.com/calendar/v3");
    QString m_googleCalendarId = QStringLiteral("primary");
};

} // namespace QindaOffice::Mail
