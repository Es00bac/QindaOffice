// SPDX-License-Identifier: GPL-3.0-or-later
#include "google_tasks_client.h"

#include <QJsonArray>
#include <QJsonDocument>

namespace QindaOffice::Mail::GoogleTasks {
using Failure = QindaTK::Protocol::Failure;

Client::Client(const Config &config)
    : m_transport(config.timeoutMs, config.allowInsecureAuth), m_base(config.baseUrl)
{
    m_transport.setForbiddenPassThrough(true);
    if (!config.secret.isEmpty()) m_transport.setAuthorization("Bearer " + config.secret.toUtf8(), {config.secret});
}

QString Client::encode(const QString &id)
{
    // "@me" and "@default" are literal path words; ids are base64url.
    return QString::fromLatin1(QUrl::toPercentEncoding(id, "@"));
}

bool Client::call(const QByteArray &method, const QString &path, const QUrlQuery &query, const QJsonObject *body,
                  const QByteArray &ifMatch, Reply *reply)
{
    *reply = {};
    QUrl url(m_base.toString(QUrl::FullyEncoded | QUrl::StripTrailingSlash) + path);
    if (!query.isEmpty()) url.setQuery(query);
    HttpTransport::Headers headers{{"Accept", "application/json"}};
    QByteArray payload;
    if (body) {
        headers.append(qMakePair(QByteArray("Content-Type"), QByteArray("application/json")));
        payload = QJsonDocument(*body).toJson(QJsonDocument::Compact);
    }
    if (!ifMatch.isEmpty()) headers.append(qMakePair(QByteArray("If-Match"), ifMatch));
    HttpTransport::Response response;
    if (!m_transport.send(method, url, headers, payload, QString(), &response)) return false;
    reply->status = response.status;
    const QJsonObject parsed = QJsonDocument::fromJson(response.body).object();
    reply->json = parsed;
    reply->message = parsed.value(QLatin1String("error")).toObject().value(QLatin1String("message")).toString();
    const QString raw = QString::fromUtf8(response.body);
    if (response.status == 403) {
        if (raw.contains(QLatin1String("insufficientPermissions")) || raw.contains(QLatin1String("ACCESS_TOKEN_SCOPE_INSUFFICIENT"))
            || raw.contains(QLatin1String("insufficient authentication scopes"), Qt::CaseInsensitive)) {
            m_consent = true;
            // AGENT-NOTE: worded to stay out of AccountRuntime::isAuthRejection's
            // text classifier - this is a consent gap, not a dead token.
            m_transport.fail(Failure::Rejected, QStringLiteral("Google Tasks access is not allowed for this account. "
                                                               "Open Account Settings, authorize the account again and "
                                                               "tick Google Tasks."));
        } else if (raw.contains(QLatin1String("rateLimitExceeded")) || raw.contains(QLatin1String("quotaExceeded"))
                   || raw.contains(QLatin1String("RATE_LIMIT_EXCEEDED"))) {
            m_transport.fail(Failure::Offline, QStringLiteral("Google is limiting requests; retry later"), 60);
        } else {
            m_transport.fail(Failure::Rejected, QStringLiteral("Google refused the request: %1")
                                                    .arg(reply->message.isEmpty() ? QStringLiteral("forbidden") : reply->message));
        }
        return false;
    }
    if (response.status >= 500) {
        m_transport.fail(Failure::Offline, QStringLiteral("Google Tasks is unavailable (HTTP %1); retry later").arg(response.status));
        return false;
    }
    return true;
}

bool Client::getAll(const QString &path, QUrlQuery query, QJsonArray *items)
{
    for (int page = 0; page < 1000; ++page) {   // a bound, not a limit anyone reaches
        Reply reply;
        if (!call("GET", path, query, nullptr, {}, &reply)) return false;
        if (reply.status != 200) {
            m_transport.fail(Failure::Rejected, QStringLiteral("Google Tasks answered HTTP %1%2").arg(reply.status)
                                                    .arg(reply.message.isEmpty() ? QString() : QStringLiteral(": ") + reply.message));
            return false;
        }
        for (const QJsonValue &item : reply.json.value(QLatin1String("items")).toArray()) items->append(item);
        const QString next = reply.json.value(QLatin1String("nextPageToken")).toString();
        if (next.isEmpty()) return true;
        query.removeAllQueryItems(QStringLiteral("pageToken"));
        query.addQueryItem(QStringLiteral("pageToken"), next);
    }
    m_transport.fail(Failure::Rejected, QStringLiteral("Google Tasks paging did not end"));
    return false;
}

} // namespace QindaOffice::Mail::GoogleTasks
