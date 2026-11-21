// SPDX-License-Identifier: GPL-3.0-or-later
#include "google_calendar_backend.h"

#include "google_calendar_mapping.h"

#include <QHash>
#include <QJsonDocument>

namespace QindaOffice::Mail {
namespace {

using CalendarSync::LocalItem;
using CalendarSync::RemoteEvent;
using CalendarSync::WriteOutcome;
using Failure = QindaTK::Protocol::Failure;

QString encodeSegment(const QString &segment)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(segment));
}

WriteOutcome outcome(WriteOutcome::Kind kind, const QString &error = {}, const QString &remoteId = {},
                     const QString &version = {})
{
    return {kind, remoteId, version, error};
}

bool success(int status)
{
    return status >= 200 && status < 300;
}

bool hasRecurrence(const QJsonObject &event)
{
    return !event.value(QLatin1String("recurrence")).toArray().isEmpty();
}

} // namespace

GoogleCalendarBackend::GoogleCalendarBackend(const GoogleCalendarConfig &config)
    : Backend(config.timeoutMs, config.allowInsecureAuth)
    , m_config(config)
{
    transport().setForbiddenPassThrough(true);
    if (!config.secret.isEmpty()) {
        transport().setAuthorization("Bearer " + config.secret.toUtf8(), {config.secret});
    }
}

QString GoogleCalendarBackend::encodedCalendarId() const
{
    const QString id = m_config.calendarId.trimmed().isEmpty() ? QStringLiteral("primary") : m_config.calendarId.trimmed();
    return encodeSegment(id);
}

QString GoogleCalendarBackend::eventPath(const QString &eventId) const
{
    return QStringLiteral("/calendars/%1/events/%2").arg(encodedCalendarId(), encodeSegment(eventId));
}

QUrl GoogleCalendarBackend::url(const QString &path, const QUrlQuery &query) const
{
    QUrl target(m_config.baseUrl.toString(QUrl::FullyEncoded | QUrl::StripTrailingSlash) + path);
    if (!query.isEmpty()) target.setQuery(query);
    return target;
}

bool GoogleCalendarBackend::call(const QByteArray &method, const QUrl &target, const QJsonObject *body,
                                 const QByteArray &ifMatch, Reply *reply)
{
    *reply = {};
    HttpTransport::Headers headers{{"Accept", "application/json"}};
    QByteArray payload;
    if (body != nullptr) {
        headers.append(qMakePair(QByteArray("Content-Type"), QByteArray("application/json; charset=utf-8")));
        payload = QJsonDocument(*body).toJson(QJsonDocument::Compact);
    }
    if (!ifMatch.isEmpty()) {
        headers.append(qMakePair(QByteArray("If-Match"), ifMatch));
    }
    HttpTransport::Response response;
    if (!transport().send(method, target, headers, payload, QString(), &response)) return false;
    reply->status = response.status;
    const QJsonObject parsed = QJsonDocument::fromJson(response.body).object();
    reply->json = parsed;
    reply->message = parsed.value(QLatin1String("error")).toObject().value(QLatin1String("message")).toString();
    const QString raw = QString::fromUtf8(response.body);
    if (response.status == 403) {
        if (raw.contains(QLatin1String("insufficientPermissions"))
            || raw.contains(QLatin1String("ACCESS_TOKEN_SCOPE_INSUFFICIENT"))
            || raw.contains(QLatin1String("insufficient authentication scopes"), Qt::CaseInsensitive)) {
            m_consent = true;
            // AGENT-NOTE: worded to stay out of AccountRuntime::isAuthRejection's
            // text classifier - a consent gap is a notice, not a dead token.
            transport().fail(Failure::Rejected,
                             QStringLiteral("Google Calendar access is not allowed for this account. "
                                            "Open Account Settings, authorize the account again and tick Google Calendar."));
        } else if (raw.contains(QLatin1String("rateLimitExceeded"))
                   || raw.contains(QLatin1String("userRateLimitExceeded"))
                   || raw.contains(QLatin1String("quotaExceeded"))
                   || raw.contains(QLatin1String("RATE_LIMIT_EXCEEDED"))) {
            transport().fail(Failure::Offline, QStringLiteral("Google Calendar is limiting requests; retry later"), 60);
        } else if (raw.contains(QLatin1String("accessNotConfigured"))
                   || raw.contains(QLatin1String("API has not been used"), Qt::CaseInsensitive)
                   || raw.contains(QLatin1String("SERVICE_DISABLED"))) {
            transport().fail(Failure::Rejected,
                             QStringLiteral("Google Calendar API is disabled in your Google Cloud project. "
                                            "Enable Google Calendar API in APIs & Services ▸ Library, then sync again."));
        } else {
            transport().fail(Failure::Rejected,
                             QStringLiteral("Google Calendar refused the request: %1")
                                 .arg(reply->message.isEmpty() ? QStringLiteral("forbidden") : reply->message));
        }
        return false;
    }
    if (response.status >= 500) {
        transport().fail(Failure::Offline,
                         QStringLiteral("Google Calendar is unavailable (HTTP %1); retry later").arg(response.status));
        return false;
    }
    return true;
}

bool GoogleCalendarBackend::getPaged(const QString &path, QUrlQuery query, QList<QJsonObject> *items,
                                     QJsonObject *firstPage)
{
    for (int page = 0; page < m_config.maxPages; ++page) {
        Reply reply;
        if (!call("GET", url(path, query), nullptr, {}, &reply)) return false;
        if (reply.status != 200) {
            transport().fail(Failure::Rejected,
                             QStringLiteral("Google Calendar answered HTTP %1%2")
                                 .arg(reply.status)
                                 .arg(reply.message.isEmpty() ? QString() : QStringLiteral(": ") + reply.message));
            return false;
        }
        if (page == 0 && firstPage != nullptr) *firstPage = reply.json;
        for (const QJsonValue &v : reply.json.value(QLatin1String("items")).toArray()) {
            if (v.isObject()) items->append(v.toObject());
        }
        const QString next = reply.json.value(QLatin1String("nextPageToken")).toString();
        if (next.isEmpty()) return true;
        query.removeAllQueryItems(QStringLiteral("pageToken"));
        query.addQueryItem(QStringLiteral("pageToken"), next);
    }
    transport().fail(Failure::Rejected,
                     QStringLiteral("Google Calendar returned more than %1 pages for the sync window").arg(m_config.maxPages));
    return false;
}

bool GoogleCalendarBackend::fetchInstances(const QString &masterId, const QDateTime &fromUtc, const QDateTime &toUtc,
                                           QList<QJsonObject> *out)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("showDeleted"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("maxResults"), QString::number(m_config.pageSize));
    if (fromUtc.isValid()) query.addQueryItem(QStringLiteral("timeMin"), fromUtc.toUTC().toString(Qt::ISODate));
    if (toUtc.isValid()) query.addQueryItem(QStringLiteral("timeMax"), toUtc.toUTC().toString(Qt::ISODate));
    return getPaged(eventPath(masterId) + QStringLiteral("/instances"), query, out);
}

bool GoogleCalendarBackend::list(QMap<QString, RemoteEvent> *out)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("singleEvents"), QStringLiteral("false"));
    query.addQueryItem(QStringLiteral("showDeleted"), QStringLiteral("false"));
    query.addQueryItem(QStringLiteral("maxResults"), QString::number(m_config.pageSize));
    if (m_config.window.startUtc.isValid()) {
        query.addQueryItem(QStringLiteral("timeMin"), m_config.window.startUtc.toUTC().toString(Qt::ISODate));
    }
    if (m_config.window.endUtc.isValid()) {
        query.addQueryItem(QStringLiteral("timeMax"), m_config.window.endUtc.toUTC().toString(Qt::ISODate));
    }

    QList<QJsonObject> rows;
    QJsonObject meta;
    if (!getPaged(QStringLiteral("/calendars/%1/events").arg(encodedCalendarId()), query, &rows, &meta)) {
        return false;
    }
    m_calendarZone = meta.value(QLatin1String("timeZone")).toString();
    const QString accessRole = meta.value(QLatin1String("accessRole")).toString();
    if (!accessRole.isEmpty()) {
        m_readOnly = accessRole != QLatin1String("owner") && accessRole != QLatin1String("writer");
    }

    QList<QJsonObject> primaries;
    QHash<QString, QList<QJsonObject>> byMaster;
    for (const QJsonObject &row : std::as_const(rows)) {
        const QString masterId = row.value(QLatin1String("recurringEventId")).toString();
        if (!masterId.isEmpty()) {
            byMaster[masterId].append(row);
            continue;
        }
        if (row.value(QLatin1String("status")).toString() == QLatin1String("cancelled")) continue;
        if (!row.contains(QLatin1String("start"))) continue;
        primaries.append(row);
    }

    for (const QJsonObject &event : std::as_const(primaries)) {
        const QString id = event.value(QLatin1String("id")).toString();
        const GoogleCalendar::MapContext ctx{m_calendarZone, m_config.defaultZone,
                                             preferredZones(id, m_config.defaultZone), m_readOnly};
        const GoogleCalendar::MappedEvent mapped = GoogleCalendar::mapEvent(event, byMaster.value(id), ctx);
        if (!mapped.ok) {
            errors().append(mapped.error);
            continue;
        }
        out->insert(mapped.remoteId, {mapped.remoteId, mapped.version, true, mapped.fields});
    }
    return true;
}

bool GoogleCalendarBackend::fetch(const QStringList &ids, QMap<QString, RemoteEvent> *out)
{
    for (const QString &id : ids) {
        Reply reply;
        if (!call("GET", url(eventPath(id)), nullptr, {}, &reply)) return false;
        if (reply.status == 404 || reply.status == 410) continue;
        if (reply.status != 200) {
            transport().fail(Failure::Rejected,
                             QStringLiteral("Google Calendar GET event answered HTTP %1%2")
                                 .arg(reply.status)
                                 .arg(reply.message.isEmpty() ? QString() : QStringLiteral(": ") + reply.message));
            return false;
        }
        if (reply.json.value(QLatin1String("status")).toString() == QLatin1String("cancelled")) continue;
        QList<QJsonObject> instances;
        if (hasRecurrence(reply.json)) {
            if (!fetchInstances(id, m_config.window.startUtc, m_config.window.endUtc, &instances)) return false;
        }
        const GoogleCalendar::MapContext ctx{m_calendarZone, m_config.defaultZone,
                                             preferredZones(id, m_config.defaultZone), m_readOnly};
        const GoogleCalendar::MappedEvent mapped = GoogleCalendar::mapEvent(reply.json, instances, ctx);
        if (!mapped.ok) {
            errors().append(mapped.error);
            continue;
        }
        out->insert(mapped.remoteId, {mapped.remoteId, mapped.version, true, mapped.fields});
    }
    return true;
}

WriteOutcome GoogleCalendarBackend::writeFailure(const Reply &reply, const QString &what)
{
    if (reply.status == 412) return outcome(WriteOutcome::Conflict);
    if (reply.status == 404 || reply.status == 410) return outcome(WriteOutcome::Gone);
    return outcome(WriteOutcome::Failed,
                   QStringLiteral("Google Calendar could not %1 (HTTP %2%3)")
                       .arg(what)
                       .arg(reply.status)
                       .arg(reply.message.isEmpty() ? QString() : QStringLiteral(": ") + reply.message));
}

WriteOutcome GoogleCalendarBackend::create(const LocalItem &item)
{
    QJsonObject body;
    QString error;
    if (!GoogleCalendar::eventBody(item.record, SeriesChanges{}, true, &body, &error)) {
        return outcome(WriteOutcome::Failed, error);
    }
    Reply reply;
    if (!call("POST", url(QStringLiteral("/calendars/%1/events").arg(encodedCalendarId())), &body, {}, &reply)) {
        return outcome(WriteOutcome::Failed, transport().error());
    }
    if (!success(reply.status)) return writeFailure(reply, QStringLiteral("create the event"));
    const QString remoteId = reply.json.value(QLatin1String("id")).toString();
    const QString version = reply.json.value(QLatin1String("etag")).toString();
    if (remoteId.isEmpty()) {
        return outcome(WriteOutcome::Failed, QStringLiteral("Google Calendar created an event without an id"));
    }
    preferZone(remoteId, item.record.value(QStringLiteral("zone")).toString());
    if (!item.record.value(QStringLiteral("exceptions")).toList().isEmpty()
        || !item.record.value(QStringLiteral("overrides")).toList().isEmpty()) {
        const WriteOutcome occ = applyOccurrences(item, remoteId, version, false);
        if (occ.kind != WriteOutcome::Done) return occ;
    }
    return outcome(WriteOutcome::Done, {}, remoteId, version);
}

WriteOutcome GoogleCalendarBackend::update(const LocalItem &item, const QString &version)
{
    const QVariantMap baseline = item.baseline();
    const SeriesChanges series = seriesChanges(baseline, item.record);
    const bool needOccurrences = occurrencesNeedWrite(baseline, item.record, series);
    QString latestVersion = version;

    if (series.any() || !needOccurrences) {
        QJsonObject body;
        QString error;
        if (!GoogleCalendar::eventBody(item.record, series, baseline.isEmpty(), &body, &error)) {
            return outcome(WriteOutcome::Failed, error);
        }
        if (!body.isEmpty()) {
            Reply reply;
            if (!call("PATCH", url(eventPath(item.remoteId)), &body, version.toUtf8(), &reply)) {
                return outcome(WriteOutcome::Failed, transport().error());
            }
            if (!success(reply.status)) return writeFailure(reply, QStringLiteral("update the event"));
            const QString updatedEtag = reply.json.value(QLatin1String("etag")).toString();
            if (!updatedEtag.isEmpty()) latestVersion = updatedEtag;
        }
    }
    if (needOccurrences) {
        return applyOccurrences(item, item.remoteId, latestVersion, !series.any());
    }
    return outcome(WriteOutcome::Done, {}, item.remoteId, latestVersion);
}

WriteOutcome GoogleCalendarBackend::applyOccurrences(const LocalItem &item, const QString &remoteId,
                                                     const QString &version, bool conditional)
{
    QMap<QString, RemoteEvent> fetched;
    if (!fetch({remoteId}, &fetched)) return outcome(WriteOutcome::Failed, transport().error());
    if (!fetched.contains(remoteId)) return outcome(WriteOutcome::Gone);
    const RemoteEvent server = fetched.value(remoteId);
    if (conditional && !version.isEmpty() && server.version != version) {
        return outcome(WriteOutcome::Conflict);
    }

    const OccurrenceChanges changes = occurrenceChanges(server.fields, item.record);
    const QString zone = server.fields.value(QStringLiteral("zone")).toString();
    const bool allDay = server.fields.value(QStringLiteral("allDay")).toBool();
    const QVariantMap known = server.fields.value(QStringLiteral("remoteOccurrences")).toMap();

    QVariantList updates = changes.overrides + changes.restored;
    for (const QString &key : changes.reinstated) {
        updates.append(QVariantMap{{QStringLiteral("recurrenceId"), key}});
    }

    QStringList keys = changes.excluded;
    for (const QVariant &v : std::as_const(updates)) {
        const QString key = canonicalKey(v.toMap().value(QStringLiteral("recurrenceId")).toString());
        if (!key.isEmpty() && !keys.contains(key)) keys.append(key);
    }

    QMap<QString, QString> ids;
    for (const QString &key : std::as_const(keys)) {
        QString instId = known.value(key).toString();
        if (instId.isEmpty()) {
            const QDateTime original = wallTime(key, zone);
            QList<QJsonObject> rows;
            if (!original.isValid() || !fetchInstances(remoteId, original.addDays(-1), original.addDays(2), &rows)) {
                return outcome(WriteOutcome::Failed, transport().error());
            }
            for (const QJsonObject &row : std::as_const(rows)) {
                if (GoogleCalendar::originalKey(row, zone, allDay) == key) {
                    instId = row.value(QLatin1String("id")).toString();
                    break;
                }
            }
        }
        if (instId.isEmpty()) {
            return outcome(WriteOutcome::Conflict,
                           QStringLiteral("The occurrence %1 no longer exists on Google Calendar").arg(key));
        }
        ids.insert(key, instId);
    }

    QList<QPair<QString, QJsonObject>> patches;
    for (const QVariant &v : std::as_const(updates)) {
        const QVariantMap entry = v.toMap();
        const QString key = canonicalKey(entry.value(QStringLiteral("recurrenceId")).toString());
        QJsonObject body;
        QString error;
        if (!GoogleCalendar::occurrenceBody(item.record, key, entry.size() > 1 ? entry : QVariantMap(), &body, &error)) {
            return outcome(WriteOutcome::Conflict, error);
        }
        patches.append({ids.value(key), body});
    }

    for (const QString &key : changes.excluded) {
        Reply reply;
        if (!call("DELETE", url(eventPath(ids.value(key))), nullptr, {}, &reply)) {
            return outcome(WriteOutcome::Failed, transport().error());
        }
        if (!success(reply.status) && reply.status != 404 && reply.status != 410) {
            return writeFailure(reply, QStringLiteral("cancel an occurrence"));
        }
    }
    for (const auto &[instId, body] : std::as_const(patches)) {
        Reply reply;
        if (!call("PATCH", url(eventPath(instId)), &body, {}, &reply)) {
            return outcome(WriteOutcome::Failed, transport().error());
        }
        if (!success(reply.status)) {
            const WriteOutcome failed = writeFailure(reply, QStringLiteral("update an occurrence"));
            return failed.kind == WriteOutcome::Gone ? outcome(WriteOutcome::Conflict) : failed;
        }
    }
    return outcome(WriteOutcome::Done, {}, remoteId);
}

WriteOutcome GoogleCalendarBackend::remove(const LocalItem &item, const QString &version)
{
    Reply reply;
    if (!call("DELETE", url(eventPath(item.remoteId)), nullptr, version.toUtf8(), &reply)) {
        return outcome(WriteOutcome::Failed, transport().error());
    }
    if (success(reply.status) || reply.status == 404 || reply.status == 410) {
        return outcome(WriteOutcome::Done, {}, item.remoteId);
    }
    return writeFailure(reply, QStringLiteral("delete the event"));
}

bool GoogleCalendarBackend::listCalendars(QVariantList *out)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("maxResults"), QString::number(m_config.pageSize));
    QList<QJsonObject> rows;
    if (!getPaged(QStringLiteral("/users/me/calendarList"), query, &rows)) return false;
    for (const QJsonObject &row : std::as_const(rows)) {
        if (row.value(QLatin1String("deleted")).toBool()) continue;
        const QVariantMap mapped = GoogleCalendar::mapCalendarListItem(row);
        if (!mapped.value(QStringLiteral("id")).toString().isEmpty()) out->append(mapped);
    }
    return true;
}

} // namespace QindaOffice::Mail
