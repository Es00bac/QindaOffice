// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_numfmt.h"

#include <QDateTime>
#include <QLocale>
#include <QRegularExpression>

#include <cmath>

namespace QindaOffice::Chart {

namespace {

struct Pattern {
    QString prefix, suffix;
    int minInteger = 1;
    int decimals = 0;
    bool thousands = false;
    int percent = 0;
    bool scientific = false;
    int expDigits = 2;
    int scaleCommas = 0; // trailing commas divide by 1000 each
    bool date = false;
};

bool isDateCode(const QString &section)
{
    // d, m, y, h, s outside quotes and brackets make a date/time pattern.
    bool quoted = false;
    bool bracket = false;
    for (int i = 0; i < section.size(); ++i) {
        const QChar ch = section.at(i);
        if (ch == QLatin1Char('"')) {
            quoted = !quoted;
        } else if (ch == QLatin1Char('[')) {
            bracket = true;
        } else if (ch == QLatin1Char(']')) {
            bracket = false;
        } else if (ch == QLatin1Char('\\') || ch == QLatin1Char('_') || ch == QLatin1Char('*')) {
            ++i;
        } else if (!quoted && !bracket) {
            const QChar low = ch.toLower();
            if (low == QLatin1Char('d') || low == QLatin1Char('y') || low == QLatin1Char('h') || low == QLatin1Char('s')
                || (low == QLatin1Char('m'))) {
                // "m" could be a month; "0.0e+0"'s e is not in the list, so a
                // section with digit placeholders and only an "m" is a date
                // anyway in Excel's reading.
                return true;
            }
        }
    }
    return false;
}

Pattern parsePattern(const QString &section)
{
    Pattern p;
    bool quoted = false;
    bool seenDigit = false;
    bool afterDigits = false;
    bool decimalPoint = false;
    QString literal;
    int integerPlaceholders = 0;
    for (int i = 0; i < section.size(); ++i) {
        const QChar ch = section.at(i);
        if (quoted) {
            if (ch == QLatin1Char('"')) {
                quoted = false;
            } else {
                literal += ch;
            }
            continue;
        }
        if (ch == QLatin1Char('"')) {
            quoted = true;
        } else if (ch == QLatin1Char('\\') && i + 1 < section.size()) {
            literal += section.at(++i);
        } else if (ch == QLatin1Char('_') || ch == QLatin1Char('*')) {
            ++i; // padding and fill: not drawn
            if (ch == QLatin1Char('_')) {
                literal += QLatin1Char(' ');
            }
        } else if (ch == QLatin1Char('[')) {
            const int close = section.indexOf(QLatin1Char(']'), i);
            if (close < 0) {
                break;
            }
            const QString inside = section.mid(i + 1, close - i - 1);
            if (inside.startsWith(QLatin1Char('$'))) {
                literal += inside.mid(1, inside.indexOf(QLatin1Char('-')) > 0 ? inside.indexOf(QLatin1Char('-')) - 1 : -1);
            }
            i = close;
        } else if (ch == QLatin1Char('0') || ch == QLatin1Char('#') || ch == QLatin1Char('?')) {
            if (!seenDigit) {
                p.prefix = literal;
                literal.clear();
                seenDigit = true;
            } else if (afterDigits && !literal.isEmpty() && !decimalPoint) {
                // A literal between digit groups ("0 0"): kept as suffix text.
            }
            if (decimalPoint) {
                ++p.decimals;
            } else {
                ++integerPlaceholders;
                if (ch == QLatin1Char('0')) {
                    ++p.minInteger;
                }
            }
            afterDigits = true;
        } else if (ch == QLatin1Char('.') && seenDigit) {
            decimalPoint = true;
        } else if (ch == QLatin1Char(',')) {
            if (seenDigit && afterDigits && i + 1 < section.size()
                && (section.at(i + 1) == QLatin1Char('0') || section.at(i + 1) == QLatin1Char('#'))) {
                p.thousands = true;
            } else if (seenDigit) {
                ++p.scaleCommas;
            }
        } else if (ch == QLatin1Char('%')) {
            ++p.percent;
            literal += QLatin1Char('%');
        } else if ((ch == QLatin1Char('E') || ch == QLatin1Char('e')) && i + 1 < section.size()
                   && (section.at(i + 1) == QLatin1Char('+') || section.at(i + 1) == QLatin1Char('-')) && seenDigit) {
            p.scientific = true;
            int zeros = 0;
            for (int j = i + 2; j < section.size() && section.at(j) == QLatin1Char('0'); ++j) {
                ++zeros;
            }
            p.expDigits = qMax(1, zeros);
            i += 1 + zeros;
        } else {
            literal += ch;
        }
    }
    p.minInteger = qMax(0, p.minInteger - 1);
    (void)integerPlaceholders;
    if (!seenDigit) {
        p.prefix = literal;
    } else {
        p.suffix = literal;
    }
    return p;
}

QString applyPattern(double value, const Pattern &p, bool negativeSection)
{
    double v = negativeSection ? std::abs(value) : value;
    for (int i = 0; i < p.scaleCommas; ++i) {
        v /= 1000.0;
    }
    for (int i = 0; i < p.percent; ++i) {
        v *= 100.0;
    }
    QString body;
    if (p.scientific) {
        const int exponent = v == 0 ? 0 : int(std::floor(std::log10(std::abs(v))));
        const double mantissa = v / std::pow(10.0, exponent);
        body = QString::number(mantissa, 'f', p.decimals) + QLatin1Char('E') + (exponent < 0 ? QLatin1Char('-') : QLatin1Char('+'))
            + QString::number(std::abs(exponent)).rightJustified(p.expDigits, QLatin1Char('0'));
    } else {
        body = QString::number(std::abs(v), 'f', p.decimals);
        const int dot = body.indexOf(QLatin1Char('.'));
        QString integer = dot < 0 ? body : body.left(dot);
        const QString fraction = dot < 0 ? QString() : body.mid(dot);
        while (integer.size() < p.minInteger) {
            integer.prepend(QLatin1Char('0'));
        }
        if (p.minInteger == 0 && integer == u"0" && p.decimals > 0) {
            integer.clear(); // "#.00" shows .50
        }
        if (p.thousands) {
            QString grouped;
            const QChar sep = QLocale().groupSeparator().isEmpty() ? QLatin1Char(',') : QLocale().groupSeparator().at(0);
            for (int i = 0; i < integer.size(); ++i) {
                if (i > 0 && (integer.size() - i) % 3 == 0) {
                    grouped += sep;
                }
                grouped += integer.at(i);
            }
            integer = grouped;
        }
        body = integer + fraction;
        if (v < 0 && !negativeSection && body.contains(QRegularExpression(QStringLiteral("[1-9]")))) {
            body.prepend(QLatin1Char('-'));
        }
    }
    return p.prefix + body + p.suffix;
}

QString dateText(double serial, const QString &section, bool date1904)
{
    QDateTime when;
    if (!serialToDateTime(serial, date1904, &when)) {
        return generalFormat(serial);
    }
    QString out;
    const QLocale locale = QLocale::c();
    bool quoted = false;
    for (int i = 0; i < section.size();) {
        const QChar ch = section.at(i);
        if (quoted) {
            if (ch == QLatin1Char('"')) {
                quoted = false;
            } else {
                out += ch;
            }
            ++i;
            continue;
        }
        if (ch == QLatin1Char('"')) {
            quoted = true;
            ++i;
            continue;
        }
        if (ch == QLatin1Char('\\') && i + 1 < section.size()) {
            out += section.at(i + 1);
            i += 2;
            continue;
        }
        if (ch == QLatin1Char('[')) {
            i = section.indexOf(QLatin1Char(']'), i) + 1;
            if (i <= 0) {
                break;
            }
            continue;
        }
        const QChar low = ch.toLower();
        int run = 1;
        while (i + run < section.size() && section.at(i + run).toLower() == low) {
            ++run;
        }
        const QDate date = when.date();
        const QTime time = when.time();
        if (low == QLatin1Char('y')) {
            out += run <= 2 ? QString::number(date.year() % 100).rightJustified(2, QLatin1Char('0')) : QString::number(date.year());
        } else if (low == QLatin1Char('d')) {
            out += run == 1 ? QString::number(date.day())
                : run == 2  ? QString::number(date.day()).rightJustified(2, QLatin1Char('0'))
                : run == 3  ? locale.dayName(date.dayOfWeek(), QLocale::ShortFormat)
                            : locale.dayName(date.dayOfWeek(), QLocale::LongFormat);
        } else if (low == QLatin1Char('m')) {
            // Minutes after an hour, before seconds; otherwise a month.
            const QString before = out.trimmed();
            const bool minute = before.endsWith(QLatin1Char(':')) || section.mid(i + run).startsWith(QLatin1Char(':'));
            if (minute) {
                out += run == 1 ? QString::number(time.minute()) : QString::number(time.minute()).rightJustified(2, QLatin1Char('0'));
            } else {
                out += run == 1 ? QString::number(date.month())
                    : run == 2  ? QString::number(date.month()).rightJustified(2, QLatin1Char('0'))
                    : run == 3  ? locale.monthName(date.month(), QLocale::ShortFormat)
                    : run == 5  ? locale.monthName(date.month(), QLocale::LongFormat).left(1)
                                : locale.monthName(date.month(), QLocale::LongFormat);
            }
        } else if (low == QLatin1Char('h')) {
            const bool twelve = section.contains(QLatin1String("AM/PM"), Qt::CaseInsensitive);
            const int hour = twelve ? (time.hour() % 12 == 0 ? 12 : time.hour() % 12) : time.hour();
            out += run == 1 ? QString::number(hour) : QString::number(hour).rightJustified(2, QLatin1Char('0'));
        } else if (low == QLatin1Char('s')) {
            out += run == 1 ? QString::number(time.second()) : QString::number(time.second()).rightJustified(2, QLatin1Char('0'));
        } else if (low == QLatin1Char('a') && section.mid(i).startsWith(QLatin1String("AM/PM"), Qt::CaseInsensitive)) {
            out += time.hour() < 12 ? QStringLiteral("AM") : QStringLiteral("PM");
            run = 5;
        } else {
            out += ch;
            run = 1;
        }
        i += run;
    }
    return out;
}

} // namespace

bool serialToDateTime(double serial, bool date1904, QDateTime *out)
{
    if (!std::isfinite(serial) || serial < 0 || serial > 2958465) {
        return false;
    }
    // The 1900 system counts a phantom 29 Feb 1900: serial 61 is 1 Mar 1900.
    const QDate epoch = date1904 ? QDate(1904, 1, 1) : QDate(1899, 12, 30);
    const double whole = std::floor(serial);
    const QDate date = epoch.addDays(qint64(whole));
    const int seconds = int(std::lround((serial - whole) * 86400.0));
    *out = QDateTime(date, QTime(0, 0).addSecs(seconds % 86400));
    return date.isValid();
}

QString generalFormat(double value)
{
    if (!std::isfinite(value)) {
        return QStringLiteral("#N/A");
    }
    if (value == 0) {
        return QStringLiteral("0");
    }
    const double magnitude = std::abs(value);
    if (magnitude >= 1e11 || magnitude < 1e-4) {
        QString text = QString::number(value, 'E', 5);
        // 1.23457E+11 → 1.23457E+11 (Excel's exponent has at least two digits)
        return text;
    }
    QString text = QString::number(value, 'g', 10);
    if (text.contains(QLatin1Char('e'))) {
        text = QString::number(value, 'f', 6);
        while (text.endsWith(QLatin1Char('0'))) {
            text.chop(1);
        }
        if (text.endsWith(QLatin1Char('.'))) {
            text.chop(1);
        }
    }
    return text;
}

QString basicFormat(double value, const QString &formatCode)
{
    if (formatCode.isEmpty() || formatCode.compare(QLatin1String("General"), Qt::CaseInsensitive) == 0) {
        return generalFormat(value);
    }
    if (!std::isfinite(value)) {
        return QStringLiteral("#N/A");
    }
    // Sections: positive;negative;zero;text. Colour tokens are dropped.
    QStringList sections;
    {
        QString current;
        bool quoted = false;
        for (const QChar ch : formatCode) {
            if (ch == QLatin1Char('"')) {
                quoted = !quoted;
            }
            if (ch == QLatin1Char(';') && !quoted) {
                sections.append(current);
                current.clear();
            } else {
                current += ch;
            }
        }
        sections.append(current);
    }
    QString section = sections.first();
    bool negativeSection = false;
    if (value < 0 && sections.size() > 1) {
        section = sections.at(1);
        negativeSection = true;
    } else if (value == 0 && sections.size() > 2) {
        section = sections.at(2);
    }
    if (section.compare(QLatin1String("General"), Qt::CaseInsensitive) == 0) {
        return generalFormat(value);
    }
    if (isDateCode(section)) {
        return dateText(value, section, false);
    }
    const Pattern p = parsePattern(section);
    return applyPattern(value, p, negativeSection);
}

} // namespace QindaOffice::Chart
