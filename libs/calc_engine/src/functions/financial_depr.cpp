// SPDX-License-Identifier: GPL-3.0-or-later
// Depreciation and fractional-price functions (M100, D-116): AMORDEGRC and
// AMORLINC (the French accounting schemes), VDB (variable declining
// balance), ISPMT, DOLLARDE and DOLLARFR.
//
// AMORDEGRC takes Excel's whole-currency amounts: each period's charge is the
// degressive rate times the book value rounded to a whole number, and the
// last period takes half of what is left. The coefficient steps with the
// asset's life (1/rate): under 3 years 1, under 5 years 1.5, up to 6 years 2,
// longer 2.5 (the Microsoft page lists the steps from 3 years on).
//
// AGENT-NOTE: Microsoft's basis table for the AMOR functions lists 0, 1, 3
// and 4 - there is no 2 (actual/360) - so basis 2 is #NUM! here although
// LibreOffice computes it. VDB's partial periods follow the Microsoft
// examples (VDB(2400,300,10,0,0.875,1.5) = 315) and agree with the oracle
// on 400 random fractional and whole-period calls.

#include "functions.h"

#include "day_count.h"
#include "m100_args.h"

#include <cmath>

namespace QindaOffice::Calc {

namespace {

using M100::ArgReader;

Value finite(double value)
{
    return std::isfinite(value) ? Value(value) : Value(Err::Num);
}

struct AmorArgs {
    double cost = 0;
    double salvage = 0;
    double period = 0;
    double rate = 0;
    double firstYearFraction = 0; // date_purchased .. first_period, by basis
};

Value amorArguments(const QVector<Arg> &args, AmorArgs *out)
{
    ArgReader in(args);
    out->cost = in.number(0);
    const double purchased = in.date(1);
    const double firstPeriod = in.date(2);
    out->salvage = in.number(3);
    out->period = in.number(4);
    out->rate = in.number(5);
    const int basis = M100::wholeNumber(in.numberOr(6, 0.0));
    if (!in.ok()) return in.error();
    bool valid = true;
    const QDate bought = M100::wholeDate(purchased, &valid);
    const QDate firstEnd = M100::wholeDate(firstPeriod, &valid);
    if (!valid || !(out->cost > 0.0) || out->salvage < 0.0 || out->salvage > out->cost || out->period < 0.0
        || !(out->rate > 0.0) || basis == 2 || !DayCount::validBasis(basis) || firstEnd < bought) {
        return Err::Num;
    }
    out->firstYearFraction = DayCount::yearFrac(bought, firstEnd, basis);
    return {};
}

Value amorlinc(const AmorArgs &a)
{
    const double perYear = a.cost * a.rate;
    const double depreciable = a.cost - a.salvage;
    const double first = a.firstYearFraction * a.rate * a.cost;
    const double fullPeriods = std::floor(std::max(0.0, (depreciable - first) / perYear));
    const double period = std::floor(a.period);
    double charge = 0.0;
    if (period == 0.0) {
        charge = first;
    } else if (period <= fullPeriods) {
        charge = perYear;
    } else if (period == fullPeriods + 1.0) {
        charge = depreciable - perYear * fullPeriods - first;
    }
    return finite(charge > 0.0 ? charge : 0.0);
}

// Excel rounds at 15 significant digits, so 327.49999999999994 (a 327.5 that
// floating point could not hold) rounds up like the 327.5 it stands for: the
// value is nudged by two units in its last place before it is rounded.
double roundWhole(double value)
{
    return std::round(value * (1.0 + 4e-16));
}

Value amordegrc(const AmorArgs &a)
{
    const double life = 1.0 / a.rate;
    const double coefficient = life < 3.0 ? 1.0 : (life < 5.0 ? 1.5 : (life <= 6.0 ? 2.0 : 2.5));
    const double rate = a.rate * coefficient;
    double cost = a.cost;
    double charge = roundWhole(a.firstYearFraction * rate * cost);
    cost -= charge;
    double rest = cost - a.salvage;
    const double periods = std::floor(a.period);
    for (double n = 0; n < periods; ++n) {
        charge = roundWhole(rate * cost);
        rest -= charge;
        if (rest < 0.0) {
            return periods - n <= 1.0 ? roundWhole(cost * 0.5) : 0.0;
        }
        if (charge == 0.0 || n > 1e7) return 0.0; // nothing changes any more
        cost -= charge;
    }
    return finite(charge);
}

// Depreciation in the whole period `period` (1-based) by declining balance.
double declining(double cost, double salvage, double life, double period, double factor)
{
    double rate = factor / life;
    double before = 0.0;
    if (rate >= 1.0) {
        rate = 1.0;
        before = period == 1.0 ? cost : 0.0;
    } else {
        before = cost * std::pow(1.0 - rate, period - 1.0);
    }
    const double after = cost * std::pow(1.0 - rate, period);
    const double charge = after < salvage ? before - salvage : before - after;
    return charge < 0.0 ? 0.0 : charge;
}

double approxCeil(double x) { return std::ceil(x - 1e-11 * std::max(1.0, std::abs(x))); }

// Each whole period charges either the declining-balance amount or, once that
// is smaller, the straight-line share of what is left over the periods that
// remain (unless no_switch). A stretch of periods from `start` to `end`
// takes its share of every period it touches: VDB(…, 1.13, 4.06) is 0.87 of
// period 2, periods 3 and 4, and 0.06 of period 5.
Value vdb(const QVector<Arg> &args)
{
    ArgReader in(args);
    const double cost = in.number(0);
    const double salvage = in.number(1);
    const double life = in.number(2);
    const double start = in.number(3);
    const double end = in.number(4);
    const double factor = in.numberOr(5, 2.0);
    const bool noSwitch = in.numberOr(6, 0.0) != 0.0;
    if (!in.ok()) return in.error();
    if (start < 0.0 || end < start || end > life || cost < 0.0 || salvage < 0.0 || salvage > cost || !(factor > 0.0)
        || !(life > 0.0) || approxCeil(end) > 1e7) {
        return Err::Num;
    }
    double total = 0.0;
    double remainder = cost - salvage;
    double straight = 0.0;
    bool straightNow = false;
    const auto last = qint64(approxCeil(end));
    for (qint64 k = 1; k <= last; ++k) {
        const double period = double(k);
        const double charge = declining(cost, salvage, life, period, factor);
        double term = charge;
        if (!noSwitch) {
            if (straightNow) {
                term = straight;
            } else {
                straight = remainder / (life - (period - 1.0));
                if (straight > charge) {
                    term = straight;
                    straightNow = true;
                } else {
                    remainder -= charge;
                }
            }
        }
        total += term * std::max(0.0, std::min(end, period) - std::max(start, period - 1.0));
    }
    return finite(total);
}

// DOLLARDE/DOLLARFR(dollar, fraction): 1.02 with fraction 16 is 1 and 2/16.
// The fraction counts in digits of its own width (16 -> hundredths).
Value dollarConversion(const QVector<Arg> &args, bool toDecimal)
{
    ArgReader in(args);
    const double dollar = in.number(0);
    const double fraction = std::trunc(in.number(1));
    if (!in.ok()) return in.error();
    if (fraction < 0.0) return Err::Num;
    if (fraction == 0.0) return Err::Div0;
    const double scale = std::pow(10.0, std::ceil(std::log10(fraction)));
    const double whole = std::trunc(dollar);
    const double part = dollar - whole;
    return finite(whole + (toDecimal ? part * scale / fraction : part * fraction / scale));
}

} // namespace

void registerDepreciationFunctions(QHash<QString, FunctionSpec> &r)
{
    r.insert(QStringLiteral("AMORLINC"), FunctionSpec{6, 7, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        AmorArgs a;
        const Value err = amorArguments(args, &a);
        return isErr(err) ? err : amorlinc(a);
    }});
    r.insert(QStringLiteral("AMORDEGRC"), FunctionSpec{6, 7, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        AmorArgs a;
        const Value err = amorArguments(args, &a);
        return isErr(err) ? err : amordegrc(a);
    }});
    r.insert(QStringLiteral("VDB"), FunctionSpec{5, 7, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        return vdb(args);
    }});
    r.insert(QStringLiteral("ISPMT"), FunctionSpec{4, 4, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        ArgReader in(args);
        const double rate = in.number(0);
        const double period = in.number(1);
        const double periods = in.number(2);
        const double principal = in.number(3);
        if (!in.ok()) return in.error();
        if (periods == 0.0) return Err::Div0;
        return finite(principal * rate * (period / periods - 1.0));
    }});
    r.insert(QStringLiteral("DOLLARDE"), FunctionSpec{2, 2, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        return dollarConversion(args, true);
    }});
    r.insert(QStringLiteral("DOLLARFR"), FunctionSpec{2, 2, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        return dollarConversion(args, false);
    }});
}

} // namespace QindaOffice::Calc
