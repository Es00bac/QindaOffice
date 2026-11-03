// SPDX-License-Identifier: GPL-3.0-or-later
// Maths functions Excel has that the engine lacked (M100, D-116): ACOT,
// ACOTH, FACTDOUBLE, ISO.CEILING, MULTINOMIAL, ROMAN and SERIESSUM.
//
// ROMAN's five forms are Microsoft's: 0 classic, 1-3 progressively more
// concise (the subtractive symbol may skip down to a smaller one while the
// result keeps its value: 499 is CDXCIX, LDVLIV, XDIX, VDIV), 4 simplified
// (ID). A logical form is TRUE = 0, FALSE = 4. ISO.CEILING is
// CEILING.PRECISE under another name.
//
// AGENT-NOTE: SERIESSUM(0, 0, m, ...) is #VALUE!, as in the reference
// engine, and a text coefficient is #VALUE! (Microsoft: "if any argument is
// nonnumeric"); other terms are x^(n + i*m) with Excel's rules for 0 and for
// a negative base with a fractional exponent.

#include "functions.h"

#include "../eval_array.h"
#include "m100_args.h"

#include <cmath>

namespace QindaOffice::Calc {

namespace {

using M100::ArgReader;

QString romanNumeral(int value, int form)
{
    static const char symbols[] = {'M', 'D', 'C', 'L', 'X', 'V', 'I'};
    static const int sizes[] = {1000, 500, 100, 50, 10, 5, 1};
    QString out;
    for (int position = 0; position < 4; ++position) {
        int index = 2 * position; // M, C, X, I
        const int digit = value / sizes[index];
        if (digit % 5 == 4) {
            // 4 and 9 subtract: IV, IX. The higher symbol is the next (4) or
            // the next but one (9); forms 1-4 let the lower one sink to a
            // smaller symbol as long as the total is unchanged.
            const int higher = digit == 4 ? index - 1 : index - 2;
            for (int steps = 0; steps < form && index < 6; ++steps) {
                if (sizes[higher] - sizes[index + 1] > value) break;
                ++index;
            }
            out += QLatin1Char(symbols[index]);
            out += QLatin1Char(symbols[higher]);
            value += sizes[index] - sizes[higher];
        } else {
            if (digit > 4) out += QLatin1Char(symbols[index - 1]);
            out += QString(digit % 5, QLatin1Char(symbols[index]));
            value -= digit * sizes[index];
        }
    }
    return out;
}

Value roman(const QVector<Arg> &args)
{
    ArgReader in(args);
    const double number = std::floor(in.number(0));
    int form = 0;
    if (!in.omitted(1)) {
        const Value given = in.raw(1);
        if (const auto *flag = std::get_if<bool>(&given)) {
            form = *flag ? 0 : 4;
        } else if (const auto parsed = toNumber(given)) {
            const double whole = std::floor(*parsed);
            form = whole >= 0.0 && whole <= 4.0 ? int(whole) : -1;
        } else {
            in.fail(Err::Value);
        }
    }
    if (!in.ok()) return in.error();
    if (!(number >= 0.0 && number <= 3999.0) || form < 0) return Err::Value;
    return romanNumeral(int(number), form);
}

// Whole numbers of every argument: a scalar converts as usual, a range or
// array contributes its numbers (text, logicals and blanks in it are skipped).
Value wholeNumbers(const EvalContext &ctx, const QVector<Arg> &args, QVector<double> *out)
{
    for (const Arg &arg : args) {
        if (const auto *scalar = std::get_if<Value>(&arg)) {
            if (isErr(*scalar)) return *scalar;
            const auto number = toNumber(*scalar);
            if (!number) return Err::Value;
            out->append(std::trunc(*number));
            continue;
        }
        QVector<Value> cells;
        if (const Value err = flatArgValues(ctx, arg, &cells); isErr(err)) return err;
        for (const Value &cell : std::as_const(cells)) {
            if (isNumber(cell)) out->append(std::trunc(std::get<double>(cell)));
        }
    }
    return {};
}

Value multinomial(const EvalContext &ctx, const QVector<Arg> &args)
{
    QVector<double> parts;
    if (const Value err = wholeNumbers(ctx, args, &parts); isErr(err)) return err;
    long double result = 1.0L;
    double sum = 0.0;
    double steps = 0.0;
    for (const double part : std::as_const(parts)) {
        if (part < 0.0) return Err::Num;
        // Π C(sum + part, part): each factor (sum + j) / j keeps the product an
        // integer, so it is exact in long double until it outgrows 2^64. Excel
        // runs out of range far sooner (a factorial above 170), so a product
        // that needs ten million steps is #NUM! rather than a long wait.
        if (sum > 0.0) {
            for (double j = 1.0; j <= part; ++j) {
                result = result * (static_cast<long double>(sum) + j) / j;
                if (!std::isfinite(static_cast<double>(result)) || ++steps > 1e7) return Err::Num;
            }
        }
        sum += part;
    }
    const double value = static_cast<double>(result);
    return std::isfinite(value) ? Value(value) : Value(Err::Num);
}

Value seriesSum(const EvalContext &ctx, const QVector<Arg> &args)
{
    ArgReader in(args);
    const double x = in.number(0);
    const double n = in.number(1);
    const double m = in.number(2);
    if (!in.ok()) return in.error();
    QVector<Value> coefficients;
    if (const Value err = flatArgValues(ctx, args.at(3), &coefficients); isErr(err)) return err;
    if (x == 0.0 && n == 0.0) return Err::Value;
    double sum = 0.0;
    for (qsizetype i = 0; i < coefficients.size(); ++i) {
        const Value &cell = coefficients.at(i);
        if (isText(cell)) return Err::Value;
        const double coefficient = toNumber(cell).value_or(0.0);
        const double exponent = n + double(i) * m;
        if (x == 0.0 && exponent < 0.0) return Err::Div0;
        const double power = x == 0.0 && exponent == 0.0 ? 1.0 : std::pow(x, exponent);
        sum += coefficient * power;
    }
    return std::isfinite(sum) ? Value(sum) : Value(Err::Num);
}

Value unary(const QVector<Arg> &args, double (*f)(double, bool *))
{
    ArgReader in(args);
    const double x = in.number(0);
    if (!in.ok()) return in.error();
    bool ok = true;
    const double result = f(x, &ok);
    return ok && std::isfinite(result) ? Value(result) : Value(Err::Num);
}

} // namespace

void registerMathM100Functions(QHash<QString, FunctionSpec> &r)
{
    r.insert(QStringLiteral("ACOT"), FunctionSpec{1, 1, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        // The angle in (0, pi) whose cotangent is x; atan(1/x) keeps the digits for large x.
        return unary(args, [](double x, bool *) {
            return x == 0.0 ? M_PI / 2.0 : (x > 0.0 ? std::atan(1.0 / x) : M_PI + std::atan(1.0 / x));
        });
    }});
    r.insert(QStringLiteral("ACOTH"), FunctionSpec{1, 1, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        return unary(args, [](double x, bool *ok) {
            *ok = std::abs(x) > 1.0;
            return *ok ? std::atanh(1.0 / x) : 0.0;
        });
    }});
    r.insert(QStringLiteral("FACTDOUBLE"), FunctionSpec{1, 1, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        return unary(args, [](double x, bool *ok) {
            *ok = x >= 0.0;
            double result = 1.0;
            for (double k = std::trunc(x); k > 1.0 && std::isfinite(result); k -= 2.0) {
                result *= k;
            }
            return result;
        });
    }});
    r.insert(QStringLiteral("MULTINOMIAL"), FunctionSpec{1, 255, false, [](EvalContext &ctx, const QVector<Arg> &args) -> Value {
        return multinomial(ctx, args);
    }});
    r.insert(QStringLiteral("ROMAN"), FunctionSpec{1, 2, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        return roman(args);
    }});
    FunctionSpec series{4, 4, false, [](EvalContext &ctx, const QVector<Arg> &args) -> Value {
        return seriesSum(ctx, args);
    }};
    series.arrayParams = 8; // the coefficients may be an array expression
    r.insert(QStringLiteral("SERIESSUM"), series);
    // ISO.CEILING(number, [significance]) rounds up whatever the signs: the
    // behaviour CEILING.PRECISE already has (registered by math_more.cpp).
    if (const auto precise = r.constFind(QStringLiteral("CEILING.PRECISE")); precise != r.constEnd()) {
        r.insert(QStringLiteral("ISO.CEILING"), precise.value());
    }
}

} // namespace QindaOffice::Calc
