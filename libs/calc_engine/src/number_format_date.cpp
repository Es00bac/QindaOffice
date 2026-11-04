// SPDX-License-Identifier: GPL-3.0-or-later
// Dates and times through a date section (number_format_internal.h, M107,
// D-124). The time is rounded to the finest unit the format shows (a format
// without seconds rounds to the minute, as Excel's does) and may carry into
// the day; an AM/PM token makes the hours a 12-hour clock; [h], [mm] and [ss]
// count the whole elapsed time; month and day names follow the [$-LCID]
// locale tag (English by default, as the engine's other text).

#include "number_format_internal.h"

#include "functions/functions.h"

#include <cmath>

namespace QindaOffice::Calc::NumFmt {

namespace {

QString padded(qint64 value, int width)
{
    return QString::number(value).rightJustified(width, QLatin1Char('0'));
}

} // namespace

Rendered renderDate(const Section &s, double serial)
{
    Rendered r;
    if (!std::isfinite(serial) || serial < 0 || serial >= 2958466.0) {
        r.text = QStringLiteral("#####");
        return r;
    }
    // The finest unit the format shows decides the rounding.
    double resolution = 0; // seconds
    bool elapsed = false;
    for (const Token &t : s.tokens) {
        if (t.kind == Tok::Second || t.kind == Tok::ElapsedS) {
            resolution = s.subSecondDigits > 0 ? std::pow(10.0, -s.subSecondDigits) : 1.0;
        } else if ((t.kind == Tok::Minute || t.kind == Tok::ElapsedM) && (resolution == 0 || resolution > 60.0)) {
            resolution = 60.0;
        } else if ((t.kind == Tok::Hour || t.kind == Tok::ElapsedH) && resolution == 0) {
            resolution = 3600.0;
        }
        elapsed = elapsed || t.kind == Tok::ElapsedH || t.kind == Tok::ElapsedM || t.kind == Tok::ElapsedS;
    }
    double total = serial * 86400.0;
    if (resolution > 0) {
        total = std::floor(total / resolution + 0.5 + 1e-9) * resolution;
    } else {
        total = std::floor(serial) * 86400.0; // dates only: the time of day does not count
    }
    const double days = std::floor(total / 86400.0 + 1e-12);
    const double secs = total - days * 86400.0;
    const qint64 hour = qint64(std::floor(secs / 3600.0));
    const qint64 minute = qint64(std::floor(secs / 60.0)) % 60;
    const double wholeSecs = std::floor(secs + 1e-9);
    const qint64 second = qint64(wholeSecs) % 60;
    const double subSecond = secs - wholeSecs;
    const QDate date = dateFromSerial(days);
    const QLocale locale = s.locale.value_or(QLocale::c());
    const bool half = s.hasAmPm;
    for (const Token &t : s.tokens) {
        switch (t.kind) {
        case Tok::Literal: r.text += t.text; break;
        case Tok::Space: r.text += QLatin1Char(' '); break;
        case Tok::Fill:
            if (r.fillAt < 0) {
                r.fillAt = int(r.text.size());
                r.fillChar = t.text.isEmpty() ? QLatin1Char(' ') : t.text.at(0);
            }
            break;
        case Tok::Year: r.text += t.count == 2 ? padded(date.year() % 100, 2) : padded(date.year(), 4); break;
        case Tok::Month:
            if (t.count == 1) {
                r.text += QString::number(date.month());
            } else if (t.count == 2) {
                r.text += padded(date.month(), 2);
            } else if (t.count == 3) {
                r.text += locale.monthName(date.month(), QLocale::ShortFormat);
            } else if (t.count == 4) {
                r.text += locale.monthName(date.month(), QLocale::LongFormat);
            } else {
                r.text += locale.monthName(date.month(), QLocale::LongFormat).left(1);
            }
            break;
        case Tok::Day:
            if (t.count == 1) {
                r.text += QString::number(date.day());
            } else if (t.count == 2) {
                r.text += padded(date.day(), 2);
            } else if (t.count == 3) {
                r.text += locale.dayName(date.dayOfWeek(), QLocale::ShortFormat);
            } else {
                r.text += locale.dayName(date.dayOfWeek(), QLocale::LongFormat);
            }
            break;
        case Tok::Hour: {
            const qint64 h = half ? (hour % 12 == 0 ? 12 : hour % 12) : hour;
            r.text += t.count == 2 ? padded(h, 2) : QString::number(h);
            break;
        }
        case Tok::Minute: r.text += t.count == 2 ? padded(minute, 2) : QString::number(minute); break;
        case Tok::Second:
            r.text += t.count == 2 ? padded(second, 2) : QString::number(second);
            if (s.subSecondDigits > 0) {
                r.text += QLatin1Char('.') + padded(qint64(std::floor(subSecond * std::pow(10.0, s.subSecondDigits) + 1e-6)), s.subSecondDigits);
            }
            break;
        case Tok::AmPm: {
            const bool pm = hour >= 12;
            QString text = t.text == QLatin1String("A/P") ? (pm ? QStringLiteral("P") : QStringLiteral("A"))
                                                          : (pm ? QStringLiteral("PM") : QStringLiteral("AM"));
            if (t.text.at(0).isLower()) {
                text = text.toLower();
            }
            r.text += text;
            break;
        }
        case Tok::ElapsedH: r.text += padded(qint64(std::floor(total / 3600.0 + 1e-9)), t.count); break;
        case Tok::ElapsedM: r.text += padded(qint64(std::floor(total / 60.0 + 1e-9)), t.count); break;
        case Tok::ElapsedS: r.text += padded(qint64(std::floor(total + 1e-9)), t.count); break;
        default: break;
        }
    }
    Q_UNUSED(elapsed);
    return r;
}

} // namespace QindaOffice::Calc::NumFmt
