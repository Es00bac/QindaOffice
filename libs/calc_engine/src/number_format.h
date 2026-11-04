// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Number-format compiler and formatter (plan section 7.2): Excel-style
// format codes with up to four sections (pos;neg;zero;text), digit tokens
// (0 # ?) with the literals between them, decimal/thousands separators and
// scalers, percent, scientific and engineering notation, fractions (# ?/?,
// # ??/16), conditions ([>=1000]), colours ([Red], [Color 5]), locale and
// currency tags ([$-407], [$€-2]), spacing (_) and fill (*), literals,
// escapes, and date/time patterns (including [h]:mm:ss, AM/PM, .000).
// Dates use the 1900 serial system (serial 0 = 1899-12-30).
//
// M107 (D-124): the formatter is the whole of Excel's code grammar, which the
// Format Cells dialog needs (a live Sample for every category, Special's zip
// code, phone and social security formats, Accounting's alignment) and its
// Type field validates with problem(). The number rendering of the 15
// significant digits Excel keeps, the section choice with conditions and
// the General rule are described in number_format_internal.h.
// Separators are the en-US ones ('.' and ','); a locale tag changes month
// and day names and the currency text, not the separators.

#include "value.h"

#include <memory>
#include <vector>

namespace QindaOffice::Calc {

namespace NumFmt {
struct Section;
}

struct FormattedText {
    QString text;
    std::optional<Rgb> colour; // set when the section carries a colour token
    // M107: where a "*x" repeat-fill sits in `text` (-1: none) and the
    // character to repeat. The painter lays the text before the fill at the
    // cell's left edge and the rest at its right (Accounting's "$ … 1,234").
    int fillAt = -1;
    QChar fillChar;
};

class NumberFormat {
public:
    NumberFormat();
    explicit NumberFormat(const QString &code);

    [[nodiscard]] bool isValid() const { return m_valid; }
    [[nodiscard]] QString code() const { return m_code; }
    // General form: up to 11 significant characters, scientific beyond.
    [[nodiscard]] bool isGeneral() const;
    // M107: "" when Excel would accept the code, else why not (the Type
    // field of Format Cells ▸ Number ▸ Custom). Rendering stays lenient.
    [[nodiscard]] QString problem() const;
    // The first section is a date or time.
    [[nodiscard]] bool isDateTime() const;

    [[nodiscard]] FormattedText format(const Value &value) const;
    [[nodiscard]] FormattedText formatNumber(double number) const;
    [[nodiscard]] FormattedText formatText(const QString &text) const;
    // The number as this format shows it, for Excel's "Set precision as
    // displayed" (M104, D-121): rounded to the section's decimal places
    // (after a percent's x100), half away from zero on the 15 significant
    // digits Excel keeps. A date-only format shows whole days; General,
    // scientific, time and text formats are returned unchanged.
    [[nodiscard]] double roundedToDisplay(double number) const;

    // Built-in xlsx numFmtId 0-49 table lookup (plan section 7.2).
    [[nodiscard]] static QString builtinCode(int numFmtId);

private:
    void compile(const QString &code);

    QString m_code;
    bool m_valid = false;
    // The sections (1 … 4); shared so a format copies cheaply.
    std::shared_ptr<const std::vector<NumFmt::Section>> m_sections;
};

// Convenience used by TEXT() and the view.
[[nodiscard]] FormattedText formatWithCode(const Value &value, const QString &code);

} // namespace QindaOffice::Calc
