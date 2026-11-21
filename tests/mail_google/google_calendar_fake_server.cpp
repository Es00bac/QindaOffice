// SPDX-License-Identifier: GPL-3.0-or-later
#include "google_calendar_fake_server.h"

#include <QJsonDocument>
#include <QUrl>
#include <QUrlQuery>

namespace {

QString etagOf(int version)
{
    return QStringLiteral("\"v%1\"").arg(version);
}

QString decode(const QString &segment)
{
    return QUrl::fromPercentEncoding(segment.toUtf8());
}

} // namespace

GoogleCalendarFakeServer::GoogleCalendarFakeServer()
    : http([this](const FakeHttpServer::Request &req) { return handle(req); })
{
    Calendar primary;
    primary.id = QStringLiteral("ada@gmail.com");
    primary.summary = QStringLiteral("Ada");
    primary.backgroundColor = QStringLiteral("#4285f4");
    primary.timeZone = QStringLiteral("America/Denver");
    primary.accessRole = QStringLiteral("owner");
    primary.primary = true;
    primary.selected = true;
    calendars.append(primary);
}

GoogleCalendarFakeServer::Calendar *GoogleCalendarFakeServer::findCalendar(const QString &id)
{
    for (Calendar &c : calendars) {
        if (c.id == id || (id == QLatin1String("primary") && c.primary)) return &c;
    }
    return nullptr;
}

GoogleCalendarFakeServer::Calendar &GoogleCalendarFakeServer::calendar(const QString &id)
{
    if (Calendar *c = findCalendar(id)) return *c;
    Calendar added;
    added.id = id;
    added.summary = id;
    calendars.append(added);
    return calendars.last();
}

GoogleCalendarFakeServer::Event &GoogleCalendarFakeServer::addEvent(const QString &calendarId, const Event &event)
{
    Calendar &c = calendar(calendarId);
    Event copy = event;
    if (copy.id.isEmpty()) copy.id = QStringLiteral("evt-%1").arg(m_nextId++);
    if (copy.iCalUID.isEmpty()) copy.iCalUID = copy.id + QStringLiteral("@google.com");
    c.events.append(copy);
    return c.events.last();
}

GoogleCalendarFakeServer::Event *GoogleCalendarFakeServer::findEvent(const QString &calendarId, const QString &eventId)
{
    Calendar *c = findCalendar(calendarId);
    if (!c) return nullptr;
    for (Event &e : c->events) {
        if (e.id == eventId) return &e;
    }
    return nullptr;
}

void GoogleCalendarFakeServer::editEvent(const QString &calendarId, const QString &eventId,
                                         const std::function<void(Event &)> &change)
{
    if (Event *e = findEvent(calendarId, eventId)) {
        change(*e);
        ++e->version;
    }
}

int GoogleCalendarFakeServer::countOf(const QByteArray &method, const QString &needle) const
{
    int count = 0;
    for (const FakeHttpServer::Request &req : http.requests) {
        if (req.method == method && (needle.isEmpty() || req.rawTarget.contains(needle))) ++count;
    }
    return count;
}

FakeHttpServer::Reply GoogleCalendarFakeServer::reply(int status, const QJsonObject &body)
{
    FakeHttpServer::Reply r;
    r.status = status;
    r.headers.append(qMakePair(QByteArray("Content-Type"), QByteArray("application/json; charset=utf-8")));
    if (!body.isEmpty()) r.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    return r;
}

QJsonObject GoogleCalendarFakeServer::calendarJson(const Calendar &c) const
{
    QJsonObject o{{QStringLiteral("kind"), QStringLiteral("calendar#calendarListEntry")},
                  {QStringLiteral("id"), c.id},
                  {QStringLiteral("summary"), c.summary},
                  {QStringLiteral("backgroundColor"), c.backgroundColor},
                  {QStringLiteral("timeZone"), c.timeZone},
                  {QStringLiteral("accessRole"), c.accessRole},
                  {QStringLiteral("primary"), c.primary},
                  {QStringLiteral("selected"), c.selected}};
    if (!c.summaryOverride.isEmpty()) o.insert(QStringLiteral("summaryOverride"), c.summaryOverride);
    return o;
}

QJsonObject GoogleCalendarFakeServer::eventJson(const Event &e) const
{
    QJsonObject o{{QStringLiteral("kind"), QStringLiteral("calendar#event")},
                  {QStringLiteral("id"), e.id},
                  {QStringLiteral("etag"), etagOf(e.version)},
                  {QStringLiteral("status"), e.status},
                  {QStringLiteral("summary"), e.summary},
                  {QStringLiteral("start"), e.start},
                  {QStringLiteral("end"), e.end}};
    if (!e.description.isEmpty()) o.insert(QStringLiteral("description"), e.description);
    if (!e.location.isEmpty()) o.insert(QStringLiteral("location"), e.location);
    if (!e.recurrence.isEmpty()) o.insert(QStringLiteral("recurrence"), QJsonArray::fromStringList(e.recurrence));
    if (!e.recurringEventId.isEmpty()) o.insert(QStringLiteral("recurringEventId"), e.recurringEventId);
    if (!e.originalStartTime.isEmpty()) o.insert(QStringLiteral("originalStartTime"), e.originalStartTime);
    if (!e.iCalUID.isEmpty()) o.insert(QStringLiteral("iCalUID"), e.iCalUID);
    if (!e.hangoutLink.isEmpty()) o.insert(QStringLiteral("hangoutLink"), e.hangoutLink);
    if (!e.organizer.isEmpty()) o.insert(QStringLiteral("organizer"), e.organizer);
    if (!e.conferenceData.isEmpty()) o.insert(QStringLiteral("conferenceData"), e.conferenceData);
    if (!e.attendees.isEmpty()) o.insert(QStringLiteral("attendees"), e.attendees);
    if (e.locked) o.insert(QStringLiteral("locked"), true);
    return o;
}

FakeHttpServer::Reply GoogleCalendarFakeServer::handle(const FakeHttpServer::Request &request)
{
    if (!requiredBearer.isEmpty()) {
        const QByteArray expected = "Bearer " + requiredBearer.toUtf8();
        if (request.headers.value("authorization") != expected) {
            return reply(401, {{QStringLiteral("error"), QJsonObject{{QStringLiteral("code"), 401},
                                                                     {QStringLiteral("message"), QStringLiteral("Invalid Credentials")}}}});
        }
    }
    if (scopeMissing) {
        return reply(403, {{QStringLiteral("error"), QJsonObject{
            {QStringLiteral("code"), 403},
            {QStringLiteral("status"), QStringLiteral("PERMISSION_DENIED")},
            {QStringLiteral("message"), QStringLiteral("Request had insufficient authentication scopes.")},
            {QStringLiteral("errors"), QJsonArray{QJsonObject{{QStringLiteral("reason"), QStringLiteral("insufficientPermissions")}}}}}}});
    }
    if (apiDisabled) {
        return reply(403, {{QStringLiteral("error"), QJsonObject{
            {QStringLiteral("code"), 403},
            {QStringLiteral("message"), QStringLiteral("Google Calendar API has not been used in project 12345 before or it is disabled.")},
            {QStringLiteral("errors"), QJsonArray{QJsonObject{{QStringLiteral("reason"), QStringLiteral("accessNotConfigured")}}}}}}});
    }
    if (throttled) {
        FakeHttpServer::Reply r = reply(429, {{QStringLiteral("error"), QJsonObject{
            {QStringLiteral("code"), 429}, {QStringLiteral("message"), QStringLiteral("Rate Limit Exceeded")}}}});
        r.headers.append(qMakePair(QByteArray("Retry-After"), QByteArray("45")));
        return r;
    }

    const QUrl url(QStringLiteral("http://localhost") + request.rawTarget);
    const QString path = url.path(QUrl::FullyEncoded);
    const QUrlQuery query(url);
    const int offset = query.queryItemValue(QStringLiteral("pageToken")).toInt();
    const int limit = qMax(1, pageSize);

    // GET /calendar/v3/users/me/calendarList
    if (request.method == "GET" && path == QLatin1String("/calendar/v3/users/me/calendarList")) {
        QJsonArray items;
        const int end = qMin<int>(int(calendars.size()), offset + limit);
        for (int i = offset; i < end; ++i) items.append(calendarJson(calendars.at(i)));
        QJsonObject body{{QStringLiteral("kind"), QStringLiteral("calendar#calendarList")},
                         {QStringLiteral("items"), items}};
        if (end < calendars.size()) body.insert(QStringLiteral("nextPageToken"), QString::number(end));
        return reply(200, body);
    }

    const QString prefix = QStringLiteral("/calendar/v3/calendars/");
    if (!path.startsWith(prefix)) return reply(404, {{QStringLiteral("error"), QJsonObject{{QStringLiteral("message"), QStringLiteral("Not found")}}}});

    const QStringList parts = path.mid(prefix.size()).split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (parts.size() < 2 || parts.at(1) != QLatin1String("events")) {
        return reply(404, {{QStringLiteral("error"), QJsonObject{{QStringLiteral("message"), QStringLiteral("Unknown path")}}}});
    }
    const QString calId = decode(parts.at(0));
    Calendar *cal = findCalendar(calId);
    if (!cal) {
        return reply(404, {{QStringLiteral("error"), QJsonObject{{QStringLiteral("message"), QStringLiteral("Calendar not found")}}}});
    }

    // /calendars/{calId}/events
    if (parts.size() == 2) {
        if (request.method == "GET") {
            const bool showDeleted = query.queryItemValue(QStringLiteral("showDeleted")) == QLatin1String("true");
            QList<Event> visible;
            for (const Event &e : std::as_const(cal->events)) {
                if (!showDeleted && e.status == QLatin1String("cancelled") && e.recurringEventId.isEmpty()) continue;
                visible.append(e);
            }
            QJsonArray items;
            const int end = qMin<int>(int(visible.size()), offset + limit);
            for (int i = offset; i < end; ++i) items.append(eventJson(visible.at(i)));
            QJsonObject body{{QStringLiteral("kind"), QStringLiteral("calendar#events")},
                             {QStringLiteral("timeZone"), cal->timeZone},
                             {QStringLiteral("accessRole"), cal->accessRole},
                             {QStringLiteral("items"), items}};
            if (end < visible.size()) body.insert(QStringLiteral("nextPageToken"), QString::number(end));
            return reply(200, body);
        }
        if (request.method == "POST") {
            const QJsonObject body = QJsonDocument::fromJson(request.body).object();
            Event e;
            e.id = QStringLiteral("evt-%1").arg(m_nextId++);
            e.iCalUID = e.id + QStringLiteral("@google.com");
            e.summary = body.value(QLatin1String("summary")).toString();
            e.description = body.value(QLatin1String("description")).toString();
            e.location = body.value(QLatin1String("location")).toString();
            e.start = body.value(QLatin1String("start")).toObject();
            e.end = body.value(QLatin1String("end")).toObject();
            for (const QJsonValue &v : body.value(QLatin1String("recurrence")).toArray()) e.recurrence.append(v.toString());
            e.attendees = body.value(QLatin1String("attendees")).toArray();
            cal->events.append(e);
            return reply(200, eventJson(cal->events.last()));
        }
    }

    const QString eventId = decode(parts.at(2));

    // /calendars/{calId}/events/{eventId}/instances
    if (parts.size() == 4 && parts.at(3) == QLatin1String("instances") && request.method == "GET") {
        const bool showDeleted = query.queryItemValue(QStringLiteral("showDeleted")) == QLatin1String("true");
        QJsonArray items;
        for (const Event &e : std::as_const(cal->events)) {
            if (e.recurringEventId != eventId) continue;
            if (!showDeleted && e.status == QLatin1String("cancelled")) continue;
            items.append(eventJson(e));
        }
        return reply(200, {{QStringLiteral("kind"), QStringLiteral("calendar#events")}, {QStringLiteral("items"), items}});
    }

    // /calendars/{calId}/events/{eventId}
    if (parts.size() == 3) {
        Event *e = findEvent(calId, eventId);
        if (request.method == "GET") {
            if (!e) return reply(404, {{QStringLiteral("error"), QJsonObject{{QStringLiteral("message"), QStringLiteral("Not found")}}}});
            return reply(200, eventJson(*e));
        }
        if (request.method == "PATCH") {
            if (beforePatch) {
                auto fn = std::move(beforePatch);
                beforePatch = nullptr;
                fn();
                e = findEvent(calId, eventId);
            }
            if (!e) return reply(404, {{QStringLiteral("error"), QJsonObject{{QStringLiteral("message"), QStringLiteral("Not found")}}}});
            const QByteArray ifMatch = request.headers.value("if-match");
            if (!ifMatch.isEmpty() && QString::fromUtf8(ifMatch) != etagOf(e->version)) {
                return reply(412, {{QStringLiteral("error"), QJsonObject{{QStringLiteral("message"), QStringLiteral("Precondition Failed")}}}});
            }
            const QJsonObject body = QJsonDocument::fromJson(request.body).object();
            if (body.contains(QLatin1String("summary"))) e->summary = body.value(QLatin1String("summary")).toString();
            if (body.contains(QLatin1String("description"))) e->description = body.value(QLatin1String("description")).toString();
            if (body.contains(QLatin1String("location"))) e->location = body.value(QLatin1String("location")).toString();
            if (body.contains(QLatin1String("start"))) e->start = body.value(QLatin1String("start")).toObject();
            if (body.contains(QLatin1String("end"))) e->end = body.value(QLatin1String("end")).toObject();
            if (body.contains(QLatin1String("status"))) e->status = body.value(QLatin1String("status")).toString();
            if (body.contains(QLatin1String("recurrence"))) {
                e->recurrence.clear();
                for (const QJsonValue &v : body.value(QLatin1String("recurrence")).toArray()) e->recurrence.append(v.toString());
            }
            ++e->version;
            return reply(200, eventJson(*e));
        }
        if (request.method == "DELETE") {
            if (!e) return reply(404, {{QStringLiteral("error"), QJsonObject{{QStringLiteral("message"), QStringLiteral("Not found")}}}});
            const QByteArray ifMatch = request.headers.value("if-match");
            if (!ifMatch.isEmpty() && QString::fromUtf8(ifMatch) != etagOf(e->version)) {
                return reply(412, {{QStringLiteral("error"), QJsonObject{{QStringLiteral("message"), QStringLiteral("Precondition Failed")}}}});
            }
            if (!e->recurringEventId.isEmpty()) {
                e->status = QStringLiteral("cancelled");
                ++e->version;
            } else {
                cal->events.removeIf([&eventId](const Event &row) { return row.id == eventId; });
            }
            return reply(204, {});
        }
    }

    return reply(405, {{QStringLiteral("error"), QJsonObject{{QStringLiteral("message"), QStringLiteral("Method not allowed")}}}});
}
