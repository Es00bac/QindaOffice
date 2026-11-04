// SPDX-License-Identifier: GPL-3.0-or-later
// Dates in AutoFilter (filter_dates.h, M108, D-125).

#include "filter_dates.h"

#include "functions/functions.h"

#include <QDateTime>
#include <QTime>

#include <cmath>

namespace QindaOffice::Calc {

bool isDateFormatCode(const QString &code)
{
    // Only the first section decides (a date format has the same letters in
    // every section it has); quoted text, escaped characters and [brackets]
    // never count, except the elapsed-time brackets [h], [m], [s].
    bool quoted = false;
    for (qsizetype i = 0; i < code.size(); ++i) {
        const QChar ch = code.at(i);
        if (quoted) {
            quoted = ch != QLatin1Char('"');
            continue;
        }
        switch (ch.unicode()) {
        case '"':
            quoted = true;
            break;
        case '\\':
        case '_':
        case '*':
            ++i; // the next character is literal / padding
            break;
        case ';':
            return false; // the first section held none
        case '[': {
            const qsizetype close = code.indexOf(QLatin1Char(']'), i);
            if (close < 0) {
                return false;
            }
            const QString inner = code.mid(i + 1, close - i - 1).toLower();
            if (inner == QLatin1String("h") || inner == QLatin1String("hh") || inner == QLatin1String("m")
                || inner == QLatin1String("mm") || inner == QLatin1String("s") || inner == QLatin1String("ss")) {
                return true;
            }
            i = close;
            break;
        }
        case 'y': case 'Y': case 'd': case 'D': case 'm': case 'M':
        case 'h': case 'H': case 's': case 'S':
            return true;
        case 'a': case 'A': {
            // AM/PM and A/P
            const QString rest = code.mid(i, 5).toUpper();
            if (rest.startsWith(QLatin1String("AM/PM")) || rest.startsWith(QLatin1String("A/P"))) {
                return true;
            }
            break;
        }
        default:
            break;
        }
    }
    return false;
}

bool isDatePeriodType(const QString &type)
{
    return !type.isEmpty() && type != QLatin1String("null") && type != QLatin1String("aboveAverage")
        && type != QLatin1String("belowAverage");
}

namespace {

QDate startOfWeek(const QDate &day)
{
    return day.addDays(-(day.dayOfWeek() % 7)); // Sunday = 0
}

} // namespace

std::optional<std::pair<QDate, QDate>> datePeriodDays(const QString &type, const QDate &today)
{
    const auto span = [](const QDate &first, const QDate &afterLast) {
        return std::optional<std::pair<QDate, QDate>>(std::pair{first, afterLast.addDays(-1)});
    };
    if (type == QLatin1String("today")) {
        return span(today, today.addDays(1));
    }
    if (type == QLatin1String("yesterday")) {
        return span(today.addDays(-1), today);
    }
    if (type == QLatin1String("tomorrow")) {
        return span(today.addDays(1), today.addDays(2));
    }
    if (type == QLatin1String("yearToDate")) {
        return span(QDate(today.year(), 1, 1), today.addDays(1));
    }
    int offset = 0;
    QString unit;
    for (const char *prefix : {"last", "this", "next"}) {
        if (type.startsWith(QLatin1String(prefix))) {
            offset = QLatin1String(prefix) == QLatin1String("last") ? -1 : QLatin1String(prefix) == QLatin1String("next") ? 1 : 0;
            unit = type.mid(int(qstrlen(prefix)));
        }
    }
    if (unit == QLatin1String("Week")) {
        const QDate start = startOfWeek(today).addDays(7 * offset);
        return span(start, start.addDays(7));
    }
    if (unit == QLatin1String("Month")) {
        const QDate start = QDate(today.year(), today.month(), 1).addMonths(offset);
        return span(start, start.addMonths(1));
    }
    if (unit == QLatin1String("Quarter")) {
        const QDate start = QDate(today.year(), (today.month() - 1) / 3 * 3 + 1, 1).addMonths(3 * offset);
        return span(start, start.addMonths(3));
    }
    if (unit == QLatin1String("Year")) {
        const QDate start = QDate(today.year() + offset, 1, 1);
        return span(start, start.addYears(1));
    }
    return std::nullopt;
}

bool datePeriodContains(const QString &type, const QDate &date, const QDate &today)
{
    if (!date.isValid()) {
        return false;
    }
    if (type.size() >= 2 && type.at(0) == QLatin1Char('Q') && type.at(1).isDigit()) {
        return (date.month() - 1) / 3 + 1 == type.mid(1).toInt();
    }
    if (type.size() >= 2 && type.at(0) == QLatin1Char('M') && type.at(1).isDigit()) {
        return date.month() == type.mid(1).toInt();
    }
    const auto days = datePeriodDays(type, today);
    return days.has_value() && date >= days->first && date <= days->second;
}

QDateTime dateTimeFromSerial(double serial)
{
    const double whole = std::floor(serial);
    const QDate date = dateFromSerial(whole);
    // Round to the millisecond: 0.6 of a day is 14:24:00, not 14:23:59.999.
    const qint64 millis = qint64(std::llround((serial - whole) * 86400000.0));
    return QDateTime(date, QTime(0, 0)).addMSecs(millis);
}

bool dateItemMatches(const FilterDateItem &item, double serial)
{
    if (!std::isfinite(serial)) {
        return false;
    }
    const QDateTime stamp = dateTimeFromSerial(serial);
    if (!stamp.isValid()) {
        return false;
    }
    const QDate date = stamp.date();
    const QTime time = stamp.time();
    using G = FilterDateItem::Grouping;
    if (date.year() != item.year) {
        return false;
    }
    if (item.grouping == G::Year) {
        return true;
    }
    if (date.month() != item.month) {
        return false;
    }
    if (item.grouping == G::Month) {
        return true;
    }
    if (date.day() != item.day) {
        return false;
    }
    if (item.grouping == G::Day) {
        return true;
    }
    if (time.hour() != item.hour) {
        return false;
    }
    if (item.grouping == G::Hour) {
        return true;
    }
    if (time.minute() != item.minute) {
        return false;
    }
    return item.grouping == G::Minute || time.second() == item.second;
}

FilterDateItem dateItemOf(double serial, FilterDateItem::Grouping grouping)
{
    const QDateTime stamp = dateTimeFromSerial(serial);
    FilterDateItem item;
    item.grouping = grouping;
    item.year = stamp.date().year();
    using G = FilterDateItem::Grouping;
    if (grouping != G::Year) {
        item.month = stamp.date().month();
    }
    if (grouping != G::Year && grouping != G::Month) {
        item.day = stamp.date().day();
    }
    if (grouping == G::Hour || grouping == G::Minute || grouping == G::Second) {
        item.hour = stamp.time().hour();
    }
    if (grouping == G::Minute || grouping == G::Second) {
        item.minute = stamp.time().minute();
    }
    if (grouping == G::Second) {
        item.second = stamp.time().second();
    }
    return item;
}

} // namespace QindaOffice::Calc
