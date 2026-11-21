// SPDX-License-Identifier: GPL-3.0-or-later
#include "google_calendar_provider.h"

#include "google_calendar_backend.h"

#include <QUrl>

namespace QindaOffice::Mail {

GoogleCalendarProvider::GoogleCalendarProvider(QObject *parent)
    : HostedCalendarProvider(parent, QStringLiteral("google"))
{
}

QString GoogleCalendarProvider::validate() const
{
    const QUrl base(m_baseUrl.trimmed());
    if (!base.isValid() || base.host().isEmpty()
        || (base.scheme() != QLatin1String("https") && base.scheme() != QLatin1String("http"))) {
        return QStringLiteral("Google Calendar needs an https base URL");
    }
    if (!hasSecret()) return QStringLiteral("Google Calendar has no access token");
    if (credentials().mechanism != QLatin1String("bearer")) {
        return QStringLiteral("Google Calendar accepts bearer tokens only");
    }
    return {};
}

HostedCalendarProvider::BackendFactory GoogleCalendarProvider::backendFactory(const SyncWindow &window) const
{
    GoogleCalendarConfig config;
    config.baseUrl = QUrl(m_baseUrl.trimmed());
    config.calendarId = m_googleCalendarId.trimmed().isEmpty() ? QStringLiteral("primary")
                                                               : m_googleCalendarId.trimmed();
    config.defaultZone = defaultZoneId();
    config.secret = credentials().secret;
    config.timeoutMs = timeout();
    config.allowInsecureAuth = insecureAllowed();
    config.window = window;
    return [config] { return std::make_unique<GoogleCalendarBackend>(config); };
}

} // namespace QindaOffice::Mail
