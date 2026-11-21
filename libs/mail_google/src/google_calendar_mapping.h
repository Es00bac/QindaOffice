// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Mapping between Google Calendar REST v3 event/calendar JSON and QindaTK's
// LocalProductivityStore event records (same record contract as
// mail_exchange/exchange_common.h and QindaTK CalDavProvider).
//
// AGENT-CONTRACT:
// - Timed events carry start/end as RFC 3339 dateTime + IANA timeZone;
//   all-day events carry date ("yyyy-MM-dd", end exclusive, matching the store).
// - Recurring events carry Google's RFC 5545 "RRULE:..." strings. Rules inside
//   RecurrenceService's subset become `recurrenceRule`; any other RRULE stays
//   verbatim in `recurrenceRaw` (and can still round-trip cleanly on write).
// - Cancelled recurring instances (status == "cancelled" with recurringEventId)
//   and EXDATE lines become `exceptions`; modified instances become `overrides`.
//   `remoteOccurrences` maps each canonical original occurrence key to its
//   Google instance event id for surgical occurrence writes.

#include "calendar_sync.h"
#include "exchange_common.h"

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>

namespace QindaOffice::Mail::GoogleCalendar {

struct MapContext {
    QString calendarZone;           // calendar's IANA timeZone from the API
    QString defaultZone;            // fallback local IANA zone
    QStringList preferredZones;     // existing record zone, then defaultZone
    bool readOnly = false;
};

struct MappedEvent {
    bool ok = false;
    QString error;
    QString remoteId, version;
    QVariantMap fields;
};

// Normalizes a Google Calendar #rrggbb color (returns empty on invalid input).
QString normalizedColor(const QString &color);

// Parses a Google Calendar RRULE (with or without leading "RRULE:") into a
// RecurrenceService rule map, or returns an invalid QVariant when the rule
// uses RFC 5545 features outside RecurrenceService's subset.
QVariant parseRrule(const QString &rrule, const QString &zone);
// Formats a RecurrenceService rule map as "RRULE:..." for Google Calendar v3.
QString formatRrule(const QVariantMap &rule, const QString &zone, bool allDay);

// Canonical original occurrence key ("yyyy-MM-dd" or "yyyy-MM-ddTHH:mm:ss") of
// a Google Calendar recurring instance object.
QString originalKey(const QJsonObject &instance, const QString &masterZone, bool masterAllDay);

// Maps one Google Calendar v3 event (and any recurring instances belonging to
// it) into a LocalProductivityStore event field map.
MappedEvent mapEvent(const QJsonObject &event, const QList<QJsonObject> &instances, const MapContext &context);

// Builds a Google Calendar v3 event JSON body for POST (create = true) or
// PATCH (create = false, sending only changed fields per SeriesChanges).
bool eventBody(const QVariantMap &record, const SeriesChanges &changes, bool create, QJsonObject *body,
               QString *error);

// Builds a Google Calendar v3 JSON body for PATCHing one recurring instance.
// Pass an empty `override` map to restore the occurrence to its series defaults.
bool occurrenceBody(const QVariantMap &masterRecord, const QString &key, const QVariantMap &override,
                    QJsonObject *body, QString *error);

// Maps one Google Calendar v3 calendarList entry to
// {id, name, color, readOnly, isDefault, selected}.
// The primary calendar always uses id "primary" so its calendarId stays stable
// before and after calendar discovery.
QVariantMap mapCalendarListItem(const QJsonObject &item);

} // namespace QindaOffice::Mail::GoogleCalendar
