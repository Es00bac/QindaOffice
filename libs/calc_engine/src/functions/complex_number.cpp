// SPDX-License-Identifier: GPL-3.0-or-later
// Complex numbers for the IM* functions; see complex_number.h.

#include "complex_number.h"

#include <cmath>

namespace QindaOffice::Calc::Complex {

namespace {

bool isUnit(QChar c)
{
    return c == QLatin1Char('i') || c == QLatin1Char('j');
}

bool isDigit(QChar c)
{
    return c >= QLatin1Char('0') && c <= QLatin1Char('9');
}

// An unsigned decimal at `*pos` - digits, an optional point, an optional
// exponent - read into `*out`.
bool scanNumber(const QString &s, int *pos, double *out)
{
    const int n = int(s.size());
    int i = *pos;
    int digits = 0;
    while (i < n && isDigit(s.at(i))) {
        ++i;
        ++digits;
    }
    if (i < n && s.at(i) == QLatin1Char('.')) {
        ++i;
        while (i < n && isDigit(s.at(i))) {
            ++i;
            ++digits;
        }
    }
    if (digits == 0) {
        return false;
    }
    if (i < n && (s.at(i) == QLatin1Char('e') || s.at(i) == QLatin1Char('E'))) {
        int j = i + 1;
        if (j < n && (s.at(j) == QLatin1Char('+') || s.at(j) == QLatin1Char('-'))) {
            ++j;
        }
        const int exponentStart = j;
        while (j < n && isDigit(s.at(j))) {
            ++j;
        }
        if (j > exponentStart) {
            i = j;
        }
    }
    bool ok = false;
    const double value = s.mid(*pos, i - *pos).toDouble(&ok);
    if (!ok) {
        return false;
    }
    *pos = i;
    *out = value;
    return true;
}

} // namespace

bool Number::isFinite() const
{
    return std::isfinite(re) && std::isfinite(im);
}

std::optional<Number> parse(const QString &text)
{
    const int n = int(text.size());
    int i = 0;
    const auto readSign = [&]() {
        if (i < n && (text.at(i) == QLatin1Char('+') || text.at(i) == QLatin1Char('-'))) {
            return text.at(i++) == QLatin1Char('-') ? -1.0 : 1.0;
        }
        return 1.0;
    };
    if (n == 0) {
        return std::nullopt;
    }
    const double firstSign = readSign();
    if (i < n && isUnit(text.at(i))) { // "i", "-j"
        const char unit = text.at(i++).toLatin1();
        return i == n ? std::optional<Number>(Number{0.0, firstSign, unit}) : std::nullopt;
    }
    double first = 0.0;
    if (!scanNumber(text, &i, &first)) {
        return std::nullopt;
    }
    first *= firstSign;
    if (i == n) {
        return Number{first, 0.0, 0};
    }
    if (isUnit(text.at(i))) { // "4i"
        const char unit = text.at(i++).toLatin1();
        return i == n ? std::optional<Number>(Number{0.0, first, unit}) : std::nullopt;
    }
    if (text.at(i) != QLatin1Char('+') && text.at(i) != QLatin1Char('-')) {
        return std::nullopt;
    }
    const double secondSign = readSign();
    double second = 1.0; // "3+i"
    if (!(i < n && isUnit(text.at(i))) && !scanNumber(text, &i, &second)) {
        return std::nullopt;
    }
    if (i >= n || !isUnit(text.at(i))) {
        return std::nullopt;
    }
    const char unit = text.at(i++).toLatin1();
    return i == n ? std::optional<Number>(Number{first, secondSign * second, unit}) : std::nullopt;
}

QString numberText(double value)
{
    if (value == 0.0) {
        return QStringLiteral("0");
    }
    return QString::number(value, 'g', 15).toUpper();
}

QString format(double re, double im, char unit)
{
    const QChar u = QLatin1Char(unit != 0 ? unit : 'i');
    if (im == 0.0) {
        return numberText(re);
    }
    QString imaginary;
    if (im == 1.0) {
        imaginary = QString(u);
    } else if (im == -1.0) {
        imaginary = QLatin1Char('-') + QString(u);
    } else {
        imaginary = numberText(im) + u;
    }
    if (re == 0.0) {
        return imaginary;
    }
    return numberText(re) + (imaginary.startsWith(QLatin1Char('-')) ? QString() : QStringLiteral("+")) + imaginary;
}

bool merge(char a, char b, char *out)
{
    if (a != 0 && b != 0 && a != b) {
        return false;
    }
    *out = a != 0 ? a : b;
    return true;
}

Number multiply(const Number &a, const Number &b)
{
    return {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re, 0};
}

Number divide(const Number &a, const Number &b, bool *ok)
{
    const double denominator = b.re * b.re + b.im * b.im;
    *ok = denominator != 0.0;
    if (!*ok) {
        return {};
    }
    return {(a.re * b.re + a.im * b.im) / denominator, (a.im * b.re - a.re * b.im) / denominator, 0};
}

Number exp(const Number &z)
{
    const double scale = std::exp(z.re);
    if (z.im == 0.0) {
        return {scale, 0.0, 0};
    }
    return {scale * std::cos(z.im), scale * std::sin(z.im), 0};
}

Number ln(const Number &z, bool *ok)
{
    const double modulus = std::hypot(z.re, z.im);
    *ok = modulus != 0.0;
    if (!*ok) {
        return {};
    }
    return {std::log(modulus), std::atan2(z.im, z.re), 0};
}

Number sqrt(const Number &z)
{
    // The principal root without the cancellation of sqrt((|z| + re)/2) for a
    // negative real part: the larger component comes from the modulus, the
    // other from the imaginary part divided by twice it. A purely imaginary
    // argument has two equal components, which the shortcut keeps equal to
    // the last bit.
    if (z.re == 0.0) {
        const double side = std::sqrt(std::abs(z.im) / 2.0);
        return {side, z.im < 0.0 ? -side : side, 0};
    }
    const double modulus = std::hypot(z.re, z.im);
    if (z.re > 0.0) {
        const double a = std::sqrt((modulus + z.re) / 2.0);
        return {a, z.im / (2.0 * a), 0};
    }
    const double b = std::copysign(std::sqrt((modulus - z.re) / 2.0), z.im < 0.0 ? -1.0 : 1.0);
    return {z.im == 0.0 ? 0.0 : z.im / (2.0 * b), b, 0};
}

Number power(const Number &z, double exponent, bool *ok)
{
    *ok = true;
    if (z.isZero()) {
        *ok = exponent > 0.0;
        return {};
    }
    if (exponent == 0.0) {
        return {1.0, 0.0, 0};
    }
    if (exponent == std::trunc(exponent) && std::abs(exponent) <= 1e6) {
        // Whole powers by repeated squaring: (2+3i)^3 is exactly -46+9i.
        Number result{1.0, 0.0, 0};
        Number base = z;
        for (long long k = static_cast<long long>(std::abs(exponent)); k > 0; k >>= 1) {
            if (k & 1) {
                result = multiply(result, base);
            }
            base = multiply(base, base);
        }
        return exponent < 0.0 ? divide(Number{1.0, 0.0, 0}, result, ok) : result;
    }
    const double modulus = std::pow(std::hypot(z.re, z.im), exponent);
    const double angle = std::atan2(z.im, z.re) * exponent;
    return {modulus * std::cos(angle), modulus * std::sin(angle), 0};
}

Number sin(const Number &z)
{
    return {std::sin(z.re) * std::cosh(z.im), std::cos(z.re) * std::sinh(z.im), 0};
}

Number cos(const Number &z)
{
    return {std::cos(z.re) * std::cosh(z.im), -std::sin(z.re) * std::sinh(z.im), 0};
}

Number sinh(const Number &z)
{
    return {std::sinh(z.re) * std::cos(z.im), std::cosh(z.re) * std::sin(z.im), 0};
}

Number cosh(const Number &z)
{
    return {std::cosh(z.re) * std::cos(z.im), std::sinh(z.re) * std::sin(z.im), 0};
}

Number tan(const Number &z, bool *ok)
{
    // tan(a+bi) = (sin 2a + i sinh 2b) / (cos 2a + cosh 2b): no cancellation
    // in the small real part that sin/cos would show.
    const double denominator = std::cos(2.0 * z.re) + std::cosh(2.0 * z.im);
    *ok = denominator != 0.0;
    return *ok ? Number{std::sin(2.0 * z.re) / denominator, std::sinh(2.0 * z.im) / denominator, 0} : Number{};
}

Number cot(const Number &z, bool *ok)
{
    // cot(a+bi) = (sin 2a - i sinh 2b) / (cosh 2b - cos 2a)
    const double denominator = std::cosh(2.0 * z.im) - std::cos(2.0 * z.re);
    *ok = denominator != 0.0;
    return *ok ? Number{std::sin(2.0 * z.re) / denominator, -std::sinh(2.0 * z.im) / denominator, 0} : Number{};
}

} // namespace QindaOffice::Calc::Complex
