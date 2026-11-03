// SPDX-License-Identifier: GPL-3.0-or-later
// IF, IFS, IFERROR, IFNA, CHOOSE and SWITCH evaluate only the argument they
// return (M102, D-118).
//
// AGENT-NOTE: the registry versions of these functions receive every
// argument already worked out, which is invisible until a LAMBDA calls
// itself: IF(n<=0, 0, n+SUMTO(n-1)) worked out SUMTO(n-1) on the way down
// no matter what n was, so a recursive function never reached its base case
// — and FIB(n-1)+FIB(n-2) under an IF branched without end. Excel evaluates
// lazily, and a recursive LAMBDA depends on it.
//
// The lazy path handles the case where the deciding argument is ONE value.
// When it holds several cells (IF(A1:A3>1, …) in a dynamic-array formula)
// the call is lifted over the array, which needs every branch as an array:
// those calls go back to the registry functions, unchanged (M69).

#include "eval_lambda.h"
#include "eval.h"
#include "eval_lift.h"

namespace QindaOffice::Calc {

namespace {

// The one value `arg` holds; false when it holds several cells.
bool oneValue(const EvalContext &ctx, const Arg &arg, Value *out)
{
    if (const auto *value = std::get_if<Value>(&arg)) {
        *out = *value;
        return true;
    }
    if (const auto *fn = std::get_if<LambdaValue>(&arg)) {
        *out = lambdaAsValue(*fn);
        return true;
    }
    if (const auto *view = std::get_if<RangeView>(&arg)) {
        if (!view->isValid()) {
            *out = Err::Ref;
            return true;
        }
        if (view->isUnion()) {
            *out = Err::Value;
            return true;
        }
        if (view->range.cellCount() != 1) {
            return false;
        }
        *out = ctx.host->cellValue(view->sheet, view->range.topLeft.row, view->range.topLeft.col);
        return true;
    }
    const auto &array = std::get<ArrayValue>(arg);
    if (array.cells.size() != 1) {
        return false;
    }
    *out = array.cells.first();
    return true;
}

bool lazyIf(const NodePtr &node, EvalContext &ctx, Arg *out)
{
    const qsizetype count = node->args.size();
    if (count < 2 || count > 3) {
        return false;
    }
    Value condition;
    if (!oneValue(ctx, evalArg(node->args.at(0), ctx), &condition)) {
        return false;
    }
    if (isErr(condition)) {
        *out = condition;
        return true;
    }
    const auto truth = toBool(condition);
    if (!truth.has_value()) {
        *out = Err::Value;
    } else if (*truth) {
        *out = evalArg(node->args.at(1), ctx);
    } else {
        *out = count > 2 ? evalArg(node->args.at(2), ctx) : Arg(Value(false));
    }
    return true;
}

// IFERROR (any error) and IFNA (#N/A only).
bool lazyIfError(const NodePtr &node, EvalContext &ctx, bool naOnly, Arg *out)
{
    if (node->args.size() != 2) {
        return false;
    }
    Value value;
    if (!oneValue(ctx, evalArg(node->args.at(0), ctx), &value)) {
        return false;
    }
    const bool caught = naOnly ? (std::holds_alternative<Err>(value) && std::get<Err>(value) == Err::NA) : isErr(value);
    *out = caught ? evalArg(node->args.at(1), ctx) : Arg(value);
    return true;
}

bool lazyIfs(const NodePtr &node, EvalContext &ctx, Arg *out)
{
    const qsizetype count = node->args.size();
    if (count < 2) {
        return false;
    }
    for (qsizetype i = 0; i + 1 < count; i += 2) {
        Value condition;
        if (!oneValue(ctx, evalArg(node->args.at(i), ctx), &condition)) {
            return false;
        }
        const auto truth = toBool(condition);
        if (truth.has_value() && *truth) {
            *out = evalArg(node->args.at(i + 1), ctx);
            return true;
        }
    }
    *out = Err::NA;
    return true;
}

bool lazyChoose(const NodePtr &node, EvalContext &ctx, Arg *out)
{
    const qsizetype count = node->args.size();
    if (count < 2) {
        return false;
    }
    Value selector;
    if (!oneValue(ctx, evalArg(node->args.at(0), ctx), &selector)) {
        return false;
    }
    const auto index = toNumber(selector);
    if (!index.has_value() || int(*index) < 1 || int(*index) > count - 1) {
        *out = Err::Value;
        return true;
    }
    *out = evalArg(node->args.at(int(*index)), ctx);
    return true;
}

bool lazySwitch(const NodePtr &node, EvalContext &ctx, Arg *out)
{
    const qsizetype count = node->args.size();
    if (count < 3) {
        return false;
    }
    Value target;
    if (!oneValue(ctx, evalArg(node->args.at(0), ctx), &target)) {
        return false;
    }
    if (isErr(target)) {
        *out = target;
        return true;
    }
    for (qsizetype i = 1; i + 1 < count; i += 2) {
        Value candidate;
        if (!oneValue(ctx, evalArg(node->args.at(i), ctx), &candidate)) {
            return false;
        }
        if (compareValues(target, candidate) == 0) {
            *out = evalArg(node->args.at(i + 1), ctx);
            return true;
        }
    }
    // An even number of arguments after the first leaves a default.
    *out = (count - 1) % 2 == 1 ? evalArg(node->args.last(), ctx) : Arg(Value(Err::NA));
    return true;
}

} // namespace

bool evalLazyCall(const NodePtr &node, EvalContext &ctx, Arg *out)
{
    const QString &name = node->text;
    if (name.size() < 2 || name.size() > 7) {
        return false;
    }
    if (name == QLatin1String("IF")) {
        return lazyIf(node, ctx, out);
    }
    if (name == QLatin1String("IFERROR")) {
        return lazyIfError(node, ctx, false, out);
    }
    if (name == QLatin1String("IFNA")) {
        return lazyIfError(node, ctx, true, out);
    }
    if (name == QLatin1String("IFS")) {
        return lazyIfs(node, ctx, out);
    }
    if (name == QLatin1String("CHOOSE")) {
        return lazyChoose(node, ctx, out);
    }
    if (name == QLatin1String("SWITCH")) {
        return lazySwitch(node, ctx, out);
    }
    return false;
}

} // namespace QindaOffice::Calc
