// SPDX-License-Identifier: GPL-3.0-or-later
// LAMBDA values and their application (eval_lambda.h, M102, D-118).

#include "eval_lambda.h"

#include "eval.h"
#include "eval_lift.h"
#include "eval_refs.h"

namespace QindaOffice::Calc {

using namespace EvalRefs;

namespace {

// AGENT-GUARD: kMaxLambdaDepth alone does not keep a recursive LAMBDA off
// the end of the stack — a level costs a handful of evaluator frames, and
// how many depends on the body (a debug build spends a few KB on the plainest
// IF; a body with LET, MAP and nested calls spends several times that). Each
// application therefore also measures how much stack the outermost
// application on this thread has used, and past the budget answers #NUM!
// exactly as the depth limit does. The budget leaves the rest of an 8 MB
// thread stack (the default of the main and of every Qt thread on Linux) to
// the caller.
constexpr std::ptrdiff_t kMaxLambdaStackBytes = std::ptrdiff_t(4) * 1024 * 1024;
thread_local const char *t_stackBase = nullptr;

bool stackBudgetSpent(bool outermost)
{
    const char marker = 0;
    if (outermost || t_stackBase == nullptr) {
        t_stackBase = &marker;
        return false;
    }
    const std::ptrdiff_t used = t_stackBase > &marker ? t_stackBase - &marker : &marker - t_stackBase;
    return used > kMaxLambdaStackBytes;
}

bool isCall(const NodePtr &node, QLatin1String name)
{
    return node && node->kind == Node::Kind::Call && node->text.compare(name, Qt::CaseInsensitive) == 0;
}

// LAMBDA(p1, [p2], …, calculation): a closure over the names in scope.
// A parameter is a plain name (a Name node; the optional ones carry the
// flag the parser sets for the brackets), unique, and every optional one
// comes after every required one — Excel refuses the others when the
// formula is entered; read from a file they are #VALUE! here.
Arg makeLambda(const NodePtr &node, const EvalContext &ctx)
{
    const qsizetype count = node->args.size();
    if (count < 1 || !node->args.last()) {
        return Err::Value;
    }
    auto closure = std::make_shared<LambdaClosure>();
    QSet<QString> seen;
    bool sawOptional = false;
    for (qsizetype i = 0; i + 1 < count; ++i) {
        const NodePtr &param = node->args.at(i);
        if (!param || param->kind != Node::Kind::Name) {
            return Err::Value;
        }
        const QString upper = param->text.toUpper();
        if (seen.contains(upper) || (sawOptional && !param->boolean)) {
            return Err::Value;
        }
        seen.insert(upper);
        sawOptional = sawOptional || param->boolean;
        closure->params.append(upper);
        closure->optional.append(param->boolean);
    }
    closure->body = node->args.last();
    closure->captured = ctx.locals;
    closure->capturedOmitted = ctx.omitted;
    return LambdaValue{closure};
}

Arg applyBuiltin(const QString &name, const QVector<LambdaArg> &args, EvalContext &ctx)
{
    const auto it = functionRegistry().constFind(name);
    if (it == functionRegistry().constEnd()) {
        return Err::Name;
    }
    const FunctionSpec &spec = it.value();
    if (args.size() < spec.minArgs || args.size() > spec.maxArgs) {
        return Err::Value;
    }
    QVector<Arg> plain;
    plain.reserve(args.size());
    for (const LambdaArg &arg : args) {
        plain.append(arg.omitted ? Arg(Value()) : arg.value);
    }
    return callFunction(spec, plain, ctx, nullptr);
}

// The arguments of a call written in a formula: references stay references
// (a LAMBDA parameter can hold a range, and ROW(x) / ISREF(x) see it), and
// a missing argument is left out.
QVector<LambdaArg> argumentsOf(const QVector<NodePtr> &nodes, qsizetype from, EvalContext &ctx)
{
    QVector<LambdaArg> args;
    for (qsizetype i = from; i < nodes.size(); ++i) {
        const NodePtr &node = nodes.at(i);
        RangeView view;
        if (!node || node->kind == Node::Kind::Missing) {
            args.append({Value(), true});
        } else if (refView(node, ctx, &view)) {
            args.append({view, false});
        } else {
            args.append({evalArg(node, ctx), false});
        }
    }
    return args;
}

Arg applyToCallArguments(const Arg &callee, const QVector<NodePtr> &nodes, qsizetype from, EvalContext &ctx)
{
    if (const auto *fn = std::get_if<LambdaValue>(&callee)) {
        return applyLambda(*fn, argumentsOf(nodes, from, ctx), ctx);
    }
    if (const auto *value = std::get_if<Value>(&callee); value != nullptr && isErr(*value)) {
        return *value; // an error in the callee is the call's result
    }
    return Err::Value; // calling something that is not a function
}

// A call of a defined name: the name's body is a LAMBDA, or a formula that
// evaluates to one. #NAME? for an unknown name, #VALUE! for a name that is
// not a function.
Arg callDefinedName(const NodePtr &node, EvalContext &ctx)
{
    const NodePtr body = ctx.host->nameFormula(node->text, ctx.sheet);
    if (!body) {
        // A name for a range is no function (#VALUE!); no name at all is #NAME?.
        return ctx.host->namedRange(node->text.toUpper()).has_value() ? Err::Value : Err::Name;
    }
    // A name is workbook state, not formula state: none of the caller's
    // LET names are in scope in its body, and its relative references are
    // relative to the cell using it (nameBody).
    EvalContext inner = ctx;
    inner.locals.clear();
    inner.omitted.clear();
    const NodePtr shifted = shiftNodeWrapped(body, ctx.here.row, ctx.here.col);
    Arg callee;
    if (isCall(shifted, QLatin1String("LAMBDA"))) {
        // AGENT-NOTE: no name-depth cost here. A name that calls itself
        // (a recursive LAMBDA) must be able to go deep; kMaxLambdaDepth
        // bounds it. Any other body is an ordinary formula name and keeps
        // the kMaxNameDepth guard against a name that reaches itself.
        callee = makeLambda(shifted, inner);
    } else {
        if (++inner.nameDepth > kMaxNameDepth) {
            return Err::Name;
        }
        callee = evalArg(shifted, inner);
    }
    return applyToCallArguments(callee, node->args, 0, ctx);
}

} // namespace

bool isLambdaCall(const NodePtr &node)
{
    return isCall(node, QLatin1String("LAMBDA"));
}

Value lambdaAsValue(const LambdaValue &fn)
{
    return fn.closure && !fn.closure->builtin.isEmpty() && fn.closure->parts.isEmpty() ? Value(Err::Name)
                                                                                         : Value(Err::Calc);
}

LambdaValue etaLambda(const QString &upperName)
{
    if (!functionRegistry().contains(upperName)) {
        return {};
    }
    auto closure = std::make_shared<LambdaClosure>();
    closure->builtin = upperName;
    return LambdaValue{closure};
}

LambdaValue lambdaList(const QVector<LambdaValue> &parts)
{
    auto closure = std::make_shared<LambdaClosure>();
    closure->parts = parts;
    return LambdaValue{closure};
}

bool etaReduced(const QString &name, Arg *out)
{
    const LambdaValue fn = etaLambda(name.toUpper());
    if (!fn.closure) {
        return false;
    }
    *out = fn;
    return true;
}

const LambdaValue *callableArg(const Arg &arg, Value *error)
{
    if (const auto *fn = std::get_if<LambdaValue>(&arg)) {
        return fn;
    }
    if (const auto *value = std::get_if<Value>(&arg); value != nullptr && isErr(*value)) {
        *error = *value;
    } else {
        *error = Err::Value;
    }
    return nullptr;
}

bool lambdaTakes(const LambdaValue &fn, qsizetype count)
{
    const LambdaClosure *closure = fn.closure.get();
    if (closure == nullptr || closure->isList()) {
        return false;
    }
    if (!closure->builtin.isEmpty()) {
        const auto it = functionRegistry().constFind(closure->builtin);
        return it != functionRegistry().constEnd() && count >= it->minArgs && count <= it->maxArgs;
    }
    qsizetype required = 0;
    while (required < closure->params.size() && !closure->optional.at(required)) {
        ++required;
    }
    return count >= required && count <= closure->params.size();
}

Arg applyLambda(const LambdaValue &fn, const QVector<Arg> &args, EvalContext &ctx)
{
    QVector<LambdaArg> given;
    given.reserve(args.size());
    for (const Arg &arg : args) {
        given.append({arg, false});
    }
    return applyLambda(fn, given, ctx);
}

Arg applyLambda(const LambdaValue &fn, const QVector<LambdaArg> &args, EvalContext &ctx)
{
    const LambdaClosure *closure = fn.closure.get();
    if (closure == nullptr) {
        return Err::Value;
    }
    if (closure->isList()) {
        return Err::Calc;
    }
    if (!closure->builtin.isEmpty()) {
        return applyBuiltin(closure->builtin, args, ctx);
    }
    if (ctx.lambdaDepth >= kMaxLambdaDepth || stackBudgetSpent(ctx.lambdaDepth == 0)) {
        return Err::Num;
    }
    const qsizetype count = closure->params.size();
    qsizetype required = 0;
    while (required < count && !closure->optional.at(required)) {
        ++required;
    }
    if (args.size() < required || args.size() > count) {
        return Err::Value;
    }
    EvalContext scope = ctx;
    scope.locals = closure->captured;
    scope.omitted = closure->capturedOmitted;
    scope.lambdaDepth = ctx.lambdaDepth + 1;
    for (qsizetype i = 0; i < count; ++i) {
        const QString &name = closure->params.at(i);
        scope.omitted.remove(name);
        const bool given = i < args.size();
        if (given && !args.at(i).omitted) {
            scope.locals.insert(name, args.at(i).value);
        } else {
            // A parameter with no argument is a blank value, and ISOMITTED
            // says so when it is optional; f(1,) names a required one blank.
            scope.locals.insert(name, Value());
            if (closure->optional.at(i)) {
                scope.omitted.insert(name);
            }
        }
    }
    return evalArg(closure->body, scope);
}

bool evalSpecialCall(const NodePtr &node, EvalContext &ctx, Arg *out)
{
    const QString &text = node->text;
    if (text == kInvokeName) {
        // callee(args): the callee is an expression (LAMBDA(…), IF(…, f, g),
        // a parenthesized name, the result of another application).
        if (node->args.isEmpty() || !node->args.first()) {
            *out = Err::Value;
            return true;
        }
        const Arg callee = evalArg(node->args.first(), ctx);
        *out = applyToCallArguments(callee, node->args, 1, ctx);
        return true;
    }
    if (text.compare(QLatin1String("LAMBDA"), Qt::CaseInsensitive) == 0) {
        *out = makeLambda(node, ctx);
        return true;
    }
    if (text.compare(QLatin1String("ISOMITTED"), Qt::CaseInsensitive) == 0) {
        // The parameter, by name: its value is blank either way, so only
        // the call's own record tells omitted from given-blank. Anything
        // that is not a parameter name was not omitted.
        const bool wanted = node->args.size() == 1 && node->args.first();
        if (!wanted) {
            *out = Err::Value;
        } else {
            const NodePtr &arg = node->args.first();
            *out = Value(arg->kind == Node::Kind::Name && ctx.omitted.contains(arg->text.toUpper()));
        }
        return true;
    }
    const QString upper = text.toUpper();
    if (!ctx.locals.isEmpty()) {
        // A LET name or LAMBDA parameter holding a function shadows a
        // worksheet function of the same name.
        const auto local = ctx.locals.constFind(upper);
        if (local != ctx.locals.constEnd() && std::holds_alternative<LambdaValue>(local.value())) {
            *out = applyToCallArguments(local.value(), node->args, 0, ctx);
            return true;
        }
    }
    if (upper == QLatin1String("LET") || functionRegistry().contains(upper)) {
        return false;
    }
    // AGENT-NOTE: a name the workbook does not define may still be a VBA
    // user-defined function (M114, D-131): leave it to the registry miss in
    // evalCallArg / evalNode, which asks the host (evalUserCall). A defined
    // name — a LAMBDA or a formula — wins over a UDF of the same name.
    // Without this, merging M102 and M114 made every UDF call #NAME?
    // (tst_calc_vba eventsAndUdfs).
    if (ctx.host != nullptr && !ctx.host->nameFormula(text, ctx.sheet) && !ctx.host->namedRange(upper).has_value()
        && ctx.host->hasUserFunction(text)) {
        return false;
    }
    *out = callDefinedName(node, ctx);
    return true;
}

} // namespace QindaOffice::Calc
