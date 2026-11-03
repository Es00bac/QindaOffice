// SPDX-License-Identifier: GPL-3.0-or-later
// Securities with an irregular first or last coupon period, and ACCRINT
// (M100, D-116): ACCRINT, ODDFPRICE, ODDFYIELD, ODDLPRICE, ODDLYIELD.
//
// Microsoft writes these with sums over "quasi-coupon periods" - the regular
// coupon periods that would fit into the odd one - each counted as a fraction
// of its own normal length (A_i/NL_i, DC_i/NL_i, DSC_i/NL_i). Grid::
// periodsBetween (day_count.h) is exactly that sum for any two dates, so
// every formula here is the page's with each sum read as "periods between".
//
// AGENT-NOTE: LibreOffice has no ODDFPRICE/ODDFYIELD (#VALUE!), ACCRINT
// there ignores first_interest and calc_method and counts basis 1 as
// days/year, and ODDLPRICE takes the periods from YEARFRAC. The Microsoft
// examples (113.597717, 0.0772, 99.87829, 0.0451) are asserted in
// tst_calc_functions_m100.cpp; basis 0/2/3/4 ACCRINT and ODDL* agree with
// the oracle rows.

#include "functions.h"

#include "day_count.h"
#include "m100_args.h"
#include "yield_solver.h"

#include <cmath>

namespace QindaOffice::Calc {

namespace {

using DayCount::Grid;
using M100::ArgReader;

Value finite(double value)
{
    return std::isfinite(value) ? Value(value) : Value(Err::Num);
}

// ACCRINT(issue, first_interest, settlement, rate, par, frequency, [basis],
// [calc_method]).
Value accrint(const QVector<Arg> &args)
{
    ArgReader in(args);
    const double issue = in.date(0);
    const double firstInterest = in.date(1);
    const double settlement = in.date(2);
    const double rate = in.number(3);
    const double par = in.numberOr(4, 1000.0);
    const int frequency = M100::wholeNumber(in.number(5));
    const int basis = M100::wholeNumber(in.numberOr(6, 0.0));
    const bool total = in.numberOr(7, 1.0) != 0.0;
    if (!in.ok()) return in.error();
    bool valid = true;
    const QDate issued = M100::wholeDate(issue, &valid);
    const QDate first = M100::wholeDate(firstInterest, &valid);
    const QDate settled = M100::wholeDate(settlement, &valid);
    if (!valid || !(rate > 0.0) || !(par > 0.0) || !DayCount::validFrequency(frequency)
        || !DayCount::validBasis(basis) || issued >= settled) {
        return Err::Num;
    }
    // calc_method FALSE counts from first_interest once settlement is past it.
    const QDate from = total || settled <= first ? issued : first;
    const Grid grid(first, frequency);
    return finite(par * rate / frequency * grid.periodsBetween(from, settled, basis));
}

struct OddArgs {
    QDate settlement, maturity, issue, firstCoupon, lastInterest;
    double rate = 0;
    double other = 0; // yld, or pr for the yield functions
    double redemption = 0;
    int frequency = 0;
    int basis = 0;
};

// ODDFPRICE/ODDFYIELD(settlement, maturity, issue, first_coupon, rate,
// yld|pr, redemption, frequency, [basis]) when `first`; otherwise ODDLPRICE/
// ODDLYIELD(settlement, maturity, last_interest, rate, yld|pr, redemption,
// frequency, [basis]).
Value oddArguments(const QVector<Arg> &args, bool first, bool priceGiven, OddArgs *out)
{
    ArgReader in(args);
    int next = 0;
    const double settlement = in.date(next++);
    const double maturity = in.date(next++);
    const double issue = in.date(next++);
    const double firstCoupon = first ? in.date(next++) : 0.0;
    out->rate = in.number(next++);
    out->other = in.number(next++);
    out->redemption = in.number(next++);
    out->frequency = M100::wholeNumber(in.number(next++));
    out->basis = M100::wholeNumber(in.numberOr(next, 0.0));
    if (!in.ok()) return in.error();
    bool valid = true;
    out->settlement = M100::wholeDate(settlement, &valid);
    out->maturity = M100::wholeDate(maturity, &valid);
    out->issue = M100::wholeDate(issue, &valid);
    out->lastInterest = out->issue;
    out->firstCoupon = first ? M100::wholeDate(firstCoupon, &valid) : QDate();
    const bool ordered = first ? (out->maturity > out->firstCoupon && out->firstCoupon > out->settlement
                                  && out->settlement > out->issue)
                               : (out->maturity > out->settlement && out->settlement > out->lastInterest);
    const bool rangeOk = out->rate >= 0.0 && out->redemption > 0.0 && (priceGiven ? out->other > 0.0 : out->other >= 0.0);
    if (!valid || !ordered || !rangeOk || !DayCount::validFrequency(out->frequency) || !DayCount::validBasis(out->basis)) {
        return Err::Num;
    }
    return {};
}

// Price per 100 with an odd first coupon. Cash flows, in coupon periods from
// settlement: the first coupon at t0 (its size the odd period in coupon
// periods), then one regular coupon per period up to maturity, which also
// repays the redemption.
double oddFirstPrice(const OddArgs &a, double yld)
{
    const Grid grid(a.firstCoupon, a.frequency);
    const double coupon = 100.0 * a.rate / a.frequency;
    const double growth = 1.0 + yld / a.frequency;
    const int quasi = grid.periodOf(a.settlement); // the quasi period holding settlement (negative)
    const double toNext = double(DayCount::days(a.settlement, grid.at(quasi + 1), a.basis)) / grid.normalLength(quasi, a.basis);
    const double t0 = double(-(quasi + 1)) + toNext;
    const bool lastDay = DayCount::isLastDayOfMonth(a.maturity);
    int regular = 0; // coupons after the first, back from maturity
    while (DayCount::shiftMonths(a.maturity, -regular * (12 / a.frequency), lastDay) > a.firstCoupon) {
        ++regular;
    }
    double price = a.redemption / std::pow(growth, t0 + regular)
        + coupon * grid.periodsBetween(a.issue, a.firstCoupon, a.basis) / std::pow(growth, t0)
        - coupon * grid.periodsBetween(a.issue, a.settlement, a.basis);
    for (int m = 1; m <= regular; ++m) {
        price += coupon / std::pow(growth, t0 + m);
    }
    return price;
}

struct OddLast {
    double coupon = 0;     // the last coupon, in coupon periods
    double accrued = 0;    // interest accrued to settlement, in coupon periods
    double remaining = 0;  // settlement to maturity, in coupon periods
    double perPeriod = 0;  // 100 * rate / frequency
};

OddLast oddLast(const OddArgs &a)
{
    const Grid grid(a.lastInterest, a.frequency);
    OddLast out;
    out.perPeriod = 100.0 * a.rate / a.frequency;
    out.coupon = grid.periodsBetween(a.lastInterest, a.maturity, a.basis);
    out.accrued = grid.periodsBetween(a.lastInterest, a.settlement, a.basis);
    out.remaining = grid.periodsBetween(a.settlement, a.maturity, a.basis);
    return out;
}

} // namespace

void registerOddCouponFunctions(QHash<QString, FunctionSpec> &r)
{
    r.insert(QStringLiteral("ACCRINT"), FunctionSpec{6, 8, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        return accrint(args);
    }});
    r.insert(QStringLiteral("ODDFPRICE"), FunctionSpec{8, 9, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        OddArgs a;
        const Value err = oddArguments(args, true, false, &a);
        return isErr(err) ? err : finite(oddFirstPrice(a, a.other));
    }});
    r.insert(QStringLiteral("ODDFYIELD"), FunctionSpec{8, 9, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        OddArgs a;
        const Value err = oddArguments(args, true, true, &a);
        if (isErr(err)) return err;
        const auto root = solveYield([&a](double y) { return oddFirstPrice(a, y); }, a.other, a.frequency, a.rate);
        return root ? Value(*root) : Value(Err::Num);
    }});
    r.insert(QStringLiteral("ODDLPRICE"), FunctionSpec{7, 8, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        OddArgs a;
        const Value err = oddArguments(args, false, false, &a);
        if (isErr(err)) return err;
        const OddLast last = oddLast(a);
        const double repaid = a.redemption + last.perPeriod * last.coupon;
        return finite(repaid / (1.0 + last.remaining * a.other / a.frequency) - last.perPeriod * last.accrued);
    }});
    r.insert(QStringLiteral("ODDLYIELD"), FunctionSpec{7, 8, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        OddArgs a;
        const Value err = oddArguments(args, false, true, &a);
        if (isErr(err)) return err;
        const OddLast last = oddLast(a);
        const double repaid = a.redemption + last.perPeriod * last.coupon;
        return finite((repaid / (a.other + last.perPeriod * last.accrued) - 1.0) * a.frequency / last.remaining);
    }});
}

} // namespace QindaOffice::Calc
