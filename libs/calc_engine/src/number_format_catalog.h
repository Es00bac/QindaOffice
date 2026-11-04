// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Format Cells ▸ Number (M107, D-124): Excel's categories and what each
// means as a format code. `codeFor` writes the code a choice stands for
// (General, Number with decimals / 1000 separator / a negative style,
// Currency and Accounting with a symbol, Date and Time types per locale,
// Percentage, Fraction, Scientific, Text, Special, Custom); `choiceFor`
// reads a cell's code back into the category and options the dialog shows —
// a code that no choice writes is Custom. Both use the codes Excel itself
// writes (the ids 5–8, 14, 37–44 of the built-in table among them), so a
// round trip through the dialog leaves a file's formats as they were. The
// engine's formatter (number_format.h) renders every one of them.
//
// Separators are the en-US ones whatever the locale chosen: a locale tag
// changes month and day names and a currency's text (number_format.h).

#include "value.h"

#include <QList>
#include <QString>
#include <QStringList>

namespace QindaOffice::Calc {

enum class NumberCategory : quint8 { General, Number, Currency, Accounting, Date, Time, Percentage, Fraction, Scientific, Text, Special, Custom };

struct NumberChoice {
    NumberCategory category = NumberCategory::General;
    int decimals = 2;       // Number, Currency, Accounting, Percentage, Scientific (0 … 30)
    bool thousands = false; // Number: Use 1000 Separator
    int negative = 0;       // Number, Currency: index into negativeStyles()
    int symbol = 0;         // Currency, Accounting: index into currencySymbols()
    int type = 0;           // Date, Time, Fraction, Special: index into numberTypes()
    int locale = 0;         // Date, Time: index into dateLocales()
    QString custom;         // Custom: the code
    bool operator==(const NumberChoice &) const = default;
};

// The category's display name ("Number", "Currency", …).
[[nodiscard]] QString categoryName(NumberCategory category);
[[nodiscard]] QList<NumberCategory> allCategories();

// The code a choice stands for.
[[nodiscard]] QString codeFor(const NumberChoice &choice);
// The choice a code is: its category and options, or Custom (with the code).
[[nodiscard]] NumberChoice choiceFor(const QString &code);

// One symbol of Currency / Accounting: its menu text and the code text that
// stands for it ("" none, "\"$\"", "[$€-2]\\ " …); `suffix` puts it after
// the number (Euro 123 €).
struct CurrencySymbol {
    QString label;
    QString text;
    bool suffix = false;
};
[[nodiscard]] const QList<CurrencySymbol> &currencySymbols();

// A date locale: the menu text and the [$-LCID] tag ("" for the default).
struct DateLocale {
    QString label;
    QString tag;
};
[[nodiscard]] const QList<DateLocale> &dateLocales();

// The negative-number styles of Number and Currency, as sample texts of
// 1234.10 negated ("-1234.10", "1234.10" in red, "(1234.10)", …) for the
// options given; `red` says which are drawn red.
struct NegativeStyle {
    QString sample;
    bool red = false;
};
[[nodiscard]] QList<NegativeStyle> negativeStyles(const NumberChoice &choice);

// The types of Date, Time, Fraction and Special: their codes (for the
// choice's locale) and what each shows for `sample` (a date serial for Date
// and Time, the cell's number for Fraction, the number for Special).
struct NumberType {
    QString code;
    QString sample;
};
[[nodiscard]] QList<NumberType> numberTypes(NumberCategory category, const NumberChoice &choice, double sample);

// Excel's built-in codes for Custom's list, in Excel's order.
[[nodiscard]] QStringList builtinCustomCodes();

// What `code` shows for `value` ("" for an empty value): the Sample of the
// dialog and its lists. A text value takes the text section.
[[nodiscard]] QString sampleFor(const QString &code, const Value &value);

// A date serial the sample lists use when the cell holds no number: 3/14/2012 1:30:25 PM.
inline constexpr double kSampleSerial = 40982.562789;

} // namespace QindaOffice::Calc
