// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Text matching and the menu words of AutoFilter (M108, D-125): Excel's
// wildcards (? any one character, * any run, ~ makes the next ? * or ~
// literal), and the way its Text, Number and Date Filters menu choices —
// Equals, Begins With, Contains, Between … — are stored as the one or two
// <customFilter> conditions of a column, and read back from them for the
// Custom AutoFilter dialog.
//
// Qt Core only.

#include "filter_model.h"

#include <QString>

#include <optional>

namespace QindaOffice::Calc {

// Whole-string, case-insensitive match of `text` against an Excel pattern.
[[nodiscard]] bool wildcardMatch(const QString &pattern, const QString &text);
// True when the pattern has an unescaped ? or *.
[[nodiscard]] bool hasWildcards(const QString &pattern);
// `text` made literal for a pattern: ? * ~ escaped with ~.
[[nodiscard]] QString escapeWildcards(const QString &text);

// The operators of the Custom AutoFilter dialog, in Excel's order of
// appearance there (the dialog's drop-downs list them in this order).
enum class CustomChoice : quint8 {
    Equals,
    DoesNotEqual,
    GreaterThan,
    GreaterThanOrEqual,
    LessThan,
    LessThanOrEqual,
    BeginsWith,
    DoesNotBeginWith,
    EndsWith,
    DoesNotEndWith,
    Contains,
    DoesNotContain,
};
inline constexpr int kCustomChoiceCount = 12;

// The condition a dialog row (an operator and what the user typed) stands
// for. A number typed for a comparison is stored as its digits, a pattern
// for begins / ends / contains with the user's own wildcards escaped.
[[nodiscard]] FilterCustom customFromChoice(CustomChoice choice, const QString &operand);
// The row a condition shows as; a pattern that is only "x*", "*x" or "*x*"
// reads as Begins With, Ends With or Contains.
struct CustomRow {
    CustomChoice choice = CustomChoice::Equals;
    QString operand;
};
[[nodiscard]] CustomRow customRowOf(const FilterCustom &custom);

// Excel's wording of a choice ("equals", "does not begin with" …).
[[nodiscard]] QString customChoiceText(CustomChoice choice);

} // namespace QindaOffice::Calc
