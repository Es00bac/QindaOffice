// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Argument reading shared by the M100 function files (D-116): the bond and
// depreciation functions, the engineering functions and the maths additions.
//
// AGENT-CONTRACT: Excel reads a worksheet function's arguments left to
// right. The first argument that is an error value gives that error, and the
// first one that is text no number can be made of gives #VALUE!; only after
// every argument has been read do the function's own range checks (#NUM!)
// apply. ArgReader keeps that order: once one read has failed the rest are
// skipped, and the caller tests ok() once before it looks at any value.
// Every read goes through scalarOrValue, so a range of several cells in a
// scalar slot is lifted or intersected exactly as for the older functions
// (eval_lift.h).

#include "functions.h"

#include <algorithm>
#include <cmath>

namespace QindaOffice::Calc::M100 {

class ArgReader {
public:
    explicit ArgReader(const QVector<Arg> &args)
        : m_args(args)
    {
    }

    [[nodiscard]] bool ok() const { return !isErr(m_error); }
    [[nodiscard]] Value error() const { return m_error; }
    [[nodiscard]] int size() const { return int(m_args.size()); }

    // True when the argument is absent or an omitted (blank) one.
    [[nodiscard]] bool omitted(int index) const
    {
        if (index >= m_args.size()) {
            return true;
        }
        const auto *value = std::get_if<Value>(&m_args.at(index));
        return value != nullptr && isBlank(*value);
    }

    // The argument as a number: TRUE/FALSE read as 1/0, numeric text as its
    // number, a blank as 0. Anything else fails the whole read.
    double number(int index)
    {
        if (!ok()) {
            return 0.0;
        }
        const Value value = scalarOrValue(m_args.at(index));
        if (isErr(value)) {
            m_error = value;
            return 0.0;
        }
        const std::optional<double> parsed = toNumber(value);
        if (!parsed) {
            m_error = Err::Value;
            return 0.0;
        }
        return *parsed;
    }

    // A date serial: a number as number() reads it, or text that DATEVALUE
    // understands ("2011-01-25", "1/25/2011") - Excel's date arguments take
    // both, though Microsoft advises DATE() and cell values.
    double date(int index)
    {
        if (!ok()) {
            return 0.0;
        }
        const Value value = scalarOrValue(m_args.at(index));
        if (isText(value) && !toNumber(value)) {
            const auto found = functionRegistry().constFind(QStringLiteral("DATEVALUE"));
            if (found != functionRegistry().constEnd()) {
                EvalContext ctx;
                const QVector<Arg> text{Arg(value)};
                const Arg parsed = found->fn(ctx, text);
                const Value *serial = std::get_if<Value>(&parsed);
                if (serial != nullptr && isNumber(*serial)) {
                    return std::get<double>(*serial);
                }
            }
        }
        return number(index);
    }

    // Like number(), but an omitted argument gives `fallback`.
    double numberOr(int index, double fallback)
    {
        return omitted(index) ? fallback : number(index);
    }

    // The argument as text. Numbers read as their General text.
    QString text(int index)
    {
        if (!ok()) {
            return {};
        }
        const Value value = scalarOrValue(m_args.at(index));
        if (isErr(value)) {
            m_error = value;
            return {};
        }
        return toText(value);
    }

    // The argument as it is, errors recorded (for functions that look at the
    // type of what they were given).
    Value raw(int index)
    {
        if (!ok()) {
            return {};
        }
        const Value value = scalarOrValue(m_args.at(index));
        if (isErr(value)) {
            m_error = value;
        }
        return value;
    }

    // Fails the read with `err` when nothing failed before (domain errors
    // found while reading, so the order of errors stays left to right).
    void fail(Err err)
    {
        if (ok()) {
            m_error = err;
        }
    }

private:
    const QVector<Arg> &m_args;
    Value m_error;
};

// A date serial as Excel's financial functions take it: the whole-day part,
// 0 (1900-01-00) to 2958465 (9999-12-31). `valid` is cleared outside that.
inline QDate wholeDate(double serial, bool *valid)
{
    const double day = std::floor(serial);
    if (!(day >= 0.0 && day <= 2958465.0)) {
        *valid = false;
        return {};
    }
    return dateFromSerial(day);
}

// frequency and basis are truncated to integers (the Microsoft examples
// pass 2.9 and get 2).
inline int wholeNumber(double value)
{
    return int(std::trunc(std::clamp(value, -1e9, 1e9)));
}

} // namespace QindaOffice::Calc::M100
