// SPDX-License-Identifier: GPL-3.0-or-later
// VBA dates (vba_date.h).

#include "vba_date.h"

#include <QRegularExpression>
#include <QStringList>

#include <cmath>

namespace QindaOffice::Vba {
namespace {

const QDate kEpoch(1899, 12, 30);

int monthFromName(const QString &name)
{
    static const QStringList months = {QStringLiteral("JAN"), QStringLiteral("FEB"), QStringLiteral("MAR"),
                                       QStringLiteral("APR"), QStringLiteral("MAY"), QStringLiteral("JUN"),
                                       QStringLiteral("JUL"), QStringLiteral("AUG"), QStringLiteral("SEP"),
                                       QStringLiteral("OCT"), QStringLiteral("NOV"), QStringLiteral("DEC")};
    const QString upper = name.left(3).toUpper();
    if (name.size() < 3) return 0;
    return int(months.indexOf(upper)) + 1;
}

// A two-digit year as VBA reads it: 00–29 → 2000s, 30–99 → 1900s.
int fullYear(int year, int digits)
{
    if (digits <= 2) return year < 30 ? 2000 + year : 1900 + year;
    return year;
}

std::optional<double> timeFraction(const QString &text)
{
    static const QRegularExpression time(
        QStringLiteral("^(\\d{1,2})(?::(\\d{1,2}))?(?::(\\d{1,2}))?\\s*([AaPp][Mm]?)?$"));
    const QRegularExpressionMatch m = time.match(text.trimmed());
    if (!m.hasMatch() || (m.captured(2).isEmpty() && m.captured(4).isEmpty())) return std::nullopt;
    int hour = m.captured(1).toInt();
    const int minute = m.captured(2).toInt();
    const int second = m.captured(3).toInt();
    const QString ampm = m.captured(4).toUpper();
    if (!ampm.isEmpty()) {
        if (hour < 1 || hour > 12) return std::nullopt;
        if (ampm.startsWith(QLatin1Char('P')) && hour != 12) hour += 12;
        if (ampm.startsWith(QLatin1Char('A')) && hour == 12) hour = 0;
    }
    if (hour > 23 || minute > 59 || second > 59) return std::nullopt;
    return (hour * 3600 + minute * 60 + second) / 86400.0;
}

std::optional<double> dateOnly(const QString &text)
{
    const QString t = text.trimmed();
    static const QRegularExpression iso(QStringLiteral("^(\\d{4})-(\\d{1,2})-(\\d{1,2})$"));
    static const QRegularExpression us(QStringLiteral("^(\\d{1,2})[/.-](\\d{1,2})(?:[/.-](\\d{2,4}))?$"));
    static const QRegularExpression dmy(QStringLiteral("^(\\d{1,2})[ -]([A-Za-z]{3,9})\\.?[ -,]*(\\d{2,4})?$"));
    static const QRegularExpression mdy(QStringLiteral("^([A-Za-z]{3,9})\\.? (\\d{1,2}),? *(\\d{2,4})?$"));
    QDate date;
    if (const auto m = iso.match(t); m.hasMatch()) {
        date = QDate(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
    } else if (const auto m = us.match(t); m.hasMatch()) {
        const int year = m.captured(3).isEmpty() ? QDate::currentDate().year()
                                                 : fullYear(m.captured(3).toInt(), int(m.captured(3).size()));
        date = QDate(year, m.captured(1).toInt(), m.captured(2).toInt());
        if (!date.isValid()) date = QDate(year, m.captured(2).toInt(), m.captured(1).toInt()); // day first
    } else if (const auto m = dmy.match(t); m.hasMatch() && monthFromName(m.captured(2)) > 0) {
        const int year = m.captured(3).isEmpty() ? QDate::currentDate().year()
                                                 : fullYear(m.captured(3).toInt(), int(m.captured(3).size()));
        date = QDate(year, monthFromName(m.captured(2)), m.captured(1).toInt());
    } else if (const auto m = mdy.match(t); m.hasMatch() && monthFromName(m.captured(1)) > 0) {
        const int year = m.captured(3).isEmpty() ? QDate::currentDate().year()
                                                 : fullYear(m.captured(3).toInt(), int(m.captured(3).size()));
        date = QDate(year, monthFromName(m.captured(1)), m.captured(2).toInt());
    }
    if (!date.isValid()) return std::nullopt;
    return serialOf(date);
}

} // namespace

double serialOf(const QDate &date, const QTime &time)
{
    const double day = double(kEpoch.daysTo(date));
    const double fraction = time.isValid() ? time.msecsSinceStartOfDay() / 86400000.0 : 0.0;
    // OLE dates before the epoch keep a positive time part: -1.25 is
    // 1899-12-29 06:00.
    return day >= 0 ? day + fraction : day - fraction;
}

QDate dateOf(double serial)
{
    return kEpoch.addDays(qint64(std::trunc(serial)));
}

QTime timeOf(double serial)
{
    const double fraction = std::fabs(serial - std::trunc(serial));
    const int seconds = int(std::llround(fraction * 86400.0));
    if (seconds >= 86400) return QTime(23, 59, 59);
    return QTime(0, 0).addSecs(seconds);
}

QString dateText(double serial)
{
    // A fraction that rounds to the next day is that day at midnight.
    double whole = std::trunc(serial);
    QTime time = timeOf(serial);
    if (std::llround(std::fabs(serial - whole) * 86400.0) >= 86400) {
        whole += serial >= 0 ? 1 : -1;
        time = QTime(0, 0);
    }
    const QDate date = kEpoch.addDays(qint64(whole));
    const QString dateString = QStringLiteral("%1/%2/%3").arg(date.month()).arg(date.day()).arg(date.year());
    const int hour12 = time.hour() % 12 == 0 ? 12 : time.hour() % 12;
    const QString timeString = QStringLiteral("%1:%2:%3 %4")
                                   .arg(hour12)
                                   .arg(time.minute(), 2, 10, QLatin1Char('0'))
                                   .arg(time.second(), 2, 10, QLatin1Char('0'))
                                   .arg(time.hour() < 12 ? QStringLiteral("AM") : QStringLiteral("PM"));
    if (whole == 0 && time != QTime(0, 0)) return timeString;
    if (time == QTime(0, 0)) return dateString;
    return dateString + QLatin1Char(' ') + timeString;
}

std::optional<double> parseDate(const QString &text)
{
    const QString t = text.trimmed();
    if (t.isEmpty()) return std::nullopt;
    if (const auto d = dateOnly(t)) return d;
    if (const auto f = timeFraction(t)) return f;
    // A date and a time: split at the last space that leaves a time behind.
    for (qsizetype i = t.size() - 1; i > 0; --i) {
        if (t.at(i) != QLatin1Char(' ')) continue;
        const auto d = dateOnly(t.left(i));
        const auto f = timeFraction(t.mid(i + 1));
        if (d && f) return *d >= 0 ? *d + *f : *d - *f;
        // "3:15 PM" has a space inside the time itself.
        if (!d) continue;
    }
    return std::nullopt;
}

std::optional<double> dateSerial(qint64 year, qint64 month, qint64 day)
{
    if (year >= 0 && year < 30) year += 2000;
    else if (year >= 30 && year < 100) year += 1900;
    // Months beyond 1–12 move the year; days beyond the month move on.
    year += (month - 1) >= 0 ? (month - 1) / 12 : -((12 - month) / 12);
    month = ((month - 1) % 12 + 12) % 12 + 1;
    if (year < 100 || year > 9999) return std::nullopt;
    const QDate first(int(year), int(month), 1);
    return serialOf(first) + double(day - 1);
}

} // namespace QindaOffice::Vba
