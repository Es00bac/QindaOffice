// SPDX-License-Identifier: GPL-3.0-or-later
// The number format compiler (number_format_internal.h, M107, D-124): a
// section of a format code into tokens — digits, the point, commas, percent,
// exponents, fractions, literals, spacing and fill, colours, conditions,
// locale and currency tags, and the date and time letters — with the reasons
// Excel would refuse it. Rendering is lenient (an unknown letter shows as
// itself, as before M107); `Section::problem` is the strict reading the
// Format Cells dialog's Type field validates with.

#include "number_format_internal.h"

#include <QCoreApplication>

namespace QindaOffice::Calc::NumFmt {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("NumberFormat", text);
}

bool isPlaceholder(QChar c)
{
    return c == QLatin1Char('0') || c == QLatin1Char('#') || c == QLatin1Char('?');
}

bool isDigitToken(const Token &token)
{
    return token.kind == Tok::Digit0 || token.kind == Tok::DigitHash || token.kind == Tok::DigitQ;
}

constexpr Rgb hex(quint32 value)
{
    return Rgb{quint8((value >> 16) & 0xff), quint8((value >> 8) & 0xff), quint8(value & 0xff)};
}

// The locale a [$-LCID] tag names, for the month and day names; the ones
// Excel files carry most.
std::optional<QLocale> localeOf(quint32 lcid)
{
    switch (lcid & 0xFFFF) {
    case 0x0409: return QLocale(QLocale::English, QLocale::UnitedStates);
    case 0x0809: return QLocale(QLocale::English, QLocale::UnitedKingdom);
    case 0x0C09: return QLocale(QLocale::English, QLocale::Australia);
    case 0x1009: return QLocale(QLocale::English, QLocale::Canada);
    case 0x040C: return QLocale(QLocale::French, QLocale::France);
    case 0x0C0C: return QLocale(QLocale::French, QLocale::Canada);
    case 0x0407: return QLocale(QLocale::German, QLocale::Germany);
    case 0x0C07: return QLocale(QLocale::German, QLocale::Austria);
    case 0x040A:
    case 0x0C0A: return QLocale(QLocale::Spanish, QLocale::Spain);
    case 0x080A: return QLocale(QLocale::Spanish, QLocale::Mexico);
    case 0x0410: return QLocale(QLocale::Italian, QLocale::Italy);
    case 0x0416: return QLocale(QLocale::Portuguese, QLocale::Brazil);
    case 0x0816: return QLocale(QLocale::Portuguese, QLocale::Portugal);
    case 0x0413: return QLocale(QLocale::Dutch, QLocale::Netherlands);
    case 0x0419: return QLocale(QLocale::Russian, QLocale::Russia);
    case 0x0415: return QLocale(QLocale::Polish, QLocale::Poland);
    case 0x041D: return QLocale(QLocale::Swedish, QLocale::Sweden);
    case 0x0411: return QLocale(QLocale::Japanese, QLocale::Japan);
    case 0x0804: return QLocale(QLocale::Chinese, QLocale::China);
    case 0x0404: return QLocale(QLocale::Chinese, QLocale::Taiwan);
    case 0x0412: return QLocale(QLocale::Korean, QLocale::SouthKorea);
    default: return std::nullopt;
    }
}

} // namespace

bool Condition::matches(double value) const
{
    switch (op) {
    case Op::Lt: return value < operand;
    case Op::Le: return value <= operand;
    case Op::Gt: return value > operand;
    case Op::Ge: return value >= operand;
    case Op::Eq: return value == operand;
    case Op::Ne: return value != operand;
    }
    return false;
}

std::optional<Rgb> paletteColour(int n)
{
    // Excel's default palette, entries 8 … 63 (the ones [Color1] … [Color56] name).
    static const quint32 table[56] = {
        0x000000, 0xFFFFFF, 0xFF0000, 0x00FF00, 0x0000FF, 0xFFFF00, 0xFF00FF, 0x00FFFF, 0x800000, 0x008000, 0x000080, 0x808000,
        0x800080, 0x008080, 0xC0C0C0, 0x808080, 0x9999FF, 0x993366, 0xFFFFCC, 0xCCFFFF, 0x660066, 0xFF8080, 0x0066CC, 0xCCCCFF,
        0x000080, 0xFF00FF, 0xFFFF00, 0x00FFFF, 0x800080, 0x800000, 0x008080, 0x0000FF, 0x00CCFF, 0xCCFFFF, 0xCCFFCC, 0xFFFF99,
        0x99CCFF, 0xFF99CC, 0xCC99FF, 0xFFCC99, 0x3366FF, 0x33CCCC, 0x99CC00, 0xFFCC00, 0xFF9900, 0xFF6600, 0x666699, 0x969696,
        0x003366, 0x339966, 0x003300, 0x333300, 0x993300, 0x993366, 0x333399, 0x333333};
    if (n < 1 || n > 56) {
        return std::nullopt;
    }
    return hex(table[n - 1]);
}

QStringList splitSections(const QString &code)
{
    QStringList sections;
    QString current;
    bool inQuote = false;
    int bracketDepth = 0;
    for (qsizetype i = 0; i < code.size(); ++i) {
        const QChar c = code.at(i);
        if (c == QLatin1Char('\\') && !inQuote && i + 1 < code.size()) {
            current += c;
            current += code.at(++i);
            continue;
        }
        if (c == QLatin1Char('"')) {
            inQuote = !inQuote;
        } else if (!inQuote && c == QLatin1Char('[')) {
            ++bracketDepth;
        } else if (!inQuote && c == QLatin1Char(']')) {
            bracketDepth = qMax(0, bracketDepth - 1);
        }
        if (c == QLatin1Char(';') && !inQuote && bracketDepth == 0) {
            sections.append(current);
            current.clear();
        } else {
            current += c;
        }
    }
    sections.append(current);
    return sections;
}

Section compileSection(const QString &raw)
{
    Section s;
    s.raw = raw;
    QString literal;
    const auto flush = [&] {
        if (!literal.isEmpty()) {
            s.tokens.append({Tok::Literal, literal, 1});
            literal.clear();
        }
    };
    const auto push = [&](Tok kind, const QString &text = {}, int count = 1) {
        flush();
        s.tokens.append({kind, text, count});
    };
    const auto fail = [&s](const QString &why) {
        if (s.problem.isEmpty()) {
            s.problem = why;
        }
    };
    const qsizetype n = raw.size();
    qsizetype i = 0;
    // A section with an @ is a text section: the letters in it are text (Excel
    // wants them quoted, the older engine took them as they came).
    bool textMode = false;
    for (qsizetype k = 0; k < n && !textMode; ++k) {
        if (raw.at(k) == QLatin1Char('"')) {
            const qsizetype end = raw.indexOf(QLatin1Char('"'), k + 1);
            k = end < 0 ? n : end;
        } else if (raw.at(k) == QLatin1Char('\\') || raw.at(k) == QLatin1Char('_') || raw.at(k) == QLatin1Char('*')) {
            ++k;
        } else if (raw.at(k) == QLatin1Char('@')) {
            textMode = true;
        }
    }
    while (i < n) {
        const QChar c = raw.at(i);
        const QChar lower = c.toLower();
        if (c == QLatin1Char('"')) {
            const qsizetype end = raw.indexOf(QLatin1Char('"'), i + 1);
            if (end < 0) {
                fail(tr("A quotation mark is not closed."));
                literal += raw.mid(i + 1);
                i = n;
            } else {
                literal += raw.mid(i + 1, end - i - 1);
                i = end + 1;
            }
            continue;
        }
        if (c == QLatin1Char('\\')) {
            if (i + 1 >= n) {
                fail(tr("A backslash needs a character after it."));
                ++i;
            } else {
                literal += raw.at(i + 1);
                i += 2;
            }
            continue;
        }
        if (c == QLatin1Char('_') || c == QLatin1Char('*')) {
            if (i + 1 >= n) {
                fail(tr("'%1' needs a character after it.").arg(c));
                ++i;
            } else {
                push(c == QLatin1Char('_') ? Tok::Space : Tok::Fill, QString(raw.at(i + 1)));
                i += 2;
            }
            continue;
        }
        if (c == QLatin1Char('[')) {
            const qsizetype end = raw.indexOf(QLatin1Char(']'), i);
            if (end < 0) {
                fail(tr("A bracket is not closed."));
                i = n;
                continue;
            }
            const QString inner = raw.mid(i + 1, end - i - 1);
            const QString key = inner.trimmed().toLower();
            i = end + 1;
            static const QHash<QString, Rgb> named{{QStringLiteral("black"), hex(0x000000)},   {QStringLiteral("blue"), hex(0x0000FF)},
                                                    {QStringLiteral("cyan"), hex(0x00FFFF)},    {QStringLiteral("green"), hex(0x00FF00)},
                                                    {QStringLiteral("magenta"), hex(0xFF00FF)}, {QStringLiteral("red"), hex(0xFF0000)},
                                                    {QStringLiteral("white"), hex(0xFFFFFF)},   {QStringLiteral("yellow"), hex(0xFFFF00)}};
            if (const auto found = named.constFind(key); found != named.constEnd()) {
                s.colour = *found;
            } else if (key.startsWith(QLatin1String("color"))) {
                bool ok = false;
                const int index = key.mid(5).trimmed().toInt(&ok);
                const std::optional<Rgb> colour = ok ? paletteColour(index) : std::nullopt;
                if (!colour) {
                    fail(tr("[%1] is not a colour Excel knows.").arg(inner));
                } else {
                    s.colour = colour;
                }
            } else if (key.startsWith(QLatin1Char('<')) || key.startsWith(QLatin1Char('>')) || key.startsWith(QLatin1Char('='))) {
                Condition condition;
                qsizetype used = 1;
                if (key.startsWith(QLatin1String("<="))) {
                    condition.op = Condition::Op::Le;
                    used = 2;
                } else if (key.startsWith(QLatin1String(">="))) {
                    condition.op = Condition::Op::Ge;
                    used = 2;
                } else if (key.startsWith(QLatin1String("<>"))) {
                    condition.op = Condition::Op::Ne;
                    used = 2;
                } else if (key.startsWith(QLatin1Char('<'))) {
                    condition.op = Condition::Op::Lt;
                } else if (key.startsWith(QLatin1Char('>'))) {
                    condition.op = Condition::Op::Gt;
                } else {
                    condition.op = Condition::Op::Eq;
                }
                bool ok = false;
                condition.operand = key.mid(used).trimmed().toDouble(&ok);
                if (!ok) {
                    fail(tr("The condition [%1] needs a number.").arg(inner));
                } else if (s.condition.has_value()) {
                    fail(tr("A section can have one condition."));
                } else {
                    s.condition = condition;
                }
            } else if (key.startsWith(QLatin1Char('$'))) {
                // [$€-407], [$-409], [$USD]: a currency text, and the locale id after the last dash.
                QString body = inner.mid(inner.indexOf(QLatin1Char('$')) + 1);
                const qsizetype dash = body.lastIndexOf(QLatin1Char('-'));
                QString symbol = body;
                if (dash >= 0) {
                    bool ok = false;
                    const quint32 lcid = body.mid(dash + 1).toUInt(&ok, 16);
                    if (ok) {
                        symbol = body.left(dash);
                        s.locale = localeOf(lcid);
                    }
                }
                if (!symbol.isEmpty()) {
                    literal += symbol;
                }
            } else if (!key.isEmpty() && key.at(0) == QLatin1Char('h') && key.count(QLatin1Char('h')) == key.size()) {
                push(Tok::ElapsedH, {}, int(key.size()));
            } else if (!key.isEmpty() && key.at(0) == QLatin1Char('m') && key.count(QLatin1Char('m')) == key.size()) {
                push(Tok::ElapsedM, {}, int(key.size()));
            } else if (!key.isEmpty() && key.at(0) == QLatin1Char('s') && key.count(QLatin1Char('s')) == key.size()) {
                push(Tok::ElapsedS, {}, int(key.size()));
            } else {
                fail(tr("[%1] is not a colour, condition or locale Excel knows.").arg(inner));
            }
            continue;
        }
        if (c == QLatin1Char('@')) {
            push(Tok::Text);
            ++i;
            continue;
        }
        if (isPlaceholder(c)) {
            push(c == QLatin1Char('0') ? Tok::Digit0 : c == QLatin1Char('#') ? Tok::DigitHash : Tok::DigitQ);
            ++i;
            continue;
        }
        if (c == QLatin1Char('.')) {
            push(Tok::Point);
            ++i;
            continue;
        }
        if (c == QLatin1Char(',')) {
            push(Tok::Comma);
            ++i;
            continue;
        }
        if (c == QLatin1Char('%')) {
            push(Tok::Percent);
            ++i;
            continue;
        }
        if (c == QLatin1Char('/')) {
            // A fraction's slash follows a digit placeholder; a fixed
            // denominator (# ?/8, # ??/16) is the digits after it. In a date
            // it is a literal: resolved after the scan.
            if (!s.tokens.isEmpty() && literal.isEmpty() && isDigitToken(s.tokens.last())) {
                qsizetype j = i + 1;
                while (j < n && raw.at(j).isDigit()) {
                    ++j;
                }
                const QString fixed = raw.mid(i + 1, j - i - 1);
                if (!fixed.isEmpty() && fixed.at(0) != QLatin1Char('0') && (j >= n || !isPlaceholder(raw.at(j)))) {
                    push(Tok::Slash);
                    push(Tok::FixedDen, fixed, fixed.toInt());
                    i = j;
                    continue;
                }
                push(Tok::Slash);
            } else {
                literal += c;
            }
            ++i;
            continue;
        }
        if ((lower == QLatin1Char('e')) && i + 2 < n && (raw.at(i + 1) == QLatin1Char('+') || raw.at(i + 1) == QLatin1Char('-'))
            && isPlaceholder(raw.at(i + 2))) {
            push(Tok::Exp, QStringLiteral("E") + raw.at(i + 1));
            i += 2;
            continue;
        }
        if (c.isLetter()) {
            if (raw.mid(i, 7).compare(QLatin1String("General"), Qt::CaseInsensitive) == 0) {
                push(Tok::General);
                i += 7;
                continue;
            }
            if (raw.mid(i, 5).compare(QLatin1String("AM/PM"), Qt::CaseInsensitive) == 0) {
                push(Tok::AmPm, QStringLiteral("AM/PM"));
                i += 5;
                continue;
            }
            if (raw.mid(i, 3).compare(QLatin1String("A/P"), Qt::CaseInsensitive) == 0) {
                push(Tok::AmPm, QStringLiteral("A/P"));
                i += 3;
                continue;
            }
            qsizetype run = 1;
            while (i + run < n && raw.at(i + run).toLower() == lower) {
                ++run;
            }
            if (textMode) {
                fail(tr("The letter '%1' needs quotation marks or a backslash.").arg(c));
                literal += raw.mid(i, run);
            } else if (lower == QLatin1Char('y')) {
                push(Tok::Year, {}, run <= 2 ? 2 : 4);
            } else if (lower == QLatin1Char('m')) {
                push(Tok::Month, {}, int(qMin<qsizetype>(run, 5)));
            } else if (lower == QLatin1Char('d')) {
                push(Tok::Day, {}, int(qMin<qsizetype>(run, 4)));
            } else if (lower == QLatin1Char('h')) {
                push(Tok::Hour, {}, int(qMin<qsizetype>(run, 2)));
            } else if (lower == QLatin1Char('s')) {
                push(Tok::Second, {}, int(qMin<qsizetype>(run, 2)));
            } else if (lower == QLatin1Char('e')) {
                push(Tok::Year, QStringLiteral("e"), 4); // the era-less year of a Gregorian locale
            } else {
                // Excel wants a letter that is not a format character quoted.
                fail(tr("The letter '%1' needs quotation marks or a backslash.").arg(c));
                literal += raw.mid(i, run);
            }
            i += run;
            continue;
        }
        literal += c; // $ - + ( ) : ! ^ & ' ~ { } < > = space, digits, symbols
        ++i;
    }
    flush();

    // ---- what the section is ----
    for (const Token &token : std::as_const(s.tokens)) {
        switch (token.kind) {
        case Tok::Year: case Tok::Month: case Tok::Day: case Tok::Hour: case Tok::Minute: case Tok::Second:
        case Tok::AmPm: case Tok::ElapsedH: case Tok::ElapsedM: case Tok::ElapsedS:
            s.isDate = true;
            break;
        default:
            break;
        }
    }
    if (s.isDate) {
        // m is minutes beside an hour (before it) or seconds (after it); the
        // seconds' fraction .0 is part of the seconds.
        const auto isHour = [](const Token &t) { return t.kind == Tok::Hour || t.kind == Tok::ElapsedH; };
        const auto isSecond = [](const Token &t) { return t.kind == Tok::Second || t.kind == Tok::ElapsedS; };
        const auto isTimeUnit = [](const Token &t) {
            return t.kind == Tok::Year || t.kind == Tok::Month || t.kind == Tok::Day || t.kind == Tok::Hour || t.kind == Tok::Minute
                || t.kind == Tok::Second || t.kind == Tok::ElapsedH || t.kind == Tok::ElapsedM || t.kind == Tok::ElapsedS
                || t.kind == Tok::AmPm;
        };
        for (qsizetype k = 0; k < s.tokens.size(); ++k) {
            if (s.tokens.at(k).kind != Tok::Month || s.tokens.at(k).count > 2) {
                continue;
            }
            qsizetype before = k - 1;
            while (before >= 0 && !isTimeUnit(s.tokens.at(before))) {
                --before;
            }
            qsizetype after = k + 1;
            while (after < s.tokens.size() && !isTimeUnit(s.tokens.at(after))) {
                ++after;
            }
            if ((before >= 0 && isHour(s.tokens.at(before))) || (after < s.tokens.size() && isSecond(s.tokens.at(after)))) {
                s.tokens[k].kind = Tok::Minute;
            }
        }
        for (qsizetype k = 0; k + 1 < s.tokens.size(); ++k) {
            if (!isSecond(s.tokens.at(k)) || s.tokens.at(k + 1).kind != Tok::Point) {
                continue;
            }
            qsizetype digits = 0;
            while (k + 2 + digits < s.tokens.size() && s.tokens.at(k + 2 + digits).kind == Tok::Digit0) {
                ++digits;
            }
            if (digits > 0) {
                s.subSecondDigits = int(qMin<qsizetype>(digits, 3));
                s.tokens.remove(k + 1, int(digits) + 1);
                break;
            }
        }
        for (Token &token : s.tokens) {
            s.hasAmPm = s.hasAmPm || token.kind == Tok::AmPm;
            if (token.kind == Tok::Slash) {
                token = {Tok::Literal, QStringLiteral("/"), 1};
            } else if (token.kind == Tok::FixedDen) {
                token = {Tok::Literal, token.text, 1};
            } else if (token.kind == Tok::Point) {
                token = {Tok::Literal, QStringLiteral("."), 1}; // dd.mm.yyyy
            } else if (token.kind == Tok::Comma) {
                token = {Tok::Literal, QStringLiteral(","), 1}; // dddd, mmmm d
            }
            if (isDigitToken(token) || token.kind == Tok::Text || token.kind == Tok::Percent || token.kind == Tok::Exp) {
                if (s.problem.isEmpty()) {
                    s.problem = tr("A date or time cannot hold digit placeholders.");
                }
            }
        }
        return s;
    }

    // ---- a number or text section ----
    int points = 0;
    bool digits = false;
    for (qsizetype k = 0; k < s.tokens.size(); ++k) {
        Token &token = s.tokens[k];
        if (isDigitToken(token)) {
            digits = true;
        } else if (token.kind == Tok::Point) {
            ++points;
        } else if (token.kind == Tok::Percent) {
            ++s.percents;
        } else if (token.kind == Tok::Exp) {
            s.scientific = true;
        } else if (token.kind == Tok::Slash) {
            s.fraction = true;
        } else if (token.kind == Tok::General) {
            s.isGeneral = true;
        } else if (token.kind == Tok::Comma) {
            const bool afterDigit = k > 0 && isDigitToken(s.tokens.at(k - 1));
            const bool afterScaler = k > 0 && s.tokens.at(k - 1).kind == Tok::Comma && s.tokens.at(k - 1).count == 0;
            const bool beforeDigit = k + 1 < s.tokens.size() && isDigitToken(s.tokens.at(k + 1));
            if ((afterDigit && beforeDigit) || (k > 0 && s.tokens.at(k - 1).kind == Tok::Comma && s.tokens.at(k - 1).count == 1
                                                 && beforeDigit)) {
                token.count = 1; // a thousands separator
                s.thousands = true;
            } else if (afterDigit || afterScaler) {
                token.count = 0; // a scaler: ÷ 1000
                ++s.scaleCommas;
            } else {
                token = {Tok::Literal, QStringLiteral(","), 1};
            }
        }
    }
    s.isText = !digits && !s.isGeneral && std::any_of(s.tokens.cbegin(), s.tokens.cend(), [](const Token &t) { return t.kind == Tok::Text; });
    if (points > 1 && s.problem.isEmpty()) {
        s.problem = tr("A number cannot have more than one decimal point.");
    }
    if (s.fraction) {
        const bool denominator = std::any_of(s.tokens.cbegin(), s.tokens.cend(),
                                             [](const Token &t) { return t.kind == Tok::FixedDen; });
        qsizetype slash = 0;
        while (slash < s.tokens.size() && s.tokens.at(slash).kind != Tok::Slash) {
            ++slash;
        }
        const bool after = slash + 1 < s.tokens.size() && (isDigitToken(s.tokens.at(slash + 1)) || denominator);
        if (!after && s.problem.isEmpty()) {
            s.problem = tr("A fraction needs a denominator after the slash.");
        }
    }
    return s;
}

} // namespace QindaOffice::Calc::NumFmt
