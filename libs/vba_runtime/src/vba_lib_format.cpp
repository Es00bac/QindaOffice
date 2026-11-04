// SPDX-License-Identifier: GPL-3.0-or-later
// VBA's Format, FormatNumber, FormatCurrency, FormatPercent and
// FormatDateTime (vba_builtins.h), on an en-US system: the named formats
// (General Number, Currency, Fixed, Standard, Percent, Scientific,
// Yes/No, True/False, On/Off, the date and time names), number sections
// (positive;negative;zero;null) with 0 # . , % E+ and literals, date and
// time codes (d … dddddd, w, ww, m … mmmm, q, y, yy, yyyy, h, hh, n, nn,
// s, ss, ttttt, AM/PM, A/P, AMPM, c) and the string codes @ & < >.
// Numbers round half away from zero, as Format does.

#include "vba_builtins.h"

#include "vba_date.h"
#include "vba_interpreter.h"

#include <QLocale>
#include <QRegularExpression>

#include <cmath>

namespace QindaOffice::Vba {
namespace {

const QLocale &english()
{
    static const QLocale locale(QLocale::English, QLocale::UnitedStates);
    return locale;
}

double roundAway(double v, int decimals)
{
    return decimalRound(v, decimals, false);
}

QString grouped(const QString &digits)
{
    QString out;
    for (qsizetype i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0) out += QLatin1Char(',');
        out += digits.at(i);
    }
    return out;
}

// Fixed notation with `decimals` places, grouped when asked.
QString fixed(double v, int decimals, bool group)
{
    const QString text = QString::number(std::fabs(roundAway(v, decimals)), 'f', decimals);
    const qsizetype dot = text.indexOf(QLatin1Char('.'));
    QString whole = dot < 0 ? text : text.left(dot);
    const QString frac = dot < 0 ? QString() : text.mid(dot);
    if (group) whole = grouped(whole);
    return whole + frac;
}

bool dateLetter(QChar c)
{
    return QStringLiteral("dDwWmMqQyYhHnNsStTcC").contains(c);
}

// Splits on ';' outside quotes and escapes.
QStringList sections(const QString &format)
{
    QStringList out;
    QString current;
    bool quoted = false;
    for (qsizetype i = 0; i < format.size(); ++i) {
        const QChar c = format.at(i);
        if (c == QLatin1Char('"')) quoted = !quoted;
        if (!quoted && c == QLatin1Char('\\') && i + 1 < format.size()) {
            current += c;
            current += format.at(++i);
            continue;
        }
        if (!quoted && c == QLatin1Char(';')) {
            out.append(current);
            current.clear();
            continue;
        }
        current += c;
    }
    out.append(current);
    return out;
}

QString formatNumberSection(double v, const QString &pattern)
{
    // Tokens: digit placeholders, the decimal point, literals.
    QString integerPattern;
    QString decimalPattern;
    QString exponent;
    bool afterDot = false;
    bool percent = false;
    bool group = false;
    QString prefix;
    QString suffix;
    bool seenDigit = false;
    // The last whole-number digit placeholder: literals before it and after
    // the first one sit among the digits ("(###) ###-####").
    qsizetype lastDigit = -1;
    {
        bool quoted = false;
        for (qsizetype k = 0; k < pattern.size(); ++k) {
            const QChar c = pattern.at(k);
            if (c == QLatin1Char('"')) quoted = !quoted;
            if (quoted) continue;
            if (c == QLatin1Char('\\')) { ++k; continue; }
            if (c == QLatin1Char('.') || c == QLatin1Char('E') || c == QLatin1Char('e')) break;
            if (c == QLatin1Char('0') || c == QLatin1Char('#')) lastDigit = k;
        }
    }
    for (qsizetype i = 0; i < pattern.size(); ++i) {
        const QChar c = pattern.at(i);
        QString literal;
        if (c == QLatin1Char('"')) {
            const qsizetype close = pattern.indexOf(QLatin1Char('"'), i + 1);
            literal = pattern.mid(i + 1, (close < 0 ? pattern.size() : close) - i - 1);
            i = close < 0 ? pattern.size() : close;
        } else if (c == QLatin1Char('\\') && i + 1 < pattern.size()) {
            literal = pattern.at(++i);
        } else if (c == QLatin1Char('0') || c == QLatin1Char('#')) {
            seenDigit = true;
            (afterDot ? decimalPattern : integerPattern) += c;
            continue;
        } else if (c == QLatin1Char('.')) {
            afterDot = true;
            continue;
        } else if (c == QLatin1Char(',')) {
            if (seenDigit && !afterDot) group = true;
            continue;
        } else if (c == QLatin1Char('%')) {
            percent = true;
            literal = QStringLiteral("%");
        } else if ((c == QLatin1Char('E') || c == QLatin1Char('e')) && i + 1 < pattern.size()
                   && (pattern.at(i + 1) == QLatin1Char('+') || pattern.at(i + 1) == QLatin1Char('-'))) {
            exponent = pattern.mid(i, 2);
            i += 2;
            while (i < pattern.size() && (pattern.at(i) == QLatin1Char('0') || pattern.at(i) == QLatin1Char('#'))) exponent += pattern.at(i++);
            --i;
            continue;
        } else {
            literal = c;
        }
        if (seenDigit && !integerPattern.isEmpty() && !afterDot && decimalPattern.isEmpty() && i < lastDigit) {
            integerPattern += QLatin1Char('\x01') + literal; // a literal among the digits (phone numbers)
            continue;
        }
        (seenDigit ? suffix : prefix) += literal;
    }
    if (percent) v *= 100;
    const int decimals = int(decimalPattern.size());
    const int required = int(decimalPattern.count(QLatin1Char('0')));
    QString body;
    if (!exponent.isEmpty()) {
        int e = v == 0 ? 0 : int(std::floor(std::log10(std::fabs(v))));
        const int wholeDigits = qMax(1, int(integerPattern.count(QLatin1Char('0')) + integerPattern.count(QLatin1Char('#'))));
        e -= wholeDigits - 1;
        double mantissa = v / std::pow(10.0, e);
        if (std::fabs(roundAway(mantissa, decimals)) >= std::pow(10.0, wholeDigits)) {
            ++e;
            mantissa /= 10;
        }
        body = fixed(mantissa, decimals, false);
        const int expDigits = qMax(1, int(exponent.size() - 2));
        const QString sign = e < 0 ? QStringLiteral("-") : exponent.at(1) == QLatin1Char('+') ? QStringLiteral("+") : QString();
        body += exponent.at(0) + sign + QStringLiteral("%1").arg(std::abs(e), expDigits, 10, QLatin1Char('0'));
    } else {
        QString text = QString::number(std::fabs(roundAway(v, decimals)), 'f', decimals);
        QString whole = text.section(QLatin1Char('.'), 0, 0);
        QString frac = decimals > 0 ? text.section(QLatin1Char('.'), 1) : QString();
        while (frac.size() > required && frac.endsWith(QLatin1Char('0'))) frac.chop(1);
        const int minWhole = int(integerPattern.count(QLatin1Char('0')));
        if (whole == QLatin1String("0") && minWhole == 0) whole.clear();
        while (whole.size() < minWhole) whole.prepend(QLatin1Char('0'));
        if (integerPattern.contains(QLatin1Char('\x01'))) {
            // Fill the placeholders right to left; extra digits go first.
            QString out;
            qsizetype d = whole.size() - 1;
            for (qsizetype i = integerPattern.size() - 1; i >= 0; --i) {
                const QChar p = integerPattern.at(i);
                if (p == QLatin1Char('0') || p == QLatin1Char('#')) {
                    if (d >= 0) out.prepend(whole.at(d--));
                    else if (p == QLatin1Char('0')) out.prepend(QLatin1Char('0'));
                } else if (p != QLatin1Char('\x01')) {
                    out.prepend(p);
                }
            }
            if (d >= 0) out.prepend(whole.left(d + 1));
            whole = out;
        } else if (group) {
            whole = grouped(whole);
        }
        body = whole + (frac.isEmpty() && !pattern.contains(QLatin1Char('.')) ? QString() : QLatin1Char('.') + frac);
        if (body.endsWith(QLatin1Char('.')) && required == 0 && decimals == 0) body.chop(1);
    }
    return prefix + body + suffix;
}

QString formatDate(double serial, const QString &format)
{
    const QDate d = dateOf(serial);
    const QTime t = timeOf(serial);
    const bool twelve = format.contains(QLatin1String("AM/PM"), Qt::CaseInsensitive) || format.contains(QLatin1String("A/P"), Qt::CaseInsensitive)
        || format.contains(QLatin1String("AMPM"), Qt::CaseInsensitive);
    QString out;
    bool lastWasHour = false;
    for (qsizetype i = 0; i < format.size();) {
        const QChar c = format.at(i);
        const QChar lower = c.toLower();
        qsizetype run = 1;
        while (i + run < format.size() && format.at(i + run).toLower() == lower) ++run;
        if (c == QLatin1Char('"')) {
            const qsizetype close = format.indexOf(QLatin1Char('"'), i + 1);
            out += format.mid(i + 1, (close < 0 ? format.size() : close) - i - 1);
            i = close < 0 ? format.size() : close + 1;
            continue;
        }
        if (c == QLatin1Char('\\') && i + 1 < format.size()) {
            out += format.at(i + 1);
            i += 2;
            continue;
        }
        if (format.mid(i, 5).compare(QLatin1String("AM/PM"), Qt::CaseInsensitive) == 0) {
            const QString ap = t.hour() < 12 ? QStringLiteral("AM") : QStringLiteral("PM");
            out += format.at(i).isLower() ? ap.toLower() : ap;
            i += 5;
            continue;
        }
        if (format.mid(i, 3).compare(QLatin1String("A/P"), Qt::CaseInsensitive) == 0) {
            const QString ap = t.hour() < 12 ? QStringLiteral("A") : QStringLiteral("P");
            out += format.at(i).isLower() ? ap.toLower() : ap;
            i += 3;
            continue;
        }
        if (format.mid(i, 4).compare(QLatin1String("AMPM"), Qt::CaseInsensitive) == 0) {
            out += t.hour() < 12 ? QStringLiteral("AM") : QStringLiteral("PM");
            i += 4;
            continue;
        }
        const int hour = twelve ? (t.hour() % 12 == 0 ? 12 : t.hour() % 12) : t.hour();
        const auto two = [](int v) { return QStringLiteral("%1").arg(v, 2, 10, QLatin1Char('0')); };
        bool hourToken = false;
        switch (lower.unicode()) {
        case 'c': out += dateText(serial); break;
        case 'd':
            if (run >= 6) out += english().toString(d, QStringLiteral("dddd, MMMM d, yyyy"));
            else if (run == 5) out += QStringLiteral("%1/%2/%3").arg(d.month()).arg(d.day()).arg(d.year());
            else if (run == 4) out += english().dayName(d.dayOfWeek(), QLocale::LongFormat);
            else if (run == 3) out += english().dayName(d.dayOfWeek(), QLocale::ShortFormat);
            else out += run == 2 ? two(d.day()) : QString::number(d.day());
            break;
        case 'w':
            if (run >= 2) out += QString::number((d.dayOfYear() + QDate(d.year(), 1, 1).dayOfWeek() % 7 - 1) / 7 + 1);
            else out += QString::number(d.dayOfWeek() % 7 + 1);
            break;
        case 'm':
            if (run <= 2 && (lastWasHour || format.mid(i + run).trimmed().startsWith(QLatin1Char(':')))) {
                out += run == 2 ? two(t.minute()) : QString::number(t.minute()); // minutes after an hour
            } else if (run >= 4) out += english().monthName(d.month(), QLocale::LongFormat);
            else if (run == 3) out += english().monthName(d.month(), QLocale::ShortFormat);
            else out += run == 2 ? two(d.month()) : QString::number(d.month());
            break;
        case 'q': out += QString::number((d.month() - 1) / 3 + 1); break;
        case 'y':
            if (run >= 3) out += QString::number(d.year());
            else if (run == 2) out += two(d.year() % 100);
            else out += QString::number(d.dayOfYear());
            break;
        case 'h': out += run >= 2 ? two(hour) : QString::number(hour); hourToken = true; break;
        case 'n': out += run >= 2 ? two(t.minute()) : QString::number(t.minute()); break;
        case 's': out += run >= 2 ? two(t.second()) : QString::number(t.second()); break;
        case 't':
            if (run >= 5) {
                out += QStringLiteral("%1:%2:%3 %4").arg(t.hour() % 12 == 0 ? 12 : t.hour() % 12).arg(two(t.minute()), two(t.second()),
                                                          t.hour() < 12 ? QStringLiteral("AM") : QStringLiteral("PM"));
                break;
            }
            out += format.mid(i, run);
            break;
        default:
            out += format.mid(i, run);
            if (lower == QLatin1Char(':') || lower == QLatin1Char(' ')) {
                i += run;
                continue; // keep "h:mm" reading as minutes
            }
            break;
        }
        lastWasHour = hourToken;
        i += run;
    }
    return out;
}

QString formatString(const QString &text, const QString &format)
{
    if (format == QLatin1String(">")) return text.toUpper();
    if (format == QLatin1String("<")) return text.toLower();
    QString f = format;
    QString s = text;
    if (f.startsWith(QLatin1Char('>'))) { s = s.toUpper(); f = f.mid(1); }
    else if (f.startsWith(QLatin1Char('<'))) { s = s.toLower(); f = f.mid(1); }
    const bool leftToRight = f.startsWith(QLatin1Char('!'));
    if (leftToRight) f = f.mid(1);
    // @ is a character or a space, & a character or nothing; filled from
    // the right unless the format starts with !.
    QString out;
    qsizetype k = leftToRight ? 0 : s.size() - 1;
    const auto take = [&]() -> QString {
        if (leftToRight ? k >= s.size() : k < 0) return {};
        return QString(s.at(leftToRight ? k++ : k--));
    };
    QString built;
    if (leftToRight) {
        for (const QChar c : std::as_const(f)) {
            if (c == QLatin1Char('@')) { const QString ch = take(); built += ch.isEmpty() ? QStringLiteral(" ") : ch; }
            else if (c == QLatin1Char('&')) built += take();
            else built += c;
        }
        return built + s.mid(k);
    }
    for (qsizetype i = f.size() - 1; i >= 0; --i) {
        const QChar c = f.at(i);
        if (c == QLatin1Char('@')) { const QString ch = take(); built.prepend(ch.isEmpty() ? QStringLiteral(" ") : ch); }
        else if (c == QLatin1Char('&')) built.prepend(take());
        else built.prepend(c);
    }
    return (k >= 0 ? s.left(k + 1) : QString()) + built;
}

QString named(const Value &value, const QString &format, bool *handled)
{
    *handled = true;
    const QString f = format.toLower();
    if (f == QLatin1String("general number")) return value.isNumeric() ? QString::number(value.toDouble(), 'g', 15) : value.toString();
    if (f == QLatin1String("currency")) { const double v = value.toDouble(); return (v < 0 ? QStringLiteral("($") : QStringLiteral("$")) + fixed(v, 2, true) + (v < 0 ? QStringLiteral(")") : QString()); }
    if (f == QLatin1String("fixed")) { const double v = value.toDouble(); return (v < 0 ? QStringLiteral("-") : QString()) + fixed(v, 2, false); }
    if (f == QLatin1String("standard")) { const double v = value.toDouble(); return (v < 0 ? QStringLiteral("-") : QString()) + fixed(v, 2, true); }
    if (f == QLatin1String("percent")) { const double v = value.toDouble() * 100; return (v < 0 ? QStringLiteral("-") : QString()) + fixed(v, 2, false) + QLatin1Char('%'); }
    if (f == QLatin1String("scientific")) return formatNumberSection(value.toDouble(), QStringLiteral("0.00E+00"));
    if (f == QLatin1String("yes/no")) return value.toDouble() != 0 ? QStringLiteral("Yes") : QStringLiteral("No");
    if (f == QLatin1String("true/false")) return value.toDouble() != 0 ? QStringLiteral("True") : QStringLiteral("False");
    if (f == QLatin1String("on/off")) return value.toDouble() != 0 ? QStringLiteral("On") : QStringLiteral("Off");
    if (f == QLatin1String("general date")) return dateText(value.toDate());
    if (f == QLatin1String("long date")) return formatDate(value.toDate(), QStringLiteral("dddddd"));
    if (f == QLatin1String("medium date")) return formatDate(value.toDate(), QStringLiteral("dd-mmm-yy"));
    if (f == QLatin1String("short date")) return formatDate(value.toDate(), QStringLiteral("ddddd"));
    if (f == QLatin1String("long time")) return formatDate(value.toDate(), QStringLiteral("ttttt"));
    if (f == QLatin1String("medium time")) return formatDate(value.toDate(), QStringLiteral("hh:nn AMPM"));
    if (f == QLatin1String("short time")) return formatDate(value.toDate(), QStringLiteral("hh:nn"));
    *handled = false;
    return {};
}

} // namespace

QString formatValue(const Value &value, const QString &format)
{
    if (value.isNull()) {
        const QStringList parts = sections(format);
        return parts.size() >= 4 ? formatNumberSection(0, parts.at(3)).remove(QLatin1Char('0')) : QString();
    }
    if (format.isEmpty()) return value.isEmpty() ? QString() : value.toString();
    bool handled = false;
    const QString namedText = named(value, format, &handled);
    if (handled) return namedText;
    const bool hasDigits = format.contains(QLatin1Char('0')) || format.contains(QLatin1Char('#'));
    bool dateCodes = false;
    bool quoted = false;
    for (const QChar c : format) {
        if (c == QLatin1Char('"')) quoted = !quoted;
        if (!quoted && dateLetter(c)) dateCodes = true;
    }
    if (value.type() == VType::String && !value.isNumeric() && (format.contains(QLatin1Char('@')) || format.contains(QLatin1Char('&'))
        || format == QLatin1String(">") || format == QLatin1String("<") || format.startsWith(QLatin1Char('>')) || format.startsWith(QLatin1Char('<')))) {
        return formatString(value.rawString(), format);
    }
    if (dateCodes && !hasDigits) {
        double serial = 0;
        if (value.type() == VType::String) {
            const auto d = parseDate(value.rawString());
            if (!d) return value.rawString();
            serial = *d;
        } else {
            serial = value.toDouble();
        }
        return formatDate(serial, format);
    }
    if (value.type() == VType::String && !parseNumber(value.rawString())) return value.rawString();
    const double v = value.toDouble();
    const QStringList parts = sections(format);
    if (v < 0 && parts.size() >= 2 && !parts.at(1).isEmpty()) return formatNumberSection(-v, parts.at(1));
    if (v == 0 && parts.size() >= 3 && !parts.at(2).isEmpty()) return formatNumberSection(0, parts.at(2));
    const QString text = formatNumberSection(v, parts.at(0));
    const bool showsDigits = text.contains(QRegularExpression(QStringLiteral("[1-9]")));
    return v < 0 && showsDigits ? QLatin1Char('-') + text : text;
}

void registerFormatBuiltins(QHash<QString, Builtin> &t)
{
    t.insert(QStringLiteral("FORMAT"), {[](Interpreter &vm, const Args &a) {
        const ArgList p(a, {QStringLiteral("EXPRESSION"), QStringLiteral("FORMAT"), QStringLiteral("FIRSTDAYOFWEEK"),
                            QStringLiteral("FIRSTWEEKOFYEAR")});
        return Value::string(formatValue(vm.scalar(p.at(0)), p.has(1) ? vm.scalar(p.at(1)).toString() : QString()));
    }, 1, 4});
    const auto numberFormat = [](int kind) {
        return [kind](Interpreter &vm, const Args &a) {
            const ArgList p(a, {QStringLiteral("EXPRESSION"), QStringLiteral("NUMDIGITSAFTERDECIMAL"),
                                QStringLiteral("INCLUDELEADINGDIGIT"), QStringLiteral("USEPARENSFORNEGATIVENUMBERS"),
                                QStringLiteral("GROUPDIGITS")});
            double v = vm.scalar(p.at(0)).toDouble();
            if (kind == 2) v *= 100;
            const qint64 digits = p.has(1) ? vm.scalar(p.at(1)).toLong() : -1;
            const int decimals = digits < 0 ? 2 : int(digits);
            const bool leading = !p.has(2) || vm.scalar(p.at(2)).toLong() != 0;
            const bool parens = p.has(3) ? vm.scalar(p.at(3)).toLong() == -1 : kind == 1;
            const bool group = !p.has(4) || vm.scalar(p.at(4)).toLong() != 0;
            QString body = fixed(v, decimals, group);
            if (!leading && body.startsWith(QLatin1String("0."))) body = body.mid(1);
            if (kind == 1) body.prepend(QLatin1Char('$'));
            if (kind == 2) body += QLatin1Char('%');
            if (roundAway(v, decimals) < 0) body = parens ? QLatin1Char('(') + body + QLatin1Char(')') : QLatin1Char('-') + body;
            return Value::string(body);
        };
    };
    t.insert(QStringLiteral("FORMATNUMBER"), {numberFormat(0), 1, 5});
    t.insert(QStringLiteral("FORMATCURRENCY"), {numberFormat(1), 1, 5});
    t.insert(QStringLiteral("FORMATPERCENT"), {numberFormat(2), 1, 5});
    t.insert(QStringLiteral("FORMATDATETIME"), {[](Interpreter &vm, const Args &a) {
        const double serial = vm.scalar(a.at(0).value).toDate();
        const qint64 kind = a.size() > 1 && !a.at(1).missing ? vm.scalar(a.at(1).value).toLong() : 0;
        static const QStringList names = {QStringLiteral("General Date"), QStringLiteral("Long Date"), QStringLiteral("Short Date"),
                                          QStringLiteral("Long Time"), QStringLiteral("Short Time")};
        if (kind < 0 || kind > 4) raise(5);
        return Value::string(formatValue(Value::date(serial), names.at(kind)));
    }, 1, 2});
}

} // namespace QindaOffice::Vba
