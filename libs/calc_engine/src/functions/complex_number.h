// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Complex numbers in Excel's text form for the IM* functions (M100, D-116):
// "3+4i", "-2.5j", "i", "1E-3+2E2i". The imaginary unit is a lower-case i or
// j and stays whatever the caller used; there are no spaces and no other
// spelling. Numbers go back to text with 15 significant digits, as Excel
// writes them, and a part that is exactly zero is left out ("12i", "5").
//
// AGENT-CONTRACT: Excel keeps the unit of its inputs: a result is written
// with the unit of its arguments, i by default, and two arguments with
// different units are #VALUE! (Complex::merge reports it).

#include <QString>

#include <optional>

namespace QindaOffice::Calc::Complex {

struct Number {
    double re = 0.0;
    double im = 0.0;
    char unit = 0; // 'i', 'j', or 0 when the text carried no imaginary part

    [[nodiscard]] bool isZero() const { return re == 0.0 && im == 0.0; }
    [[nodiscard]] bool isFinite() const;
};

// The number a text spells, or nullopt when it is not a complex number (the
// functions answer #NUM!).
[[nodiscard]] std::optional<Number> parse(const QString &text);

// 15 significant digits, upper-case E, no trailing zeros: "1.5", "1E-05".
[[nodiscard]] QString numberText(double value);

// The text of re + im*unit (unit 0 means 'i').
[[nodiscard]] QString format(double re, double im, char unit);

// The unit two operands agree on; false when they use both i and j.
[[nodiscard]] bool merge(char a, char b, char *out);

// Operations; every result is checked by the caller with isFinite().
[[nodiscard]] Number multiply(const Number &a, const Number &b);
// Divisor zero is reported by `ok`.
[[nodiscard]] Number divide(const Number &a, const Number &b, bool *ok);
[[nodiscard]] Number exp(const Number &z);
[[nodiscard]] Number ln(const Number &z, bool *ok);
[[nodiscard]] Number sqrt(const Number &z);
[[nodiscard]] Number power(const Number &z, double exponent, bool *ok);
[[nodiscard]] Number sin(const Number &z);
[[nodiscard]] Number cos(const Number &z);
[[nodiscard]] Number sinh(const Number &z);
[[nodiscard]] Number cosh(const Number &z);
// tan and cot; `ok` is false where the denominator is zero.
[[nodiscard]] Number tan(const Number &z, bool *ok);
[[nodiscard]] Number cot(const Number &z, bool *ok);

} // namespace QindaOffice::Calc::Complex
