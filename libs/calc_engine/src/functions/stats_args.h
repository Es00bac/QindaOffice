// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Argument reading shared by the M101 statistics files (stats_dist_m101,
// stats_discrete_m101, stats_tests_m101, regression_m101, forecast_ets): the
// coercions and the error order Excel applies before it looks at a value's
// domain. Not a public header.
//
// AGENT-GUARD: ArgReader reads every single-value argument through
// scalarOrValue with a reference into the call's own argument vector (it
// holds the vector, never a copy). That is what lets a dynamic-array formula
// lift =T.DIST(A1:A5,10,TRUE) over the range (eval_lift.h); a copied Arg is
// never lifted.

#include "functions.h"

#include "../eval_array.h"

#include <cmath>

namespace QindaOffice::Calc::Stats {

class ArgReader {
public:
    explicit ArgReader(const QVector<Arg> &args)
        : m_args(args)
    {
    }

    // True when argument `i` was written and is not blank (so F(a,,b) and a
    // trailing omitted argument both read as "not given").
    [[nodiscard]] bool given(qsizetype i) const
    {
        if (i >= m_args.size()) {
            return false;
        }
        const auto *value = std::get_if<Value>(&m_args.at(i));
        return value == nullptr || !isBlank(*value);
    }

    // The number at `i`; 0.0 (and failed()) after an error value or text.
    double number(qsizetype i)
    {
        const Value v = scalarOrValue(m_args.at(i));
        if (isErr(v)) {
            fail(v);
            return 0.0;
        }
        const auto n = toNumber(v);
        if (!n) {
            fail(Err::Value);
            return 0.0;
        }
        return *n;
    }

    [[nodiscard]] double numberOr(qsizetype i, double fallback)
    {
        return given(i) ? number(i) : fallback;
    }

    // A logical argument: TRUE / FALSE, a number (non-zero is TRUE), or the
    // text TRUE / FALSE. Blank (omitted) is FALSE.
    bool flag(qsizetype i)
    {
        const Value v = scalarOrValue(m_args.at(i));
        if (isErr(v)) {
            fail(v);
            return false;
        }
        const auto b = toBool(v);
        if (!b) {
            fail(Err::Value);
            return false;
        }
        return *b;
    }

    [[nodiscard]] bool flagOr(qsizetype i, bool fallback)
    {
        return given(i) ? flag(i) : fallback;
    }

    [[nodiscard]] bool failed() const { return m_error.has_value(); }
    [[nodiscard]] Value error() const { return m_error.value_or(Value(Err::Value)); }
    [[nodiscard]] const Arg &arg(qsizetype i) const { return m_args.at(i); }

private:
    void fail(const Value &error)
    {
        if (!m_error) {
            m_error = error;
        }
    }

    const QVector<Arg> &m_args;
    std::optional<Value> m_error;
};

// Every number an argument carries, in order. A range or array gives its
// numbers (text, logicals and blanks are skipped); a value typed into the
// call must read as a number. The first error value wins.
inline Value gatherNumbers(const EvalContext &ctx, const Arg &arg, QVector<double> *out)
{
    if (const auto *value = std::get_if<Value>(&arg)) {
        if (isErr(*value)) {
            return *value;
        }
        if (isBlank(*value)) {
            return {};
        }
        const auto n = toNumber(*value);
        if (!n) {
            return Err::Value;
        }
        out->append(*n);
        return {};
    }
    QVector<Value> values;
    if (const Value err = flatArgValues(ctx, arg, &values); isErr(err)) {
        return err;
    }
    for (const Value &v : std::as_const(values)) {
        if (isNumber(v)) {
            out->append(std::get<double>(v));
        }
    }
    return {};
}

// A result that must be a finite number: NaN and infinities are #NUM!.
inline Value finiteOrNum(double v)
{
    return std::isfinite(v) ? Value(v) : Value(Err::Num);
}

// Registers `impl` under `name`; arrayParams marks the parameters Excel
// evaluates as arrays even in a formula without the dynamic-array mark.
using Implementation = std::function<Arg(EvalContext &, ArgReader &)>;

inline void add(QHash<QString, FunctionSpec> &registry, const char *name, int minArgs, int maxArgs,
                Implementation impl, quint64 arrayParams = 0)
{
    FunctionSpec spec{minArgs, maxArgs, false, [impl](EvalContext &ctx, const QVector<Arg> &args) -> Arg {
                          ArgReader reader(args);
                          return impl(ctx, reader);
                      }};
    spec.arrayParams = arrayParams;
    registry.insert(QString::fromLatin1(name), spec);
}

// The pre-2010 spelling of a function: the same implementation.
inline void alias(QHash<QString, FunctionSpec> &registry, const char *name, const char *of)
{
    registry.insert(QString::fromLatin1(name), registry.value(QString::fromLatin1(of)));
}

} // namespace QindaOffice::Calc::Stats
