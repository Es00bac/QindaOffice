// SPDX-License-Identifier: GPL-3.0-or-later
// Shared argument handling of GROUPBY and PIVOTBY (groupby_common.h, M102,
// D-118).

#include "groupby_common.h"

#include "../eval_array.h"

#include <cmath>

namespace QindaOffice::Calc::Grouping {

std::optional<Value> readFunctions(const Arg &arg, QVector<LambdaValue> *out)
{
    const auto *fn = std::get_if<LambdaValue>(&arg);
    if (fn == nullptr || !fn->closure) {
        const Value *value = std::get_if<Value>(&arg);
        return value != nullptr && isErr(*value) ? *value : Value(Err::Value);
    }
    if (fn->closure->isList()) {
        *out = fn->closure->parts;
    } else {
        out->append(*fn);
    }
    return std::nullopt;
}

bool detectHeaders(const ArrayValue &values)
{
    if (values.rows < 2 || values.cols < 1) {
        return false;
    }
    bool numberBelow = false;
    for (qint32 c = 0; c < values.cols; ++c) {
        const Value &head = values.cells.at(c);
        if (!isText(head) || toNumber(head).has_value()) {
            return false;
        }
        numberBelow = numberBelow || isNumber(values.cells.at(values.cols + c));
    }
    return numberBelow;
}

std::optional<int> readInteger(const Arg *arg, int fallback, Value *error)
{
    if (arg == nullptr) {
        return fallback;
    }
    const Value v = scalarOrValue(*arg);
    if (isErr(v)) {
        *error = v;
        return std::nullopt;
    }
    if (isBlank(v)) {
        return fallback;
    }
    const auto n = toNumber(v);
    if (!n || isText(v)) {
        *error = Err::Value;
        return std::nullopt;
    }
    return int(std::trunc(*n));
}

std::optional<Value> readHeaderMode(const EvalContext &, const Arg *arg, bool detected, HeaderMode *out)
{
    Value error;
    const std::optional<int> mode = readInteger(arg, 3, &error);
    if (!mode) {
        return error;
    }
    if (arg != nullptr && (*mode < 0 || *mode > 3)) {
        return Value(Err::Value);
    }
    // Missing: detection decides.
    const int effective = arg == nullptr ? (detected ? 3 : 0) : *mode;
    out->hasRow = effective == 1 || effective == 3;
    out->show = effective >= 2;
    return std::nullopt;
}

std::optional<Value> readSort(const EvalContext &ctx, const Arg *arg, int columns, QVector<SortKey> *out)
{
    if (arg == nullptr) {
        return std::nullopt;
    }
    ArrayValue grid;
    if (const Value failed = arrayFromArg(ctx, *arg, &grid); isErr(failed)) {
        return failed;
    }
    for (const Value &cell : std::as_const(grid.cells)) {
        if (isErr(cell)) {
            return cell;
        }
        if (isBlank(cell)) {
            continue;
        }
        const auto n = toNumber(cell);
        if (!n || isText(cell) || *n != std::trunc(*n) || *n == 0 || std::abs(*n) > columns) {
            return Value(Err::Value);
        }
        out->append({int(std::abs(*n)), *n < 0});
    }
    return std::nullopt;
}

std::optional<Value> readFilter(const EvalContext &ctx, const Arg *arg, int rows, int headerRows, QVector<bool> *keep)
{
    keep->fill(true, rows);
    if (arg == nullptr) {
        return std::nullopt;
    }
    if (const auto *value = std::get_if<Value>(arg); value != nullptr && isBlank(*value)) {
        return std::nullopt; // an omitted argument
    }
    ArrayValue grid;
    if (const Value failed = arrayFromArg(ctx, *arg, &grid); isErr(failed)) {
        return failed;
    }
    if (grid.cols != 1 && grid.rows != 1) {
        return Value(Err::Value);
    }
    qsizetype skip = 0;
    if (grid.cells.size() == rows + headerRows && headerRows > 0) {
        skip = headerRows; // the filter spans the header row too
    } else if (grid.cells.size() != rows) {
        return Value(Err::Value);
    }
    for (qint32 i = 0; i < rows; ++i) {
        const Value &cell = grid.cells.at(skip + i);
        if (isErr(cell)) {
            return cell;
        }
        const auto flag = toBool(cell);
        if (!flag || isText(cell)) {
            return Value(Err::Value);
        }
        (*keep)[i] = *flag;
    }
    return std::nullopt;
}

Value aggregate(EvalContext &ctx, const LambdaValue &fn, const QVector<Value> &group, const QVector<Value> &all)
{
    ArrayValue column{qint32(group.size()), 1, group};
    QVector<Arg> args{column};
    if (fn.closure && fn.closure->builtin == QLatin1String("PERCENTOF")) {
        args.append(ArrayValue{qint32(all.size()), 1, all});
    }
    if (!lambdaTakes(fn, args.size())) {
        return Err::Value;
    }
    const Arg result = applyLambda(fn, args, ctx);
    if (const auto *value = std::get_if<Value>(&result)) {
        return *value;
    }
    if (const auto *fnValue = std::get_if<LambdaValue>(&result)) {
        return lambdaAsValue(*fnValue);
    }
    ArrayValue grid;
    if (const Value failed = arrayFromArg(ctx, result, &grid); isErr(failed)) {
        return failed;
    }
    return grid.cells.size() == 1 ? grid.cells.first() : Value(Err::Calc); // a function must give one value
}

QString valueHeader(const LambdaValue &fn, int index, int functions, const QString &header)
{
    if (functions <= 1) {
        return header;
    }
    // Several functions over one column: say which is which.
    QString name = QStringLiteral("Function %1").arg(index + 1);
    if (fn.closure && !fn.closure->builtin.isEmpty()) {
        name = fn.closure->builtin.at(0) + fn.closure->builtin.mid(1).toLower();
    }
    return name + QStringLiteral(" of ") + header;
}

const Arg *argAt(const QVector<Arg> &args, int index)
{
    if (index >= args.size()) {
        return nullptr;
    }
    const auto *value = std::get_if<Value>(&args.at(index));
    return value != nullptr && isBlank(*value) ? nullptr : &args.at(index);
}

Value labelOf(const Value &key)
{
    return isBlank(key) ? Value(QString()) : key;
}

} // namespace QindaOffice::Calc::Grouping
