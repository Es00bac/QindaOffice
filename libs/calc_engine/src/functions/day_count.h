// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Day-count conventions and coupon schedules (M100, D-116): the one place
// that knows how Excel counts days between two dates for a `basis` 0-4, shared
// by YEARFRAC and by every bond, discount-security and depreciation function.
//
// AGENT-CONTRACT: YEARFRAC (date.cpp) and the financial functions of
// financial_bonds.cpp / financial_odd.cpp / financial_depr.cpp all count days
// through days() and yearFrac() below; a second copy of the 30/360 or the
// actual/actual rule would let YEARFRAC and DISC disagree about the same two
// dates. The rules are Excel's: basis 0 is 30/360 US (NASD, with its
// end-of-February cases), 1 actual/actual with the average-year denominator
// when the span is longer than a year, 2 actual/360, 3 actual/365, 4 30/360
// European.

#include <QDate>

namespace QindaOffice::Calc::DayCount {

[[nodiscard]] constexpr bool validBasis(int basis) { return basis >= 0 && basis <= 4; }
[[nodiscard]] constexpr bool validFrequency(int frequency)
{
    return frequency == 1 || frequency == 2 || frequency == 4;
}

[[nodiscard]] bool isLastDayOfMonth(const QDate &date);

// `date` moved by whole months. The day is kept as far as the target month
// has it, and `lastDay` pins the result to the month's last day.
[[nodiscard]] QDate shiftMonths(const QDate &date, int months, bool lastDay);

// Days from `from` to `to` counted by `basis` (negative when to < from).
[[nodiscard]] int days(const QDate &from, const QDate &to, int basis);

// YEARFRAC: the fraction of a year between two dates, in either order.
[[nodiscard]] double yearFrac(const QDate &a, const QDate &b, int basis);

// One coupon period as COUPDAYBS ... COUPPCD see it (settlement < maturity).
struct Coupon {
    QDate previous;           // COUPPCD: the last coupon date on or before settlement
    QDate next;               // COUPNCD: the first coupon date after settlement
    int count = 0;            // COUPNUM: coupons from settlement to maturity
    double daysFromStart = 0; // A   - COUPDAYBS
    double daysToNext = 0;    // DSC - COUPDAYSNC
    double periodDays = 0;    // E   - COUPDAYS
};

// Coupon dates run back from maturity in steps of 12/frequency months; a
// maturity on the last day of its month puts every coupon on a month's last
// day. `frequency` and `basis` must be valid.
[[nodiscard]] Coupon coupon(const QDate &settlement, const QDate &maturity, int frequency, int basis);

// A regular series of coupon dates through `anchor` that reaches before and
// after it: the quasi-coupon periods of the odd first and last coupon
// functions and of ACCRINT (periods are numbered from the anchor, negative
// ones before it).
class Grid {
public:
    Grid(const QDate &anchor, int frequency);

    [[nodiscard]] QDate at(int period) const;
    // The period [at(i), at(i + 1)) holding `date`.
    [[nodiscard]] int periodOf(const QDate &date) const;
    // The length of period `i` as the basis counts a "normal" period: the
    // actual days for basis 1, 360/f for 0, 2 and 4, 365/f for 3.
    [[nodiscard]] double normalLength(int period, int basis) const;
    // How many coupon periods two dates span (from <= to): the days between
    // them over the normal length, summed period by period for basis 1 where
    // the periods differ in length.
    [[nodiscard]] double periodsBetween(const QDate &from, const QDate &to, int basis) const;
    [[nodiscard]] int frequency() const { return m_frequency; }

private:
    QDate m_anchor;
    int m_frequency;
    int m_step;
    bool m_lastDay;
};

} // namespace QindaOffice::Calc::DayCount
