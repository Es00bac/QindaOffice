// SPDX-License-Identifier: GPL-3.0-or-later
// Coupon, bond-price and discount-security functions (M100, D-116):
// COUPDAYBS COUPDAYS COUPDAYSNC COUPNCD COUPNUM COUPPCD, PRICE YIELD DURATION
// MDURATION, DISC PRICEDISC YIELDDISC INTRATE RECEIVED, ACCRINTM PRICEMAT
// YIELDMAT, TBILLEQ TBILLPRICE TBILLYIELD.
//
// Formulas are Microsoft's: A, E, DSC and N are COUPDAYBS, COUPDAYS,
// COUPDAYSNC and COUPNUM (day_count.h); a security that has one coupon left
// accrues simple interest to its redemption, as the YIELD page spells out
// for "one coupon period or less". Argument errors follow Excel's order:
// every argument is read first (an error value or text that is no number
// stops there), then the ranges are checked and #NUM! answers.
//
// AGENT-NOTE: LibreOffice compounds the last coupon period, takes DURATION
// from YEARFRAC instead of the coupon periods, and counts T-bill days as
// 30/360 plus one; the Microsoft examples in tst_calc_functions_m100.cpp
// pin the values where it differs. YIELD is solved here to full precision;
// Excel documents 100 Newton steps from PRICE, with #NUM! when they fail.

#include "functions.h"

#include "day_count.h"
#include "m100_args.h"
#include "yield_solver.h"

#include <cmath>
#include <functional>

namespace QindaOffice::Calc {

namespace {

using DayCount::Coupon;
using M100::ArgReader;

// Two serials as dates with the first strictly before the second: settlement
// and maturity - or issue and settlement for ACCRINTM. `valid` is false for
// a serial out of range and for an order that is wrong (Excel: #NUM!).
struct Dates {
    QDate from;
    QDate to;
    bool valid = true;
};

Dates datesOf(double first, double second)
{
    Dates out;
    out.from = M100::wholeDate(first, &out.valid);
    out.to = M100::wholeDate(second, &out.valid);
    if (out.valid && out.from >= out.to) {
        out.valid = false;
    }
    return out;
}

// settlement, maturity, frequency, [basis] for the COUP* family.
Value couponArguments(const QVector<Arg> &args, Coupon *out)
{
    ArgReader in(args);
    const double settlement = in.date(0);
    const double maturity = in.date(1);
    const int frequency = M100::wholeNumber(in.number(2));
    const int basis = M100::wholeNumber(in.numberOr(3, 0.0));
    if (!in.ok()) return in.error();
    const Dates dates = datesOf(settlement, maturity);
    if (!dates.valid || !DayCount::validFrequency(frequency) || !DayCount::validBasis(basis)) return Err::Num;
    *out = DayCount::coupon(dates.from, dates.to, frequency, basis);
    return {};
}

FunctionSpec couponFunction(std::function<Value(const Coupon &)> pick)
{
    return FunctionSpec{3, 4, false, [pick](EvalContext &, const QVector<Arg> &args) -> Value {
        Coupon c;
        const Value err = couponArguments(args, &c);
        return isErr(err) ? err : pick(c);
    }};
}

// Price per 100 redemption of a bond at yield `yld`, for the coupon period
// `cp` holding settlement: N coupons to come, the first DSC/E periods away,
// A/E of a coupon accrued. With one coupon left (N = 1) that last period
// accrues simple interest to redemption instead of compounding.
double bondPrice(double rate, double yld, double redemption, int frequency, const Coupon &cp)
{
    const double c = 100.0 * rate / frequency;
    const double growth = 1.0 + yld / frequency;
    const double toNext = cp.daysToNext / cp.periodDays;
    const double accrued = c * cp.daysFromStart / cp.periodDays;
    if (cp.count <= 1) {
        // AGENT-GUARD: simple interest, not growth^toNext. yieldOf() inverts
        // exactly this form in closed form; compounding here (as LibreOffice
        // does) would make PRICE and YIELD disagree on the last period and
        // differ from Microsoft's YIELD page.
        return (redemption + c) / (1.0 + toNext * yld / frequency) - accrued;
    }
    double price = redemption / std::pow(growth, cp.count - 1 + toNext);
    for (int k = 1; k <= cp.count; ++k) {
        price += c / std::pow(growth, k - 1 + toNext);
    }
    return price - accrued;
}

// settlement, maturity, rate, yld|pr, redemption, frequency, [basis].
struct BondArgs {
    Coupon cp;
    double rate = 0;
    double other = 0; // yld (PRICE) or pr (YIELD)
    double redemption = 0;
    int frequency = 0;
};

Value bondArguments(const QVector<Arg> &args, bool priceGiven, BondArgs *out)
{
    ArgReader in(args);
    const double settlement = in.date(0);
    const double maturity = in.date(1);
    out->rate = in.number(2);
    out->other = in.number(3);
    out->redemption = in.number(4);
    out->frequency = M100::wholeNumber(in.number(5));
    const int basis = M100::wholeNumber(in.numberOr(6, 0.0));
    if (!in.ok()) return in.error();
    const Dates dates = datesOf(settlement, maturity);
    const bool rangeOk = out->rate >= 0.0 && out->redemption > 0.0 && (priceGiven ? out->other > 0.0 : out->other >= 0.0);
    if (!dates.valid || !rangeOk || !DayCount::validFrequency(out->frequency) || !DayCount::validBasis(basis)) {
        return Err::Num;
    }
    out->cp = DayCount::coupon(dates.from, dates.to, out->frequency, basis);
    return {};
}

Value finite(double value)
{
    return std::isfinite(value) ? Value(value) : Value(Err::Num);
}

Value yieldOf(const BondArgs &b)
{
    const double target = b.other;
    const double c = 100.0 * b.rate / b.frequency;
    const double accrued = c * b.cp.daysFromStart / b.cp.periodDays;
    if (b.cp.count <= 1) {
        // The simple-interest last period inverts in closed form.
        const double growth = (b.redemption + c) / (target + accrued);
        return finite((growth - 1.0) * b.frequency * b.cp.periodDays / b.cp.daysToNext);
    }
    const auto price = [&b](double y) { return bondPrice(b.rate, y, b.redemption, b.frequency, b.cp); };
    const auto root = solveYield(price, target, b.frequency, b.rate);
    return root ? Value(*root) : Value(Err::Num);
}

// Macaulay duration in years; the cash flows are discounted to settlement.
double macaulay(double rate, double yld, int frequency, const Coupon &cp)
{
    const double c = 100.0 * rate / frequency;
    const double growth = 1.0 + yld / frequency;
    const double toNext = cp.daysToNext / cp.periodDays;
    double pv = 0.0;
    double weighted = 0.0;
    for (int k = 1; k <= cp.count; ++k) {
        const double t = k - 1 + toNext;
        const double term = (k < cp.count ? c : c + 100.0) / std::pow(growth, t);
        pv += term;
        weighted += t * term;
    }
    return weighted / pv / frequency;
}

FunctionSpec durationFunction(bool modified)
{
    return FunctionSpec{5, 6, false, [modified](EvalContext &, const QVector<Arg> &args) -> Value {
        ArgReader in(args);
        const double settlement = in.date(0);
        const double maturity = in.date(1);
        const double rate = in.number(2);
        const double yld = in.number(3);
        const int frequency = M100::wholeNumber(in.number(4));
        const int basis = M100::wholeNumber(in.numberOr(5, 0.0));
        if (!in.ok()) return in.error();
        const Dates dates = datesOf(settlement, maturity);
        if (!dates.valid || rate < 0.0 || yld < 0.0 || !DayCount::validFrequency(frequency)
            || !DayCount::validBasis(basis)) {
            return Err::Num;
        }
        const Coupon cp = DayCount::coupon(dates.from, dates.to, frequency, basis);
        const double duration = macaulay(rate, yld, frequency, cp);
        return finite(modified ? duration / (1.0 + yld / frequency) : duration);
    }};
}

// The discount securities: settlement, maturity, two amounts or rates,
// [basis]; both amounts must be positive. DISC(pr, redemption), PRICEDISC
// (discount, redemption), YIELDDISC(pr, redemption), INTRATE(investment,
// redemption) and RECEIVED(investment, discount) read them as first, second.
struct Discount {
    double yearFraction = 0;
    double first = 0;
    double second = 0;
};

Value discountArguments(const QVector<Arg> &args, Discount *out)
{
    ArgReader in(args);
    const double settlement = in.date(0);
    const double maturity = in.date(1);
    out->first = in.number(2);
    out->second = in.number(3);
    const int basis = M100::wholeNumber(in.numberOr(4, 0.0));
    if (!in.ok()) return in.error();
    const Dates dates = datesOf(settlement, maturity);
    if (!dates.valid || !DayCount::validBasis(basis) || !(out->first > 0.0) || !(out->second > 0.0)) {
        return Err::Num;
    }
    out->yearFraction = DayCount::yearFrac(dates.from, dates.to, basis);
    return {};
}

FunctionSpec discountFunction(std::function<Value(const Discount &)> compute)
{
    return FunctionSpec{4, 5, false, [compute](EvalContext &, const QVector<Arg> &args) -> Value {
        Discount d;
        const Value err = discountArguments(args, &d);
        return isErr(err) ? err : compute(d);
    }};
}

Value divided(double numerator, double denominator)
{
    return denominator == 0.0 ? Value(Err::Div0) : finite(numerator / denominator);
}

// ACCRINTM(issue, settlement, rate, [par], [basis]): par defaults to 1000.
Value accruedInterestAtMaturity(const QVector<Arg> &args)
{
    ArgReader in(args);
    const double issue = in.date(0);
    const double settlement = in.date(1);
    const double rate = in.number(2);
    const double par = in.numberOr(3, 1000.0);
    const int basis = M100::wholeNumber(in.numberOr(4, 0.0));
    if (!in.ok()) return in.error();
    const Dates dates = datesOf(issue, settlement);
    if (!dates.valid || !(rate > 0.0) || !(par > 0.0) || !DayCount::validBasis(basis)) return Err::Num;
    return finite(par * rate * DayCount::yearFrac(dates.from, dates.to, basis));
}

// settlement, maturity, issue, rate, yld|pr, [basis]: PRICEMAT and YIELDMAT.
FunctionSpec maturityFunction(bool priceWanted)
{
    return FunctionSpec{5, 6, false, [priceWanted](EvalContext &, const QVector<Arg> &args) -> Value {
        ArgReader in(args);
        const double settlement = in.date(0);
        const double maturity = in.date(1);
        const double issue = in.date(2);
        const double rate = in.number(3);
        const double other = in.number(4);
        const int basis = M100::wholeNumber(in.numberOr(5, 0.0));
        if (!in.ok()) return in.error();
        const Dates dates = datesOf(settlement, maturity);
        bool issueValid = true;
        const QDate issued = M100::wholeDate(issue, &issueValid);
        if (!dates.valid || !issueValid || rate < 0.0 || (priceWanted ? other < 0.0 : other <= 0.0)
            || !DayCount::validBasis(basis)) {
            return Err::Num;
        }
        const double issueToMaturity = DayCount::yearFrac(issued, dates.to, basis);
        const double issueToSettlement = DayCount::yearFrac(issued, dates.from, basis);
        const double settlementToMaturity = DayCount::yearFrac(dates.from, dates.to, basis);
        if (priceWanted) {
            const double value = (1.0 + issueToMaturity * rate) / (1.0 + settlementToMaturity * other) - issueToSettlement * rate;
            return finite(100.0 * value);
        }
        const double ratio = (1.0 + issueToMaturity * rate) / (other / 100.0 + issueToSettlement * rate);
        return divided(ratio - 1.0, settlementToMaturity);
    }};
}

// Treasury bills: settlement, maturity (at most a year away), then the rate
// or the price. The days are the actual days from settlement to maturity.
FunctionSpec treasuryBill(std::function<Value(double days, double amount)> compute)
{
    return FunctionSpec{3, 3, false, [compute](EvalContext &, const QVector<Arg> &args) -> Value {
        ArgReader in(args);
        const double settlement = in.date(0);
        const double maturity = in.date(1);
        const double amount = in.number(2);
        if (!in.ok()) return in.error();
        const Dates dates = datesOf(settlement, maturity);
        if (!dates.valid || !(amount > 0.0) || dates.to > dates.from.addYears(1)) return Err::Num;
        return compute(double(dates.from.daysTo(dates.to)), amount);
    }};
}

} // namespace

void registerBondFunctions(QHash<QString, FunctionSpec> &r)
{
    r.insert(QStringLiteral("COUPDAYBS"), couponFunction([](const Coupon &c) { return Value(c.daysFromStart); }));
    r.insert(QStringLiteral("COUPDAYS"), couponFunction([](const Coupon &c) { return Value(c.periodDays); }));
    r.insert(QStringLiteral("COUPDAYSNC"), couponFunction([](const Coupon &c) { return Value(c.daysToNext); }));
    r.insert(QStringLiteral("COUPNCD"), couponFunction([](const Coupon &c) { return Value(serialFromDate(c.next)); }));
    r.insert(QStringLiteral("COUPPCD"), couponFunction([](const Coupon &c) { return Value(serialFromDate(c.previous)); }));
    r.insert(QStringLiteral("COUPNUM"), couponFunction([](const Coupon &c) { return Value(double(c.count)); }));

    r.insert(QStringLiteral("PRICE"), FunctionSpec{6, 7, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        BondArgs b;
        const Value err = bondArguments(args, false, &b);
        return isErr(err) ? err : finite(bondPrice(b.rate, b.other, b.redemption, b.frequency, b.cp));
    }});
    r.insert(QStringLiteral("YIELD"), FunctionSpec{6, 7, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        BondArgs b;
        const Value err = bondArguments(args, true, &b);
        return isErr(err) ? err : yieldOf(b);
    }});
    r.insert(QStringLiteral("DURATION"), durationFunction(false));
    r.insert(QStringLiteral("MDURATION"), durationFunction(true));

    // DISC(settlement, maturity, pr, redemption) and its relatives.
    r.insert(QStringLiteral("DISC"), discountFunction([](const Discount &d) {
        return divided((d.second - d.first) / d.second, d.yearFraction);
    }));
    r.insert(QStringLiteral("PRICEDISC"), discountFunction([](const Discount &d) {
        return finite(d.second * (1.0 - d.first * d.yearFraction));
    }));
    r.insert(QStringLiteral("YIELDDISC"), discountFunction([](const Discount &d) {
        return divided((d.second - d.first) / d.first, d.yearFraction);
    }));
    r.insert(QStringLiteral("INTRATE"), discountFunction([](const Discount &d) {
        return divided((d.second - d.first) / d.first, d.yearFraction);
    }));
    r.insert(QStringLiteral("RECEIVED"), discountFunction([](const Discount &d) {
        return divided(d.first, 1.0 - d.second * d.yearFraction);
    }));

    r.insert(QStringLiteral("ACCRINTM"), FunctionSpec{3, 5, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        return accruedInterestAtMaturity(args);
    }});
    r.insert(QStringLiteral("PRICEMAT"), maturityFunction(true));
    r.insert(QStringLiteral("YIELDMAT"), maturityFunction(false));

    r.insert(QStringLiteral("TBILLPRICE"), treasuryBill([](double days, double discount) {
        return finite(100.0 * (1.0 - discount * days / 360.0));
    }));
    r.insert(QStringLiteral("TBILLYIELD"), treasuryBill([](double days, double price) {
        return finite((100.0 - price) / price * 360.0 / days);
    }));
    r.insert(QStringLiteral("TBILLEQ"), treasuryBill([](double days, double discount) {
        const double denominator = 360.0 - discount * days;
        return denominator > 0.0 ? finite(365.0 * discount / denominator) : Value(Err::Num);
    }));
}

} // namespace QindaOffice::Calc
