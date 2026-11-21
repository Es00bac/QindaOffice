// SPDX-License-Identifier: GPL-3.0-or-later
#include "google_calendar_mapping.h"

#include <qindatk/recurrence_service.h>

#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>
#include <QTimeZone>

#include <algorithm>

namespace QindaOffice::Mail::GoogleCalendar {
namespace {

QString str(const QJsonObject &o, const char *key)
{
    return o.value(QLatin1String(key)).toString();
}

QString field(const QVariantMap &record, const char *key)
{
    return record.value(QString::fromLatin1(key)).toString();
}

const QStringList &dayCodes()
{
    static const QStringList codes{QStringLiteral("MO"), QStringLiteral("TU"), QStringLiteral("WE"),
                                   QStringLiteral("TH"), QStringLiteral("FR"), QStringLiteral("SA"),
                                   QStringLiteral("SU")};
    return codes;
}

QString validZone(const QString &candidate)
{
    const QString trimmed = candidate.trimmed();
    if (trimmed.isEmpty()) return {};
    const QTimeZone tz(trimmed.toUtf8());
    return tz.isValid() ? QString::fromLatin1(tz.id()) : QString();
}

QString pickZone(const QJsonObject &startObj, const MapContext &context)
{
    const QString fromStart = validZone(str(startObj, "timeZone"));
    if (!fromStart.isEmpty()) return fromStart;
    const QString fromCalendar = validZone(context.calendarZone);
    if (!fromCalendar.isEmpty()) return fromCalendar;
    for (const QString &pref : context.preferredZones) {
        const QString z = validZone(pref);
        if (!z.isEmpty()) return z;
    }
    const QString fallback = validZone(context.defaultZone);
    return fallback.isEmpty() ? QStringLiteral("UTC") : fallback;
}

// Parses a Google Calendar start/end/originalStartTime object into a local
// wall QDateTime in `zone`.
bool parseStamp(const QJsonObject &obj, const QString &zone, QDateTime *wall, bool *allDay)
{
    const QString dateOnly = str(obj, "date").trimmed();
    if (!dateOnly.isEmpty()) {
        const QDate d = QDate::fromString(dateOnly, Qt::ISODate);
        if (!d.isValid()) return false;
        const QTimeZone tz(zone.toUtf8());
        *wall = d.startOfDay(tz.isValid() ? tz : QTimeZone::UTC);
        *allDay = true;
        return true;
    }
    const QString dtText = str(obj, "dateTime").trimmed();
    if (dtText.isEmpty()) return false;
    const QDateTime instant = QDateTime::fromString(dtText, Qt::ISODateWithMs);
    const QDateTime parsed = instant.isValid() ? instant : QDateTime::fromString(dtText, Qt::ISODate);
    if (!parsed.isValid()) return false;
    const QDateTime zoned = toWall(parsed, zone);
    if (!zoned.isValid()) return false;
    *wall = zoned;
    *allDay = false;
    return true;
}

QDate parseIcalUntilDate(const QString &value, const QString &zone)
{
    if (value.size() == 8) {
        return QDate::fromString(value, QStringLiteral("yyyyMMdd"));
    }
    if (value.endsWith(QLatin1Char('Z'))) {
        const QDateTime utc = QDateTime::fromString(value, QStringLiteral("yyyyMMdd'T'HHmmss'Z'"));
        if (!utc.isValid()) return {};
        const QDateTime zoned = toWall(QDateTime(utc.date(), utc.time(), QTimeZone::UTC), zone);
        return zoned.isValid() ? zoned.date() : utc.date();
    }
    const QDateTime local = QDateTime::fromString(value, QStringLiteral("yyyyMMdd'T'HHmmss"));
    return local.isValid() ? local.date() : QDate();
}

void parseExdateLine(const QString &line, const QString &zone, bool allDay, QSet<QString> *exceptions)
{
    // Examples: EXDATE;VALUE=DATE:20260505,20260512
    //           EXDATE;TZID=America/Denver:20260505T090000
    //           EXDATE:20260505T150000Z
    const qsizetype colon = line.indexOf(QLatin1Char(':'));
    if (colon < 0) return;
    const QString header = line.left(colon);
    const QString values = line.mid(colon + 1);
    QString lineZone = zone;
    static const QRegularExpression tzidRe(QStringLiteral("TZID=([^;]+)"), QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch tzMatch = tzidRe.match(header);
    if (tzMatch.hasMatch()) {
        const QString z = validZone(tzMatch.captured(1));
        if (!z.isEmpty()) lineZone = z;
    }
    for (const QString &raw : values.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const QString token = raw.trimmed();
        if (token.size() == 8) {
            const QDate d = QDate::fromString(token, QStringLiteral("yyyyMMdd"));
            if (d.isValid()) exceptions->insert(d.toString(Qt::ISODate));
        } else if (token.endsWith(QLatin1Char('Z'))) {
            const QDateTime utc = QDateTime::fromString(token, QStringLiteral("yyyyMMdd'T'HHmmss'Z'"));
            if (utc.isValid()) {
                const QDateTime wall = toWall(QDateTime(utc.date(), utc.time(), QTimeZone::UTC), zone);
                if (wall.isValid()) exceptions->insert(occurrenceKey(wall, allDay));
            }
        } else {
            const QDateTime local = QDateTime::fromString(token, QStringLiteral("yyyyMMdd'T'HHmmss"));
            if (local.isValid()) {
                const QTimeZone tz(lineZone.toUtf8());
                const QDateTime instant(local.date(), local.time(), tz.isValid() ? tz : QTimeZone::UTC,
                                        QDateTime::TransitionResolution::PreferBefore);
                const QDateTime wall = toWall(instant, zone);
                if (wall.isValid()) exceptions->insert(occurrenceKey(wall, allDay));
            }
        }
    }
}

QJsonObject dateTimeJson(const QDateTime &wall, bool allDay, const QString &zone)
{
    if (allDay) {
        return QJsonObject{{QStringLiteral("date"), wall.date().toString(Qt::ISODate)}};
    }
    return QJsonObject{{QStringLiteral("dateTime"), wall.toString(Qt::ISODate)},
                       {QStringLiteral("timeZone"), zone}};
}

QString onlineMeetingUrlOf(const QJsonObject &event)
{
    const QJsonArray entries = event.value(QLatin1String("conferenceData")).toObject()
                                   .value(QLatin1String("entryPoints")).toArray();
    for (const QJsonValue &v : entries) {
        const QJsonObject ep = v.toObject();
        if (str(ep, "entryPointType") == QLatin1String("video") && !str(ep, "uri").isEmpty()) {
            return str(ep, "uri");
        }
    }
    return str(event, "hangoutLink");
}

} // namespace

QString normalizedColor(const QString &color)
{
    static const QRegularExpression hex(QStringLiteral("^#([0-9A-Fa-f]{6})([0-9A-Fa-f]{2})?$"));
    const QRegularExpressionMatch match = hex.match(color.trimmed());
    return match.hasMatch() ? QLatin1Char('#') + match.captured(1).toLower() : QString();
}

QVariant parseRrule(const QString &rrule, const QString &zone)
{
    QString body = rrule.trimmed();
    if (body.startsWith(QLatin1String("RRULE:"), Qt::CaseInsensitive)) body = body.mid(6);
    QVariantMap rule{{QStringLiteral("interval"), 1}, {QStringLiteral("endMode"), QStringLiteral("never")}};
    for (const QString &part : body.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const QString key = part.section(QLatin1Char('='), 0, 0).toUpper();
        const QString value = part.section(QLatin1Char('='), 1).toUpper();
        if (key == QLatin1String("FREQ")) {
            static const QStringList supported{QStringLiteral("DAILY"), QStringLiteral("WEEKLY"),
                                               QStringLiteral("MONTHLY"), QStringLiteral("YEARLY")};
            if (!supported.contains(value)) return {};
            rule.insert(QStringLiteral("frequency"), value.toLower());
        } else if (key == QLatin1String("INTERVAL")) {
            const int interval = value.toInt();
            if (interval < 1) return {};
            rule.insert(QStringLiteral("interval"), interval);
        } else if (key == QLatin1String("COUNT")) {
            const int count = value.toInt();
            if (count < 1) return {};
            rule.insert(QStringLiteral("endMode"), QStringLiteral("count"));
            rule.insert(QStringLiteral("count"), count);
        } else if (key == QLatin1String("UNTIL")) {
            const QDate until = parseIcalUntilDate(value, zone);
            if (!until.isValid()) return {};
            rule.insert(QStringLiteral("endMode"), QStringLiteral("until"));
            rule.insert(QStringLiteral("until"), until.toString(Qt::ISODate));
        } else if (key == QLatin1String("BYDAY")) {
            QVariantList weekdays;
            for (const QString &code : value.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
                const qsizetype day = dayCodes().indexOf(code);
                if (day < 0) return {}; // ordinal weekdays such as 1MO stay raw
                weekdays.append(int(day) + 1);
            }
            rule.insert(QStringLiteral("weekdays"), weekdays);
        } else if (key != QLatin1String("WKST")) {
            return {}; // BYMONTHDAY, BYSETPOS, etc. stay raw
        }
    }
    const QString frequency = rule.value(QStringLiteral("frequency")).toString();
    if (frequency.isEmpty() || (rule.contains(QStringLiteral("weekdays")) && frequency != QLatin1String("weekly"))) {
        return {};
    }
    return rule;
}

QString formatRrule(const QVariantMap &rule, const QString &zone, bool allDay)
{
    QString text = QStringLiteral("RRULE:FREQ=") + rule.value(QStringLiteral("frequency")).toString().toUpper();
    const int interval = rule.value(QStringLiteral("interval"), 1).toInt();
    if (interval > 1) text += QStringLiteral(";INTERVAL=%1").arg(interval);
    QStringList days;
    for (const QVariant &day : rule.value(QStringLiteral("weekdays")).toList()) {
        if (day.toInt() >= 1 && day.toInt() <= 7) days.append(dayCodes().at(day.toInt() - 1));
    }
    if (!days.isEmpty()) text += QStringLiteral(";BYDAY=") + days.join(QLatin1Char(','));
    const QString endMode = rule.value(QStringLiteral("endMode")).toString();
    if (endMode == QLatin1String("count")) {
        text += QStringLiteral(";COUNT=%1").arg(rule.value(QStringLiteral("count")).toInt());
    } else if (endMode == QLatin1String("until")) {
        const QDate until = QDate::fromString(rule.value(QStringLiteral("until")).toString(), Qt::ISODate);
        if (until.isValid()) {
            if (allDay) {
                text += QStringLiteral(";UNTIL=") + until.toString(QStringLiteral("yyyyMMdd"));
            } else {
                const QTimeZone tz(zone.toUtf8());
                const QDateTime last(until, QTime(23, 59, 59), tz.isValid() ? tz : QTimeZone::UTC,
                                     QDateTime::TransitionResolution::PreferBefore);
                text += QStringLiteral(";UNTIL=") + last.toUTC().toString(QStringLiteral("yyyyMMdd'T'HHmmss'Z'"));
            }
        }
    }
    return text;
}

QString originalKey(const QJsonObject &instance, const QString &masterZone, bool masterAllDay)
{
    const QJsonObject orig = instance.value(QLatin1String("originalStartTime")).toObject();
    if (orig.isEmpty()) return {};
    QDateTime wall;
    bool allDay = false;
    if (!parseStamp(orig, masterZone, &wall, &allDay)) return {};
    return occurrenceKey(wall, masterAllDay || allDay);
}

MappedEvent mapEvent(const QJsonObject &event, const QList<QJsonObject> &instances, const MapContext &context)
{
    MappedEvent out;
    out.remoteId = str(event, "id");
    out.version = str(event, "etag");
    if (out.remoteId.isEmpty()) {
        out.error = QStringLiteral("Google Calendar event has no id");
        return out;
    }
    const QJsonObject startObj = event.value(QLatin1String("start")).toObject();
    const QJsonObject endObj = event.value(QLatin1String("end")).toObject();
    const QString zone = pickZone(startObj, context);
    QDateTime startWall, endWall;
    bool startAllDay = false, endAllDay = false;
    if (!parseStamp(startObj, zone, &startWall, &startAllDay)) {
        out.error = QStringLiteral("Google Calendar event %1 has an unreadable start time").arg(out.remoteId);
        return out;
    }
    if (!parseStamp(endObj, zone, &endWall, &endAllDay)) {
        endWall = startAllDay ? startWall.addDays(1) : startWall.addSecs(3600);
        endAllDay = startAllDay;
    }
    const bool allDay = startAllDay;
    if (allDay && endWall.date() <= startWall.date()) {
        endWall = startWall.addDays(1);
    } else if (!allDay && endWall <= startWall) {
        endWall = startWall.addSecs(1800);
    }

    QVariantMap f;
    f.insert(QStringLiteral("title"), str(event, "summary"));
    f.insert(QStringLiteral("startLocal"), localText(startWall, allDay));
    f.insert(QStringLiteral("endLocal"), localText(endWall, allDay));
    f.insert(QStringLiteral("zone"), zone);
    f.insert(QStringLiteral("allDay"), allDay);
    f.insert(QStringLiteral("description"), normalizedText(str(event, "description")));
    f.insert(QStringLiteral("location"), str(event, "location"));

    QVariant rule;
    QString rawRule;
    QSet<QString> exceptionSet;
    for (const QJsonValue &v : event.value(QLatin1String("recurrence")).toArray()) {
        const QString line = v.toString().trimmed();
        if (line.startsWith(QLatin1String("RRULE:"), Qt::CaseInsensitive)) {
            const QVariant parsed = parseRrule(line, zone);
            if (parsed.isValid()) {
                rule = parsed;
            } else {
                rawRule = line.mid(6);
            }
        } else if (line.startsWith(QLatin1String("EXDATE"), Qt::CaseInsensitive)) {
            parseExdateLine(line, zone, allDay, &exceptionSet);
        }
    }
    f.insert(QStringLiteral("recurrenceRule"), rule);
    f.insert(QStringLiteral("recurrenceRaw"), rawRule);

    QVariantMap remoteOccurrences;
    QList<QVariantMap> overrideList;
    for (const QJsonObject &inst : instances) {
        const QString key = originalKey(inst, zone, allDay);
        const QString instId = str(inst, "id");
        if (key.isEmpty()) continue;
        if (!instId.isEmpty()) remoteOccurrences.insert(key, instId);
        if (str(inst, "status") == QLatin1String("cancelled")) {
            exceptionSet.insert(key);
            continue;
        }
        QDateTime instStart, instEnd;
        bool instStartAllDay = false, instEndAllDay = false;
        if (!parseStamp(inst.value(QLatin1String("start")).toObject(), zone, &instStart, &instStartAllDay)) continue;
        if (!parseStamp(inst.value(QLatin1String("end")).toObject(), zone, &instEnd, &instEndAllDay)) {
            const qint64 span = startWall.secsTo(endWall);
            instEnd = instStartAllDay ? instStart.addDays(1) : instStart.addSecs(qMax<qint64>(60, span));
        }
        const QString instTitle = inst.contains(QLatin1String("summary")) ? str(inst, "summary") : QString();
        const QString instLoc = inst.contains(QLatin1String("location")) ? str(inst, "location") : QString();
        const QString instDesc = inst.contains(QLatin1String("description"))
            ? normalizedText(str(inst, "description"))
            : QString();
        const QVariantMap ov = overrideEntry(f, key, instStart, instEnd, instTitle, instLoc, instDesc);
        if (!ov.isEmpty()) overrideList.append(ov);
    }

    QStringList exceptions = exceptionSet.values();
    std::sort(exceptions.begin(), exceptions.end());
    std::sort(overrideList.begin(), overrideList.end(), [](const QVariantMap &a, const QVariantMap &b) {
        return a.value(QStringLiteral("recurrenceId")).toString()
            < b.value(QStringLiteral("recurrenceId")).toString();
    });
    QVariantList overrides;
    for (const QVariantMap &ov : std::as_const(overrideList)) overrides.append(ov);
    f.insert(QStringLiteral("exceptions"), exceptions);
    f.insert(QStringLiteral("overrides"), overrides);
    f.insert(QStringLiteral("remoteOccurrences"), remoteOccurrences);
    f.insert(QStringLiteral("remoteUid"), str(event, "iCalUID"));

    const QJsonObject org = event.value(QLatin1String("organizer")).toObject();
    f.insert(QStringLiteral("organizer"), org.isEmpty()
                 ? QVariantMap()
                 : QVariantMap{{QStringLiteral("name"), str(org, "displayName")},
                               {QStringLiteral("email"), str(org, "email")}});

    QVariantList attendees;
    for (const QJsonValue &v : event.value(QLatin1String("attendees")).toArray()) {
        const QJsonObject a = v.toObject();
        const QString resp = str(a, "responseStatus");
        const QString mappedResp = resp == QLatin1String("needsAction") ? QStringLiteral("notResponded") : resp;
        const QString addr = str(a, "email");
        attendees.append(QVariantMap{
            {QStringLiteral("name"), str(a, "displayName")},
            {QStringLiteral("address"), addr},
            {QStringLiteral("email"), addr},
            {QStringLiteral("role"), a.value(QLatin1String("optional")).toBool() ? QStringLiteral("optional")
                                                                                 : QStringLiteral("required")},
            {QStringLiteral("response"), mappedResp}});
    }
    f.insert(QStringLiteral("attendees"), attendees);

    const QString joinUrl = onlineMeetingUrlOf(event);
    f.insert(QStringLiteral("isOnlineMeeting"), !joinUrl.isEmpty());
    f.insert(QStringLiteral("onlineMeetingUrl"), joinUrl);
    f.insert(QStringLiteral("readOnly"), context.readOnly || event.value(QLatin1String("locked")).toBool());

    out.fields = f;
    out.ok = true;
    return out;
}

bool eventBody(const QVariantMap &record, const SeriesChanges &changes, bool create, QJsonObject *body, QString *error)
{
    EventTimes times;
    if (!eventTimes(record, &times, error)) return false;

    if (create || changes.title) body->insert(QStringLiteral("summary"), field(record, "title"));
    if (create || changes.description) body->insert(QStringLiteral("description"), field(record, "description"));
    if (create || changes.location) body->insert(QStringLiteral("location"), field(record, "location"));
    if (create || changes.times) {
        body->insert(QStringLiteral("start"), dateTimeJson(times.start, times.allDay, times.zone));
        body->insert(QStringLiteral("end"), dateTimeJson(times.end, times.allDay, times.zone));
    }

    if (create || changes.recurrence) {
        const QVariantMap rule = record.value(QStringLiteral("recurrenceRule")).toMap();
        const QString raw = field(record, "recurrenceRaw").trimmed();
        if (!rule.value(QStringLiteral("frequency")).toString().isEmpty()) {
            body->insert(QStringLiteral("recurrence"),
                         QJsonArray{formatRrule(rule, times.zone, times.allDay)});
        } else if (!raw.isEmpty()) {
            const QString line = raw.startsWith(QLatin1String("RRULE:"), Qt::CaseInsensitive)
                ? raw
                : QStringLiteral("RRULE:") + raw;
            body->insert(QStringLiteral("recurrence"), QJsonArray{line});
        } else if (!create) {
            body->insert(QStringLiteral("recurrence"), QJsonArray{});
        }
    }

    if (create) {
        const QVariantList attendeeList = record.value(QStringLiteral("attendees")).toList();
        if (!attendeeList.isEmpty()) {
            QJsonArray attendees;
            for (const QVariant &v : attendeeList) {
                const QVariantMap m = v.toMap();
                QString email = m.value(QStringLiteral("address")).toString().trimmed();
                if (email.isEmpty()) email = m.value(QStringLiteral("email")).toString().trimmed();
                if (email.isEmpty()) continue;
                QJsonObject a{{QStringLiteral("email"), email}};
                const QString name = m.value(QStringLiteral("name")).toString().trimmed();
                if (!name.isEmpty()) a.insert(QStringLiteral("displayName"), name);
                if (m.value(QStringLiteral("role")).toString() == QLatin1String("optional")) {
                    a.insert(QStringLiteral("optional"), true);
                }
                attendees.append(a);
            }
            if (!attendees.isEmpty()) body->insert(QStringLiteral("attendees"), attendees);
        }
    }
    return true;
}

bool occurrenceBody(const QVariantMap &masterRecord, const QString &key, const QVariantMap &override,
                    QJsonObject *body, QString *error)
{
    EventTimes times;
    if (!occurrenceTimes(masterRecord, key, override, &times, error)) return false;
    body->insert(QStringLiteral("status"), QStringLiteral("confirmed"));
    body->insert(QStringLiteral("start"), dateTimeJson(times.start, times.allDay, times.zone));
    body->insert(QStringLiteral("end"), dateTimeJson(times.end, times.allDay, times.zone));
    body->insert(QStringLiteral("summary"),
                 override.contains(QStringLiteral("title")) ? override.value(QStringLiteral("title")).toString()
                                                            : field(masterRecord, "title"));
    body->insert(QStringLiteral("location"),
                 override.contains(QStringLiteral("location")) ? override.value(QStringLiteral("location")).toString()
                                                               : field(masterRecord, "location"));
    body->insert(QStringLiteral("description"),
                 override.contains(QStringLiteral("description"))
                     ? override.value(QStringLiteral("description")).toString()
                     : field(masterRecord, "description"));
    return true;
}

QVariantMap mapCalendarListItem(const QJsonObject &item)
{
    const bool isDefault = item.value(QLatin1String("primary")).toBool();
    const QString rawId = str(item, "id");
    const QString id = isDefault ? QStringLiteral("primary") : rawId;
    QString name = str(item, "summaryOverride").trimmed();
    if (name.isEmpty()) name = str(item, "summary").trimmed();
    if (name.isEmpty()) name = rawId;
    const QString accessRole = str(item, "accessRole");
    const bool readOnly = accessRole != QLatin1String("owner") && accessRole != QLatin1String("writer");
    const bool selected = item.contains(QLatin1String("selected")) ? item.value(QLatin1String("selected")).toBool()
                                                                   : isDefault;
    return {{QStringLiteral("id"), id},
            {QStringLiteral("name"), name},
            {QStringLiteral("color"), normalizedColor(str(item, "backgroundColor"))},
            {QStringLiteral("readOnly"), readOnly},
            {QStringLiteral("isDefault"), isDefault},
            {QStringLiteral("selected"), selected}};
}

} // namespace QindaOffice::Mail::GoogleCalendar
