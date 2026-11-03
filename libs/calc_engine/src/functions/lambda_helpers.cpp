// SPDX-License-Identifier: GPL-3.0-or-later
// LAMBDA's helper functions (M102, D-118): MAP, REDUCE, SCAN, BYROW, BYCOL
// and MAKEARRAY. Each takes a function as its last argument — a LAMBDA, or
// the bare name of a worksheet function (BYROW(A1:C3, SUM)) — and applies
// it through applyLambda, so a LAMBDA with the wrong number of parameters is
// #VALUE! and a runaway recursion #NUM!, as in a direct call.
//
// Semantics follow Microsoft's documentation of each function:
//  * MAP walks arrays of one shape (a single value stretches) and returns
//    an array of that shape; BYROW (BYCOL) hands the function each row
//    (column) and returns one value per row (column); SCAN is REDUCE that
//    keeps every intermediate accumulator; MAKEARRAY calls the function
//    with the 1-based row and column of every element.
//  * The function must return ONE value for MAP, SCAN, BYROW, BYCOL and
//    MAKEARRAY — an array there would be an array inside an array, which
//    Excel cannot hold: that element is #CALC!. REDUCE's accumulator may
//    be anything (REDUCE("", A1:A9, LAMBDA(a, v, VSTACK(a, v))) builds an
//    array), and an initial value is optional: without one the first
//    element starts the accumulation.
//  * Arrays are walked row by row. An error from the function is the
//    element's value; the walk does not stop.

#include "functions.h"

#include "../eval_array.h"
#include "../eval_lambda.h"

#include <cmath>

namespace QindaOffice::Calc {

namespace {

// The most elements one helper builds (the same ceiling a lifted call has).
constexpr qint64 kMaxElements = qint64(1) << 20;

// The one value a function's result stands for as an element of an array:
// a value, a one-cell reference or array; anything bigger (or a function)
// cannot be nested, #CALC!.
Value elementOf(const EvalContext &ctx, const Arg &result)
{
    if (const auto *value = std::get_if<Value>(&result)) {
        return *value;
    }
    if (const auto *fn = std::get_if<LambdaValue>(&result)) {
        return lambdaAsValue(*fn);
    }
    ArrayValue grid;
    if (const Value failed = arrayFromArg(ctx, result, &grid); isErr(failed)) {
        return failed;
    }
    return grid.cells.size() == 1 ? grid.cells.first() : Value(Err::Calc);
}

Arg arrayResult(ArrayValue grid)
{
    if (grid.cells.isEmpty()) {
        return Value(Err::Calc);
    }
    return grid.isSingleCell() ? Arg(grid.cells.first()) : Arg(std::move(grid));
}

// MAP(array1, [array2, …], lambda)
Arg map(EvalContext &ctx, const QVector<Arg> &args)
{
    Value error;
    const LambdaValue *fn = callableArg(args.last(), &error);
    if (fn == nullptr) {
        return error;
    }
    const qsizetype count = args.size() - 1;
    if (!lambdaTakes(*fn, count)) {
        return Value(Err::Value); // the function wants a different number of arrays
    }
    QVector<ArrayValue> grids(count);
    qint32 rows = 1;
    qint32 cols = 1;
    for (qsizetype i = 0; i < count; ++i) {
        if (const Value failed = arrayFromArg(ctx, args.at(i), &grids[i]); isErr(failed)) {
            return failed;
        }
        if (grids.at(i).cells.isEmpty()) {
            return Value(Err::Calc);
        }
        const bool single = grids.at(i).isSingleCell();
        if (!single && (rows > 1 || cols > 1) && (grids.at(i).rows != rows || grids.at(i).cols != cols)) {
            return Value(Err::Value); // arrays of different shapes
        }
        if (!single) {
            rows = grids.at(i).rows;
            cols = grids.at(i).cols;
        }
    }
    if (qint64(rows) * cols > kMaxElements) {
        return Value(Err::Value);
    }
    ArrayValue out{rows, cols, {}};
    out.cells.reserve(rows * cols);
    for (qint32 k = 0; k < rows * cols; ++k) {
        QVector<Arg> given;
        for (const ArrayValue &grid : std::as_const(grids)) {
            given.append(grid.isSingleCell() ? grid.cells.first() : grid.cells.at(k));
        }
        out.cells.append(elementOf(ctx, applyLambda(*fn, given, ctx)));
    }
    return arrayResult(out);
}

// REDUCE([initial_value], array, lambda) and SCAN: `keep` collects every
// accumulator into an array shaped like the input.
Arg accumulate(EvalContext &ctx, const QVector<Arg> &args, bool keep)
{
    Value error;
    const LambdaValue *fn = callableArg(args.last(), &error);
    if (fn == nullptr) {
        return error;
    }
    if (!lambdaTakes(*fn, 2)) {
        return Value(Err::Value);
    }
    const bool hasInitial = args.size() == 3;
    ArrayValue grid;
    if (const Value failed = arrayFromArg(ctx, args.at(hasInitial ? 1 : 0), &grid); isErr(failed)) {
        return failed;
    }
    if (qint64(grid.cells.size()) > kMaxElements) {
        return Value(Err::Value);
    }
    qsizetype first = 0;
    Arg acc;
    if (hasInitial) {
        acc = args.at(0);
    } else if (!grid.cells.isEmpty()) {
        acc = grid.cells.first();
        first = 1;
    } else {
        return Value(Err::Calc); // nothing to start from
    }
    ArrayValue steps{grid.rows, grid.cols, {}};
    if (keep && !hasInitial && !grid.cells.isEmpty()) {
        steps.cells.append(elementOf(ctx, acc)); // SCAN without an initial value: the first element stands as it is
    }
    for (qsizetype k = first; k < grid.cells.size(); ++k) {
        acc = applyLambda(*fn, QVector<Arg>{acc, grid.cells.at(k)}, ctx);
        if (keep) {
            steps.cells.append(elementOf(ctx, acc));
        }
    }
    if (keep) {
        return arrayResult(steps);
    }
    return acc;
}

// BYROW(array, lambda) and BYCOL: one call per row (column), the line handed
// over as an array.
Arg byLine(EvalContext &ctx, const QVector<Arg> &args, bool rows)
{
    Value error;
    const LambdaValue *fn = callableArg(args.last(), &error);
    if (fn == nullptr) {
        return error;
    }
    if (!lambdaTakes(*fn, 1)) {
        return Value(Err::Value);
    }
    ArrayValue grid;
    if (const Value failed = arrayFromArg(ctx, args.at(0), &grid); isErr(failed)) {
        return failed;
    }
    if (grid.cells.isEmpty()) {
        return Value(Err::Calc);
    }
    const qint32 lines = rows ? grid.rows : grid.cols;
    ArrayValue out{rows ? lines : 1, rows ? 1 : lines, {}};
    for (qint32 line = 0; line < lines; ++line) {
        ArrayValue part{rows ? 1 : grid.rows, rows ? grid.cols : 1, {}};
        for (qint32 i = 0; i < (rows ? grid.cols : grid.rows); ++i) {
            part.cells.append(rows ? grid.cells.at(line * grid.cols + i) : grid.cells.at(i * grid.cols + line));
        }
        out.cells.append(elementOf(ctx, applyLambda(*fn, QVector<Arg>{part.isSingleCell() ? Arg(part.cells.first()) : Arg(part)}, ctx)));
    }
    return arrayResult(out);
}

// MAKEARRAY(rows, cols, lambda)
Arg makeArray(EvalContext &ctx, const QVector<Arg> &args)
{
    Value error;
    const LambdaValue *fn = callableArg(args.at(2), &error);
    if (fn == nullptr) {
        return error;
    }
    if (!lambdaTakes(*fn, 2)) {
        return Value(Err::Value);
    }
    const Value rowsValue = scalarOrValue(args.at(0));
    const Value colsValue = scalarOrValue(args.at(1));
    if (isErr(rowsValue)) {
        return rowsValue;
    }
    if (isErr(colsValue)) {
        return colsValue;
    }
    const auto rows = toNumber(rowsValue);
    const auto cols = toNumber(colsValue);
    if (!rows || !cols || *rows < 1 || *cols < 1) {
        return Value(Err::Value);
    }
    if (std::trunc(*rows) * std::trunc(*cols) > double(kMaxElements)) {
        return Value(Err::Num);
    }
    ArrayValue out{qint32(*rows), qint32(*cols), {}};
    out.cells.reserve(out.rows * out.cols);
    for (qint32 r = 1; r <= out.rows; ++r) {
        for (qint32 c = 1; c <= out.cols; ++c) {
            out.cells.append(elementOf(ctx, applyLambda(*fn, QVector<Arg>{Value(double(r)), Value(double(c))}, ctx)));
        }
    }
    return arrayResult(out);
}

} // namespace

void registerLambdaFunctions(QHash<QString, FunctionSpec> &r)
{
    r.insert(QStringLiteral("MAP"), FunctionSpec{2, 254, false, map});
    r.insert(QStringLiteral("REDUCE"), FunctionSpec{2, 3, false, [](EvalContext &ctx, const QVector<Arg> &args) -> Arg {
                                                        return accumulate(ctx, args, false);
                                                    }});
    r.insert(QStringLiteral("SCAN"), FunctionSpec{2, 3, false, [](EvalContext &ctx, const QVector<Arg> &args) -> Arg {
                                                      return accumulate(ctx, args, true);
                                                  }});
    r.insert(QStringLiteral("BYROW"), FunctionSpec{2, 2, false, [](EvalContext &ctx, const QVector<Arg> &args) -> Arg {
                                                       return byLine(ctx, args, true);
                                                   }});
    r.insert(QStringLiteral("BYCOL"), FunctionSpec{2, 2, false, [](EvalContext &ctx, const QVector<Arg> &args) -> Arg {
                                                       return byLine(ctx, args, false);
                                                   }});
    r.insert(QStringLiteral("MAKEARRAY"), FunctionSpec{3, 3, false, makeArray});
}

} // namespace QindaOffice::Calc
