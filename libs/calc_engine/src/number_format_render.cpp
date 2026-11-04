// SPDX-License-Identifier: GPL-3.0-or-later
// Numbers through a number section (number_format_internal.h, M107, D-124):
// the 0 # ? placeholders placed from the right with the literals between
// them where the format put them (000-00-0000, (###) ###-####), thousands
// and scalers, percent, scientific notation with its engineering step, and
// fractions (# ?/?, # ??/16). Excel rounds the 15 significant digits it
// holds, not the binary value (2.675 shows 2.68), so every number goes
// through a 15-digit decimal text before it is cut.

#include "number_format_internal.h"

#include <cmath>

namespace QindaOffice::Calc::NumFmt {

namespace {

bool isDigit(const Token &t)
{
    return t.kind == Tok::Digit0 || t.kind == Tok::DigitHash || t.kind == Tok::DigitQ;
}

QString filler(Tok kind)
{
    return kind == Tok::Digit0 ? QStringLiteral("0") : kind == Tok::DigitQ ? QStringLiteral(" ") : QString();
}

// A non-negative finite number as integer digits and exactly `decimals`
// fractional digits, rounded half away from zero on its 15 significant digits.
void decimalText(double x, int decimals, QString *integer, QString *fraction)
{
    QString digits = QStringLiteral("0");
    int intLen = 1;
    if (x > 0) {
        const QString e = QString::number(x, 'e', 14); // d.dddddddddddddde±XX
        const qsizetype epos = e.indexOf(QLatin1Char('e'));
        digits = e.left(epos);
        digits.remove(QLatin1Char('.'));
        intLen = e.mid(epos + 1).toInt() + 1;
    }
    QString I;
    QString F;
    if (x <= 0) {
        I = QStringLiteral("0");
    } else if (intLen > 0) {
        I = digits.left(intLen);
        if (I.size() < intLen) {
            I += QString(intLen - I.size(), QLatin1Char('0'));
        }
        F = digits.mid(intLen);
    } else {
        I = QStringLiteral("0");
        F = QString(-intLen, QLatin1Char('0')) + digits;
    }
    if (F.size() > decimals) {
        const bool up = F.at(decimals) >= QLatin1Char('5');
        F.truncate(decimals);
        if (up) {
            QString all = I + F;
            qsizetype k = all.size() - 1;
            while (k >= 0) {
                if (all.at(k) == QLatin1Char('9')) {
                    all[k] = QLatin1Char('0');
                    --k;
                } else {
                    all[k] = QChar(all.at(k).unicode() + 1);
                    break;
                }
            }
            if (k < 0) {
                all.prepend(QLatin1Char('1'));
            }
            I = all.left(all.size() - decimals);
            F = all.right(decimals);
        }
    }
    while (F.size() < decimals) {
        F += QLatin1Char('0');
    }
    *integer = I;
    *fraction = F;
}

// Places `digits` (no leading zeros; empty for zero) into the integer
// placeholders `spots` of `tokens`, filling `out` (one string per token).
void placeIntegers(const QVector<Token> &tokens, const QList<qsizetype> &spots, const QString &digits, bool group, QVector<QString> *out,
                   QString *overflowBeforePoint)
{
    const qsizetype n = digits.size();
    for (qsizetype j = 0; j < spots.size(); ++j) {
        const qsizetype idx = spots.at(spots.size() - 1 - j);
        (*out)[idx] = j < n ? QString(digits.at(n - 1 - j)) : filler(tokens.at(idx).kind);
    }
    if (n > spots.size()) {
        if (spots.isEmpty()) {
            *overflowBeforePoint = digits;
        } else {
            (*out)[spots.first()] = digits.left(n - spots.size()) + out->at(spots.first());
        }
    }
    if (!group || spots.isEmpty()) {
        return;
    }
    // Thousands: only when nothing but commas lies between the placeholders.
    for (qsizetype k = spots.first(); k <= spots.last(); ++k) {
        if (!isDigit(tokens.at(k)) && tokens.at(k).kind != Tok::Comma) {
            return;
        }
    }
    QString body;
    for (const qsizetype idx : spots) {
        body += out->at(idx);
        (*out)[idx].clear();
    }
    QString grouped;
    int count = 0;
    for (qsizetype k = body.size() - 1; k >= 0; --k) {
        if (count > 0 && count % 3 == 0 && body.at(k) != QLatin1Char(' ')) {
            grouped.prepend(QLatin1Char(','));
        } else if (count > 0 && count % 3 == 0) {
            grouped.prepend(QLatin1Char(' '));
        }
        grouped.prepend(body.at(k));
        ++count;
    }
    (*out)[spots.first()] = grouped;
}

// The fractional digits into the placeholders after the point.
void placeFractions(const QVector<Token> &tokens, const QList<qsizetype> &spots, const QString &fraction, QVector<QString> *out)
{
    qsizetype lastNonZero = -1;
    for (qsizetype k = 0; k < fraction.size(); ++k) {
        if (fraction.at(k) != QLatin1Char('0')) {
            lastNonZero = k;
        }
    }
    for (qsizetype k = 0; k < spots.size(); ++k) {
        const qsizetype idx = spots.at(k);
        const QChar digit = k < fraction.size() ? fraction.at(k) : QLatin1Char('0');
        if (tokens.at(idx).kind == Tok::Digit0 || k <= lastNonZero) {
            (*out)[idx] = QString(digit);
        } else {
            (*out)[idx] = filler(tokens.at(idx).kind);
        }
    }
}

// Appends the non-digit tokens' text around the digit output.
Rendered assemble(const Section &s, const QVector<QString> &out, const QString &integerOverflow, double magnitudeForGeneral)
{
    Rendered r;
    bool overflowed = false;
    for (qsizetype k = 0; k < s.tokens.size(); ++k) {
        const Token &t = s.tokens.at(k);
        if (!overflowed && !integerOverflow.isEmpty() && (t.kind == Tok::Point || k + 1 == s.tokens.size())) {
            r.text += integerOverflow;
            overflowed = true;
        }
        switch (t.kind) {
        case Tok::Literal: r.text += t.text; break;
        case Tok::Digit0: case Tok::DigitHash: case Tok::DigitQ: r.text += out.at(k); break;
        case Tok::Point: r.text += QLatin1Char('.'); break;
        case Tok::Percent: r.text += QLatin1Char('%'); break;
        case Tok::Space: r.text += QLatin1Char(' '); break;
        case Tok::Fill:
            if (r.fillAt < 0) {
                r.fillAt = int(r.text.size());
                r.fillChar = t.text.isEmpty() ? QLatin1Char(' ') : t.text.at(0);
            }
            break;
        case Tok::General: r.text += generalText(magnitudeForGeneral); break;
        default: break;
        }
    }
    return r;
}

Rendered renderScientific(const Section &s, double magnitude)
{
    qsizetype expIdx = 0;
    while (expIdx < s.tokens.size() && s.tokens.at(expIdx).kind != Tok::Exp) {
        ++expIdx;
    }
    QList<qsizetype> intSlots;
    QList<qsizetype> fracSlots;
    QList<qsizetype> expSlots;
    bool afterPoint = false;
    for (qsizetype k = 0; k < s.tokens.size(); ++k) {
        const Token &t = s.tokens.at(k);
        if (k < expIdx && t.kind == Tok::Point) {
            afterPoint = true;
        } else if (isDigit(t)) {
            (k > expIdx ? expSlots : afterPoint ? fracSlots : intSlots).append(k);
        }
    }
    const int decimals = int(fracSlots.size());
    const int step = intSlots.size() >= 3 ? int(intSlots.size()) : 1;
    const int lead = intSlots.size() == 2 ? 2 : 1; // mantissa integer digits when not engineering
    magnitude *= std::pow(100.0, s.percents) / std::pow(1000.0, s.scaleCommas);
    int exponent = 0;
    double mantissa = 0;
    if (magnitude > 0 && std::isfinite(magnitude)) {
        const int log = int(std::floor(std::log10(magnitude)));
        exponent = step > 1 ? int(std::floor(double(log) / step)) * step : log - (lead - 1);
        mantissa = magnitude / std::pow(10.0, exponent);
        QString I;
        QString F;
        decimalText(mantissa, decimals, &I, &F);
        if (I.size() > (step > 1 ? step : lead)) { // 9.996 → 10.00: renormalise
            exponent += step;
            mantissa = magnitude / std::pow(10.0, exponent);
        }
    }
    QString I;
    QString F;
    decimalText(mantissa, decimals, &I, &F);
    QVector<QString> out(s.tokens.size());
    QString overflow;
    placeIntegers(s.tokens, intSlots, I == QLatin1String("0") ? QString() : I, false, &out, &overflow);
    placeFractions(s.tokens, fracSlots, F, &out);
    const QString exponentDigits = QString::number(qAbs(exponent));
    for (qsizetype j = 0; j < expSlots.size(); ++j) {
        const qsizetype idx = expSlots.at(expSlots.size() - 1 - j);
        out[idx] = j < exponentDigits.size() ? QString(exponentDigits.at(exponentDigits.size() - 1 - j)) : filler(s.tokens.at(idx).kind);
    }
    if (exponentDigits.size() > expSlots.size() && !expSlots.isEmpty()) {
        out[expSlots.first()] = exponentDigits.left(exponentDigits.size() - int(expSlots.size())) + out.at(expSlots.first());
    }
    Rendered r;
    for (qsizetype k = 0; k < s.tokens.size(); ++k) {
        const Token &t = s.tokens.at(k);
        if (t.kind == Tok::Exp) {
            r.text += QLatin1Char('E');
            r.text += exponent < 0 ? QStringLiteral("-") : (t.text == QLatin1String("E+") ? QStringLiteral("+") : QString());
            continue;
        }
        switch (t.kind) {
        case Tok::Literal: r.text += t.text; break;
        case Tok::Digit0: case Tok::DigitHash: case Tok::DigitQ: r.text += out.at(k); break;
        case Tok::Point: r.text += QLatin1Char('.'); break;
        case Tok::Percent: r.text += QLatin1Char('%'); break;
        case Tok::Space: r.text += QLatin1Char(' '); break;
        default: break;
        }
    }
    return r;
}

Rendered renderFraction(const Section &s, double magnitude)
{
    qsizetype slash = 0;
    while (slash < s.tokens.size() && s.tokens.at(slash).kind != Tok::Slash) {
        ++slash;
    }
    QList<qsizetype> numSlots;
    for (qsizetype k = slash - 1; k >= 0 && isDigit(s.tokens.at(k)); --k) {
        numSlots.prepend(k);
    }
    QList<qsizetype> intSlots;
    for (qsizetype k = 0; k < (numSlots.isEmpty() ? slash : numSlots.first()); ++k) {
        if (isDigit(s.tokens.at(k))) {
            intSlots.append(k);
        }
    }
    QList<qsizetype> denSlots;
    int fixed = 0;
    for (qsizetype k = slash + 1; k < s.tokens.size(); ++k) {
        if (s.tokens.at(k).kind == Tok::FixedDen) {
            fixed = s.tokens.at(k).count;
            break;
        }
        if (isDigit(s.tokens.at(k))) {
            denSlots.append(k);
        } else {
            break;
        }
    }
    const bool hasInteger = !intSlots.isEmpty();
    magnitude *= std::pow(100.0, s.percents);
    double whole = hasInteger ? std::floor(magnitude + 1e-12) : 0;
    const double rest = hasInteger ? magnitude - whole : magnitude;
    qint64 num = 0;
    qint64 den = 1;
    if (fixed > 0) {
        den = fixed;
        num = qint64(std::llround(rest * double(den)));
    } else {
        const qint64 maxDen = qint64(std::pow(10.0, double(qMax<qsizetype>(1, denSlots.size())))) - 1;
        double best = 1e300;
        for (qint64 d = 1; d <= maxDen; ++d) {
            const qint64 n = qint64(std::llround(rest * double(d)));
            const double error = std::abs(rest - double(n) / double(d));
            if (error < best - 1e-13) {
                best = error;
                num = n;
                den = d;
                if (error < 1e-12) {
                    break;
                }
            }
        }
    }
    if (hasInteger && num >= den) {
        whole += double(num / den);
        num %= den;
    }
    QVector<QString> out(s.tokens.size());
    QString overflow;
    QString wholeText = whole > 0 ? QString::number(qint64(whole)) : QString();
    placeIntegers(s.tokens, intSlots, wholeText, s.thousands, &out, &overflow);
    const bool blank = hasInteger && num == 0;
    const QString numeral = QString::number(num);
    for (qsizetype j = 0; j < numSlots.size(); ++j) {
        const qsizetype idx = numSlots.at(numSlots.size() - 1 - j);
        out[idx] = blank ? QStringLiteral(" ") : j < numeral.size() ? QString(numeral.at(numeral.size() - 1 - j)) : filler(s.tokens.at(idx).kind);
    }
    if (!blank && numeral.size() > numSlots.size() && !numSlots.isEmpty()) {
        out[numSlots.first()] = numeral.left(numeral.size() - int(numSlots.size())) + out.at(numSlots.first());
    }
    const QString denominator = QString::number(den);
    for (qsizetype j = 0; j < denSlots.size(); ++j) {
        const qsizetype idx = denSlots.at(j);
        out[idx] = blank ? QStringLiteral(" ") : j < denominator.size() ? QString(denominator.at(j)) : (s.tokens.at(idx).kind == Tok::DigitHash ? QString() : QStringLiteral(" "));
    }
    Rendered r;
    for (qsizetype k = 0; k < s.tokens.size(); ++k) {
        const Token &t = s.tokens.at(k);
        const bool inFraction = k > (hasInteger ? intSlots.last() : -1) && k <= (denSlots.isEmpty() ? slash + 1 : denSlots.last());
        switch (t.kind) {
        case Tok::Literal: r.text += blank && inFraction ? QString(t.text.size(), QLatin1Char(' ')) : t.text; break;
        case Tok::Digit0: case Tok::DigitHash: case Tok::DigitQ: r.text += out.at(k); break;
        case Tok::Slash: r.text += blank ? QStringLiteral(" ") : QStringLiteral("/"); break;
        case Tok::FixedDen: r.text += blank ? QString(t.text.size(), QLatin1Char(' ')) : t.text; break;
        case Tok::Space: r.text += QLatin1Char(' '); break;
        case Tok::Percent: r.text += QLatin1Char('%'); break;
        default: break;
        }
    }
    return r;
}

} // namespace

QString generalText(double value)
{
    // General: integers with up to 11 significant digits print plainly,
    // anything wider goes scientific (plan section 7.2).
    if (qFuzzyIsNull(value - std::round(value)) && std::abs(value) < 1e11) {
        return QString::number(qlonglong(std::llround(value)));
    }
    return QString::number(value, 'g', 11);
}

Rendered renderNumber(const Section &s, double magnitude, bool negative)
{
    Q_UNUSED(negative);
    if (s.scientific) {
        return renderScientific(s, magnitude);
    }
    if (s.fraction) {
        return renderFraction(s, magnitude);
    }
    qsizetype pointIdx = -1;
    for (qsizetype k = 0; k < s.tokens.size(); ++k) {
        if (s.tokens.at(k).kind == Tok::Point) {
            pointIdx = k;
            break;
        }
    }
    QList<qsizetype> intSlots;
    QList<qsizetype> fracSlots;
    for (qsizetype k = 0; k < s.tokens.size(); ++k) {
        if (isDigit(s.tokens.at(k))) {
            (pointIdx >= 0 && k > pointIdx ? fracSlots : intSlots).append(k);
        }
    }
    const double scaled = magnitude * std::pow(100.0, s.percents) / std::pow(1000.0, s.scaleCommas);
    QString I;
    QString F;
    decimalText(scaled, int(fracSlots.size()), &I, &F);
    QVector<QString> out(s.tokens.size());
    QString overflow;
    placeIntegers(s.tokens, intSlots, I == QLatin1String("0") ? QString() : I, s.thousands, &out, &overflow);
    placeFractions(s.tokens, fracSlots, F, &out);
    if (intSlots.isEmpty() && fracSlots.isEmpty()) {
        overflow.clear(); // a section of literals (or General) shows no digits of its own
    }
    return assemble(s, out, overflow, magnitude);
}

} // namespace QindaOffice::Calc::NumFmt
