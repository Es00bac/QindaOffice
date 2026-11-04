// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Internal to calc_engine's number formats (M107, D-124): the compiled form
// of a format code — sections of tokens — and the three renderers over it
// (numbers and fractions: number_format_render.cpp, dates and times:
// number_format_date.cpp). number_format.cpp compiles, picks the section a
// value takes and calls them.

#include "value.h"

#include <QLocale>
#include <QString>
#include <QVector>

#include <optional>

namespace QindaOffice::Calc::NumFmt {

enum class Tok : quint8 {
    Literal,   // text shown as it is
    Digit0,    // 0
    DigitHash, // #
    DigitQ,    // ?
    Point,     // .
    Comma,     // , — a thousands separator, or a scaler (decided by the section)
    Percent,   // %
    Exp,       // E+ / E- (text: "E+" or "E-")
    Slash,     // the / of a fraction
    FixedDen,  // the denominator of a fraction as a number (# ?/8): `count`
    Text,      // @
    Space,     // _x: room the width of x (a space here)
    Fill,      // *x: repeat x to fill the cell (text: x)
    General,   // the word General
    // date and time
    Year,      // count 2 or 4
    Month,     // 1 … 5 (m, mm, mmm, mmmm, mmmmm)
    Day,       // 1 … 4 (d, dd, ddd, dddd)
    Hour,      // 1, 2
    Minute,    // 1, 2
    Second,    // 1, 2
    AmPm,      // text: "AM/PM" or "A/P"
    ElapsedH,  // [h] — count: the digits it is padded to
    ElapsedM,  // [m]
    ElapsedS,  // [s]
};

struct Token {
    Tok kind = Tok::Literal;
    QString text;
    int count = 1;
};

struct Condition {
    enum class Op { Lt, Le, Gt, Ge, Eq, Ne } op = Op::Gt;
    double operand = 0;
    [[nodiscard]] bool matches(double value) const;
};

// One section of a format code.
struct Section {
    QString raw;
    QVector<Token> tokens;
    std::optional<Rgb> colour;
    std::optional<Condition> condition;
    std::optional<QLocale> locale; // [$-407]: month and day names
    QString problem;               // why the section is not a valid format ("" when it is)
    bool isDate = false;
    bool isText = false;           // has an @ and no digit placeholders
    bool isGeneral = false;        // the section is the word General (and literals)
    bool hasAmPm = false;
    // Numbers: derived from the tokens by analyse().
    int scaleCommas = 0;           // trailing commas: ÷ 1000 each
    int percents = 0;
    bool thousands = false;        // a comma between digit placeholders: group by 3
    bool scientific = false;
    bool fraction = false;
    int subSecondDigits = 0;       // dates: .0 / .00 / .000 after the seconds
};

[[nodiscard]] Section compileSection(const QString &raw);
// Splits a code into its sections on the ';'s outside quotes and brackets.
[[nodiscard]] QStringList splitSections(const QString &code);

struct Rendered {
    QString text;
    int fillAt = -1;
    QChar fillChar;
};

// A non-negative number through a number section (sign handled by the
// caller; `negative` only matters for rounding to −0). Fractions and
// scientific notation included.
[[nodiscard]] Rendered renderNumber(const Section &section, double magnitude, bool negative);
// A serial through a date / time section.
[[nodiscard]] Rendered renderDate(const Section &section, double serial);
// Excel's General: the shortest text of the number (callers keep the older
// 11-digit rule).
[[nodiscard]] QString generalText(double value);

// The default palette's entry for [ColorN] (N 1 … 56); nullopt outside.
[[nodiscard]] std::optional<Rgb> paletteColour(int n);

} // namespace QindaOffice::Calc::NumFmt
