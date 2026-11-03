// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Evaluate Formula's engine (M104, D-121): a formula worked out one part at a
// time — the part Excel underlines is the next one to evaluate: a reference
// (its value), an operator or a function once its operands are values — with
// the formula shown as it stands, the parts already worked out replaced by
// their values.
//
// AGENT-CONTRACT (the equality Evaluate Formula stands on): every step's value
// is what the REAL evaluator (evalNode / evalArg) answers for that part in the
// scope it sits in — LET names, the formula's array mode — never a second
// implementation, and the part that finishes the formula is the whole tree,
// evaluated as the cell's recalculation evaluates it. So the last step's value
// is the cell's value (tst_calc_evalsteps runs a corpus of formulas, LAMBDA,
// LET, arrays and errors among them, and compares).
//
// What a step is, by node:
//  - a number, text, boolean, error or array constant, an omitted argument:
//    nothing to do (already a value);
//  - a cell or range reference, a name, a structured reference: one step;
//  - an operator or a call: after its operands (arguments, left to right);
//    IF, IFS, IFERROR, IFNA, CHOOSE and SWITCH work out only the argument they
//    return (the real evaluator's laziness), so the others stay as written;
//  - a range operator (A1:B2, a union, an intersection) and a LAMBDA
//    definition: one step each, their operands not stepped;
//  - LET: its values in order, then its calculation, with the names bound;
//  - an argument a function takes as a reference (ROW, COLUMN, …) is not
//    stepped.
// Step In enters the formula of the cell the next part refers to (a one-cell
// reference to a cell that holds a formula); Step Out finishes that formula
// and returns its value to the one that called it.

#include "workbook.h"

#include <QList>
#include <QString>

#include <memory>
#include <vector>

namespace QindaOffice::Calc {

class EvalSteps {
public:
    struct View {
        QString text;                 // "=SUM({1;2;3})+A1": the formula as it stands
        int underlineStart = -1;      // the part to evaluate next, in `text`
        int underlineLength = 0;
        bool finished = false;        // nothing left: `text` is the result
        bool canStepIn = false;
        bool canStepOut = false;
        QString where;                // "Sheet1!$B$2": the cell whose formula this is (Excel's Reference box)
        int depth = 0;                // 0: the formula the dialog opened on
        QString result;               // the value text when finished
    };

    // Starts on the formula in (sheet, at); null when the cell holds none.
    [[nodiscard]] static std::unique_ptr<EvalSteps> forCell(const Workbook &book, qint32 sheet, const CellAddr &at);
    ~EvalSteps();

    [[nodiscard]] View view() const;
    // Evaluates the underlined part; false when the formula is finished.
    bool evaluate();
    bool stepIn();
    bool stepOut();
    // Back to the formula as written, at depth 0.
    void restart();

    // The value of the formula (or of the one stepped into) once finished: the
    // value the cell takes — the first element of an array. Meaningful only
    // when view().finished.
    [[nodiscard]] Value result() const;
    // Evaluates every remaining part of the formula shown; returns its value.
    Value runToEnd();
    // How many evaluate() calls the formula shown has had.
    [[nodiscard]] int stepsTaken() const;

private:
    struct Frame;
    explicit EvalSteps(const Workbook &book);
    [[nodiscard]] Frame makeFrame(qint32 sheet, const CellAddr &at, const NodePtr &ast, bool dynamic) const;

    const Workbook &m_book;
    std::unique_ptr<std::vector<Frame>> m_frames; // pimpl: Frame holds the evaluator's types
};

// A value as Evaluate Formula shows it: numbers as typed, text in quotes,
// TRUE / FALSE, errors, an array as {1,2;3,4} (cut after a few dozen).
[[nodiscard]] QString evaluationText(const Value &value);
// The same for a worked-out argument: a range reads as the array of its
// values.
[[nodiscard]] QString evaluationText(const Arg &arg, const Workbook &book);

} // namespace QindaOffice::Calc
