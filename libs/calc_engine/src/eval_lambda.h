// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// LAMBDA (M102, D-118): Excel 365's functions as values.
//
//   LAMBDA(x, y, body)        a callable: parameters (an optional one is
//                             written [y]) and a calculation, closed over
//                             the LET / LAMBDA names in scope where it is
//                             written (lexical scope)
//   LAMBDA(x, x+1)(3)         applied at once (a call applied to the value
//                             of an expression — Node call "(CALL)")
//   f(3)                      f a LET name or a LAMBDA parameter holding one
//   MYFN(3)                   MYFN a defined name whose body is a LAMBDA
//                             (Excel's Name Manager LAMBDA); it may call
//                             itself, to kMaxLambdaDepth
//   BYROW(A1:C3, SUM)         an eta-reduced worksheet function is a
//                             callable too (LambdaClosure::builtin)
//   ISOMITTED(y)              TRUE for an optional parameter left out
//
// AGENT-NOTE: a LambdaValue is an Arg alternative, never a cell Value: it
// exists only while a formula is evaluated, like ArrayValue. Anything that
// needs a value out of one gets #CALC! (lambdaAsValue) — what Excel shows
// in a cell holding an uncalled LAMBDA — and #NAME? for an eta-reduced
// worksheet function used as a value, as `=SUM` alone is in Excel.
//
// AGENT-GUARD: every place that turns an Arg into a Value or an array must
// answer a LambdaValue (scalarFromArg, scalarOrValue, arrayFromArg,
// flatArgValues, sparseArgValues, implicitIntersection, applySpill):
// std::get<Value> on one throws. They all go through lambdaAsValue.

#include "functions/functions.h"
#include "parser.h"

namespace QindaOffice::Calc {

// How many LAMBDA applications may enclose one another before the call
// answers #NUM! (Excel's recursion limit is of this order). The depth is not
// the only guard: applyLambda also stops when the applications have used
// more than 4 MB of the thread's stack (eval_lambda.cpp), whichever comes
// first. tst_calc_lambda recurses past both on a shrunken stack.
constexpr int kMaxLambdaDepth = 1024;

// The call node that applies the value of an expression: args[0] is the
// callee, the rest are the arguments. A name the lexer cannot produce, so
// it never collides with a function or a defined name. Printed as
// callee(args), written to files the same way.
inline constexpr QLatin1String kInvokeName("(CALL)");

struct LambdaClosure {
    QStringList params;                  // upper-case, in call order
    QVector<bool> optional;              // per parameter: written [name]
    NodePtr body;                        // the calculation
    QHash<QString, Arg> captured;        // LET / LAMBDA names in scope where it was written
    QSet<QString> capturedOmitted;       // ... and the optional parameters of the enclosing call that were left out
    QString builtin;                     // a worksheet function by name (eta-reduced); params / body unused
    QVector<LambdaValue> parts;          // a function list (HSTACK(SUM, COUNT)): GROUPBY and PIVOTBY only
    [[nodiscard]] bool isList() const { return !parts.isEmpty(); }
};

// An argument of an application: a value, or left out (a missing argument
// in the call: f(1,) or an optional parameter never given).
struct LambdaArg {
    Arg value;
    bool omitted = false;
};

// Applies `fn` to `args` in the evaluating context's host / sheet / cell.
// #VALUE! for a wrong argument count (too few required, too many), #NUM!
// past kMaxLambdaDepth, #CALC! for a function list. The result is whatever
// the body evaluates to — a range stays a range, an array an array.
[[nodiscard]] Arg applyLambda(const LambdaValue &fn, const QVector<LambdaArg> &args, EvalContext &ctx);
// The same with every argument given (the helpers: MAP, REDUCE, …).
[[nodiscard]] Arg applyLambda(const LambdaValue &fn, const QVector<Arg> &args, EvalContext &ctx);

// A worksheet function as a callable; a null closure when `upperName` is
// not a registered function.
[[nodiscard]] LambdaValue etaLambda(const QString &upperName);
// A list of callables (HSTACK of functions).
[[nodiscard]] LambdaValue lambdaList(const QVector<LambdaValue> &parts);
// The Value a LambdaValue stands for where a value is wanted.
[[nodiscard]] Value lambdaAsValue(const LambdaValue &fn);

// The calls that are not worksheet functions: LAMBDA(...), ISOMITTED(...),
// an application "(CALL)", a call of a LET / LAMBDA name holding a LAMBDA,
// and a call of a defined name (a named LAMBDA, or #NAME?). Returns false
// for an ordinary worksheet function (and LET), which the caller evaluates.
[[nodiscard]] bool evalSpecialCall(const NodePtr &node, EvalContext &ctx, Arg *out);

// True when `node` is a call to LAMBDA.
[[nodiscard]] bool isLambdaCall(const NodePtr &node);

// An eta-reduced function name in argument position: the name of a
// worksheet function that no LET name, defined name or range shadows.
[[nodiscard]] bool etaReduced(const QString &name, Arg *out);

// What a function-valued argument of a helper is: nullptr (with the error)
// when it is not callable.
[[nodiscard]] const LambdaValue *callableArg(const Arg &arg, Value *error);
// True when `fn` can be applied to `count` arguments (a helper checks this
// up front, so a LAMBDA with the wrong parameters is one #VALUE!, not one
// per element).
[[nodiscard]] bool lambdaTakes(const LambdaValue &fn, qsizetype count);

// IF, IFS, IFERROR, IFNA, CHOOSE and SWITCH work out only the argument they
// return (eval_lazy.cpp). False — nothing evaluated that matters — when the
// deciding argument holds several cells, or the argument count is wrong:
// the registry function then lifts / reports as before.
[[nodiscard]] bool evalLazyCall(const NodePtr &node, EvalContext &ctx, Arg *out);

} // namespace QindaOffice::Calc
