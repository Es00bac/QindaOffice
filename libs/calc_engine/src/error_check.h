// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Excel's background error checking (M104, D-121): the nine rules of File ▸
// Options ▸ Formulas ▸ Error Checking Rules applied to a cell or a sheet —
// what the green triangle in a cell's corner says and what Formulas ▸ Error
// Checking steps through — with the message and the help text of each and the
// fixes Excel offers (convert to number, copy the formula from the cell
// above, …) as the new cell input they would enter.
//
// AGENT-CONTRACT (with apps/qindacalc calc_formulas_errors.cpp and the grid's
// indicator overlay): the verdict is a function of the workbook alone — the
// rules' on/off state comes from ErrorCheckOptions (a workbook-session
// setting, Excel's default: every rule but "Formulas referring to empty
// cells"), and the cells Ignore Error silenced are the sheet's
// ignoredErrors. A spilled cell is its anchor's, never its own error.
//
// The rules, as implemented (Excel does not publish its algorithms):
//  EvalError           a formula whose value is an error.
//  CalculatedColumn    a cell of a table's calculated column whose formula is
//                      not the column's (or that is no formula).
//  TwoDigitYear        a text constant that reads as a date with a 2-digit
//                      year (m/d/yy, d-Mon-yy, Mon d, yy).
//  NumberAsText        a text constant that reads as a number.
//  InconsistentFormula a formula whose neighbours on both sides along a row or
//                      a column are formulas of one pattern (the same
//                      relative form) that is not its own.
//  FormulaRange        a formula that reads a one-row or one-column range whose
//                      next cell along the range holds a number the formula
//                      does not read.
//  UnlockedFormula     a formula in a cell that is not locked.
//  EmptyCellReference  a formula that reads a single cell that is empty
//                      (not as the argument of an IS function).
//  TableDataInvalid    a table cell whose value its data validation refuses.

#include "workbook.h"

#include <QList>

namespace QindaOffice::Calc {

struct ErrorCheckOptions {
    // Excel's defaults: "Formulas referring to empty cells" is off.
    bool enabled[kErrorRuleCount] = {true, true, true, true, true, true, true, false, true};
    // "Enable background error checking": false hides the indicators (the
    // Error Checking command still steps through what it finds).
    bool background = true;

    [[nodiscard]] bool isOn(ErrorRule rule) const { return enabled[int(rule)]; }
    void set(ErrorRule rule, bool on) { enabled[int(rule)] = on; }
    bool operator==(const ErrorCheckOptions &other) const
    {
        for (int i = 0; i < kErrorRuleCount; ++i) {
            if (enabled[i] != other.enabled[i]) {
                return false;
            }
        }
        return background == other.background;
    }
};

struct CellError {
    qint32 sheet = 0;
    CellAddr cell;
    ErrorRule rule = ErrorRule::EvalError;
};

// The rules the cell breaks and Ignore Error has not silenced, in rule order.
[[nodiscard]] QList<ErrorRule> errorsAt(const Workbook &book, qint32 sheet, const CellAddr &addr,
                                        const ErrorCheckOptions &options);
// Every error of the sheet, row by row.
[[nodiscard]] QList<CellError> checkSheet(const Workbook &book, qint32 sheet, const ErrorCheckOptions &options);

// "Divide by Zero Error", "Number Stored as Text", … : the dialog's title
// line for the rule (for EvalError, by the error value the cell shows).
[[nodiscard]] QString errorTitle(ErrorRule rule, const Value &shown = {});
// The sentence under it: what is wrong with the cell.
[[nodiscard]] QString errorMessage(ErrorRule rule, const Value &shown = {});
// Help on this error: what it means and how to put it right.
[[nodiscard]] QString errorHelp(ErrorRule rule, const Value &shown = {});
// The rule's name in the options list ("Numbers formatted as text or preceded by an apostrophe").
[[nodiscard]] QString errorRuleName(ErrorRule rule);

// The fixes. Each returns the input to enter in the cell (a formula with its
// "=", or a number's text), or an empty string when the fix does not apply.
// Convert to Number.
[[nodiscard]] QString convertToNumberInput(const Workbook &book, qint32 sheet, const CellAddr &addr);
// Convert XX to 19XX (century 19) or 20XX (century 20).
[[nodiscard]] QString convertTwoDigitYearInput(const Workbook &book, qint32 sheet, const CellAddr &addr, int century);
// Copy Formula from Above / Left / Right / Below: `from` is the neighbour's
// offset, (-1, 0) above.
[[nodiscard]] QString copyFormulaInput(const Workbook &book, qint32 sheet, const CellAddr &addr, int rowOffset, int colOffset);
// Update Formula to Include Cells: the formula with the ranges it omits
// widened over the adjacent numbers.
[[nodiscard]] QString includeAdjacentCellsInput(const Workbook &book, qint32 sheet, const CellAddr &addr);
// Restore to Calculated Column Formula.
[[nodiscard]] QString calculatedColumnInput(const Workbook &book, qint32 sheet, const CellAddr &addr);

} // namespace QindaOffice::Calc
