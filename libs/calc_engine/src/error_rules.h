// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Excel's error-checking rules and the errors a sheet is told to ignore
// (M104, D-121). The rules are the nine of File ▸ Options ▸ Formulas ▸ Error
// Checking Rules, in the order the file's <ignoredError> attributes and the
// dialog list them; error_check.h applies them.
//
// AGENT-CONTRACT (with libs/calc_io xlsx_formulas.cpp): the bit of a rule in
// IgnoredError::rules is its enum value, and each rule's attribute on
// <ignoredError> is named in errorRuleAttribute(): evalError,
// calculatedColumn, twoDigitTextYear, numberStoredAsText, formula,
// formulaRange, unlockedFormula, emptyCellReference, listDataValidation.

#include "value.h"

#include <QList>
#include <QString>

namespace QindaOffice::Calc {

enum class ErrorRule : quint8 {
    EvalError,          // a formula that results in an error
    CalculatedColumn,   // an inconsistent calculated column formula in a table
    TwoDigitYear,       // a text date with a 2-digit year
    NumberAsText,       // a number stored as text, or preceded by an apostrophe
    InconsistentFormula, // a formula that differs from the ones around it
    FormulaRange,       // a formula that omits adjacent cells
    UnlockedFormula,    // an unlocked cell holding a formula
    EmptyCellReference, // a formula that refers to empty cells
    TableDataInvalid,   // data in a table that its validation refuses
};
inline constexpr int kErrorRuleCount = 9;

// The attribute <ignoredError> names the rule with.
[[nodiscard]] inline const char *errorRuleAttribute(ErrorRule rule)
{
    static const char *const names[kErrorRuleCount] = {
        "evalError",    "calculatedColumn", "twoDigitTextYear", "numberStoredAsText", "formula",
        "formulaRange", "unlockedFormula",  "emptyCellReference", "listDataValidation"};
    return names[int(rule)];
}

// A <ignoredError>: the cells it covers (the sqref's ranges) and the rules
// it silences there.
struct IgnoredError {
    QList<CellRange> ranges;
    quint16 rules = 0; // bit i: ErrorRule(i)

    [[nodiscard]] bool covers(const CellAddr &addr, ErrorRule rule) const
    {
        if ((rules & (1u << int(rule))) == 0) {
            return false;
        }
        for (const CellRange &range : ranges) {
            if (range.contains(addr)) {
                return true;
            }
        }
        return false;
    }
    bool operator==(const IgnoredError &) const = default;
};

} // namespace QindaOffice::Calc
