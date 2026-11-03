// SPDX-License-Identifier: GPL-3.0-or-later
// Complex-number functions (M100, D-116): COMPLEX and the IM* family - IMABS
// IMARGUMENT IMREAL IMAGINARY IMCONJUGATE IMEXP IMLN IMLOG10 IMLOG2 IMSQRT
// IMPOWER IMSIN IMCOS IMTAN IMCOT IMSEC IMCSC IMSINH IMCOSH IMSECH IMCSCH
// IMSUM IMSUB IMPRODUCT IMDIV.
//
// A complex argument is Excel's text ("3+4i") or a plain number; a logical is
// #VALUE!, text that is no complex number #NUM!, a blank cell 0. A result is
// text in the unit of its arguments. Ranges and arrays feed IMSUM and
// IMPRODUCT: their blank cells and logicals are skipped, their text must
// parse. Division by zero, ln 0, 0^(n <= 0) and any overflow are #NUM!;
// IMARGUMENT of 0 is #DIV/0!.

#include "functions.h"

#include "../eval_array.h"
#include "complex_number.h"
#include "m100_args.h"

#include <cmath>
#include <functional>

namespace QindaOffice::Calc {

namespace {

using Complex::Number;
using M100::ArgReader;

// The complex number a value stands for: an error value is passed on, a
// logical is #VALUE!, text that is no complex number #NUM!, a blank zero.
// Returns the error, or a blank value on success.
Value complexFromValue(const Value &value, Number *out)
{
    *out = {};
    if (isErr(value)) return value;
    if (isBool(value)) return Err::Value;
    if (isNumber(value)) {
        *out = Number{std::get<double>(value), 0.0, 0};
    } else if (const auto *text = std::get_if<QString>(&value)) {
        const auto parsed = Complex::parse(*text);
        if (!parsed) return Err::Num;
        *out = *parsed;
    }
    return {};
}

// The complex number in argument `index`; a failure is left in `in`.
Number complexArg(ArgReader &in, int index)
{
    const Value value = in.raw(index);
    if (!in.ok()) return {};
    Number z;
    if (const Value err = complexFromValue(value, &z); isErr(err)) {
        in.fail(std::get<Err>(err));
        return {};
    }
    return z;
}

Value textOf(const Number &z, char unit)
{
    return z.isFinite() ? Value(Complex::format(z.re, z.im, unit)) : Value(Err::Num);
}

// f(z) -> complex, written in z's unit; nullopt answers #NUM!.
FunctionSpec unaryToComplex(std::function<std::optional<Number>(const Number &)> f)
{
    return FunctionSpec{1, 1, false, [f](EvalContext &, const QVector<Arg> &args) -> Value {
        ArgReader in(args);
        const Number z = complexArg(in, 0);
        if (!in.ok()) return in.error();
        const auto result = f(z);
        return result ? textOf(*result, z.unit) : Value(Err::Num);
    }};
}

FunctionSpec unaryToNumber(std::function<Value(const Number &)> f)
{
    return FunctionSpec{1, 1, false, [f](EvalContext &, const QVector<Arg> &args) -> Value {
        ArgReader in(args);
        const Number z = complexArg(in, 0);
        return in.ok() ? f(z) : in.error();
    }};
}

// numerator / denominator of two functions of z, as for IMTAN = sin / cos.
FunctionSpec quotient(Number (*numerator)(const Number &), Number (*denominator)(const Number &))
{
    return unaryToComplex([numerator, denominator](const Number &z) -> std::optional<Number> {
        bool ok = true;
        const Number result = Complex::divide(numerator(z), denominator(z), &ok);
        return ok ? std::optional<Number>(result) : std::nullopt;
    });
}

Number one(const Number &)
{
    return {1.0, 0.0, 0};
}

// ln z divided by `scale` (1 for the natural log, ln 10, ln 2).
FunctionSpec logarithm(double scale)
{
    return unaryToComplex([scale](const Number &z) -> std::optional<Number> {
        bool ok = true;
        const Number result = Complex::ln(z, &ok);
        return ok ? std::optional<Number>(Number{result.re / scale, result.im / scale, 0}) : std::nullopt;
    });
}

// The complex operands of IMSUM/IMPRODUCT; a failure is Excel's error.
Value gatherOperands(const EvalContext &ctx, const QVector<Arg> &args, QVector<Number> *out, char *unit)
{
    const auto add = [&](const Number &z) -> Value {
        if (!Complex::merge(*unit, z.unit, unit)) return Err::Value;
        out->append(z);
        return {};
    };
    for (const Arg &arg : args) {
        if (const auto *scalar = std::get_if<Value>(&arg)) {
            Number z;
            if (const Value err = complexFromValue(*scalar, &z); isErr(err)) return err;
            if (const Value err = add(z); isErr(err)) return err;
            continue;
        }
        QVector<Value> cells;
        if (const Value err = flatArgValues(ctx, arg, &cells); isErr(err)) return err;
        for (const Value &cell : std::as_const(cells)) {
            if (isBlank(cell) || isBool(cell)) continue;
            Number z;
            if (const Value err = complexFromValue(cell, &z); isErr(err)) return err;
            if (const Value err = add(z); isErr(err)) return err;
        }
    }
    return {};
}

FunctionSpec listFunction(bool product)
{
    return FunctionSpec{1, 255, false, [product](EvalContext &ctx, const QVector<Arg> &args) -> Value {
        QVector<Number> operands;
        char unit = 0;
        if (const Value err = gatherOperands(ctx, args, &operands, &unit); isErr(err)) return err;
        Number total = product ? Number{1.0, 0.0, 0} : Number{};
        for (const Number &z : std::as_const(operands)) {
            total = product ? Complex::multiply(total, z) : Number{total.re + z.re, total.im + z.im, 0};
        }
        if (operands.isEmpty() && product) total = {};
        return textOf(total, unit);
    }};
}

// IMSUB and IMDIV: two complex arguments.
FunctionSpec binary(std::function<std::optional<Number>(const Number &, const Number &)> f)
{
    return FunctionSpec{2, 2, false, [f](EvalContext &, const QVector<Arg> &args) -> Value {
        ArgReader in(args);
        const Number a = complexArg(in, 0);
        const Number b = complexArg(in, 1);
        if (!in.ok()) return in.error();
        char unit = 0;
        if (!Complex::merge(a.unit, b.unit, &unit)) return Err::Value;
        const auto result = f(a, b);
        return result ? textOf(*result, unit) : Value(Err::Num);
    }};
}

} // namespace

void registerComplexFunctions(QHash<QString, FunctionSpec> &r)
{
    r.insert(QStringLiteral("COMPLEX"), FunctionSpec{2, 3, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        ArgReader in(args);
        const double real = in.number(0);
        const double imaginary = in.number(1);
        const QString suffix = in.omitted(2) ? QStringLiteral("i") : in.text(2);
        if (!in.ok()) return in.error();
        const bool known = suffix.isEmpty() || suffix == QLatin1String("i") || suffix == QLatin1String("j");
        if (!known) return Err::Value;
        return textOf({real, imaginary, 0}, suffix.isEmpty() ? 'i' : suffix.at(0).toLatin1());
    }});

    r.insert(QStringLiteral("IMABS"), unaryToNumber([](const Number &z) { return Value(std::hypot(z.re, z.im)); }));
    r.insert(QStringLiteral("IMREAL"), unaryToNumber([](const Number &z) { return Value(z.re); }));
    r.insert(QStringLiteral("IMAGINARY"), unaryToNumber([](const Number &z) { return Value(z.im); }));
    r.insert(QStringLiteral("IMARGUMENT"), unaryToNumber([](const Number &z) {
        return z.isZero() ? Value(Err::Div0) : Value(std::atan2(z.im, z.re));
    }));
    r.insert(QStringLiteral("IMCONJUGATE"), unaryToComplex([](const Number &z) -> std::optional<Number> {
        return Number{z.re, -z.im, 0};
    }));

    r.insert(QStringLiteral("IMEXP"), unaryToComplex([](const Number &z) -> std::optional<Number> { return Complex::exp(z); }));
    r.insert(QStringLiteral("IMLN"), logarithm(1.0));
    r.insert(QStringLiteral("IMLOG10"), logarithm(std::log(10.0)));
    r.insert(QStringLiteral("IMLOG2"), logarithm(std::log(2.0)));
    r.insert(QStringLiteral("IMSQRT"), unaryToComplex([](const Number &z) -> std::optional<Number> { return Complex::sqrt(z); }));

    r.insert(QStringLiteral("IMSIN"), unaryToComplex([](const Number &z) -> std::optional<Number> { return Complex::sin(z); }));
    r.insert(QStringLiteral("IMCOS"), unaryToComplex([](const Number &z) -> std::optional<Number> { return Complex::cos(z); }));
    r.insert(QStringLiteral("IMSINH"), unaryToComplex([](const Number &z) -> std::optional<Number> { return Complex::sinh(z); }));
    r.insert(QStringLiteral("IMCOSH"), unaryToComplex([](const Number &z) -> std::optional<Number> { return Complex::cosh(z); }));
    r.insert(QStringLiteral("IMTAN"), unaryToComplex([](const Number &z) -> std::optional<Number> {
        bool ok = true;
        const Number result = Complex::tan(z, &ok);
        return ok ? std::optional<Number>(result) : std::nullopt;
    }));
    r.insert(QStringLiteral("IMCOT"), unaryToComplex([](const Number &z) -> std::optional<Number> {
        bool ok = true;
        const Number result = Complex::cot(z, &ok);
        return ok ? std::optional<Number>(result) : std::nullopt;
    }));
    r.insert(QStringLiteral("IMSEC"), quotient(one, Complex::cos));
    r.insert(QStringLiteral("IMCSC"), quotient(one, Complex::sin));
    r.insert(QStringLiteral("IMSECH"), quotient(one, Complex::cosh));
    r.insert(QStringLiteral("IMCSCH"), quotient(one, Complex::sinh));

    r.insert(QStringLiteral("IMPOWER"), FunctionSpec{2, 2, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        ArgReader in(args);
        const Number z = complexArg(in, 0);
        const double exponent = in.number(1);
        if (!in.ok()) return in.error();
        bool ok = true;
        const Number result = Complex::power(z, exponent, &ok);
        return ok ? textOf(result, z.unit) : Value(Err::Num);
    }});
    r.insert(QStringLiteral("IMSUB"), binary([](const Number &a, const Number &b) -> std::optional<Number> {
        return Number{a.re - b.re, a.im - b.im, 0};
    }));
    r.insert(QStringLiteral("IMDIV"), binary([](const Number &a, const Number &b) -> std::optional<Number> {
        bool ok = true;
        const Number result = Complex::divide(a, b, &ok);
        return ok ? std::optional<Number>(result) : std::nullopt;
    }));
    r.insert(QStringLiteral("IMSUM"), listFunction(false));
    r.insert(QStringLiteral("IMPRODUCT"), listFunction(true));
}

} // namespace QindaOffice::Calc
