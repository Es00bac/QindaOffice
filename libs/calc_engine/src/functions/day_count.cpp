// SPDX-License-Identifier: GPL-3.0-or-later
// Day-count conventions and coupon schedules; see day_count.h.

#include "day_count.h"

#include <algorithm>
#include <cmath>

namespace QindaOffice::Calc::DayCount {

namespace {

int daysInYear(int year)
{
    return QDate::isLeapYear(year) ? 366 : 365;
}

int daysInMonthOf(int year, int month)
{
    return QDate(year, month, 1).daysInMonth();
}

// 30/360 US (NASD) as YEARFRAC counts it: a 31st becomes the 30th, the end
// date follows to the 30th when the start is on the 30th, and a start on the
// last day of February is the 30th (taking an end on the last day of
// February with it).
int days360Us(const QDate &from, const QDate &to)
{
    int d1 = from.day();
    int d2 = to.day();
    if (d1 == 31) {
        d1 = 30;
    }
    if (d1 == 30 && d2 == 31) {
        d2 = 30;
    } else if (from.month() == 2 && d1 == daysInMonthOf(from.year(), 2)) {
        d1 = 30;
        if (to.month() == 2 && d2 == daysInMonthOf(to.year(), 2)) {
            d2 = 30;
        }
    }
    return (to.year() - from.year()) * 360 + (to.month() - from.month()) * 30 + (d2 - d1);
}

int days360European(const QDate &from, const QDate &to)
{
    const int d1 = std::min(from.day(), 30);
    const int d2 = std::min(to.day(), 30);
    return (to.year() - from.year()) * 360 + (to.month() - from.month()) * 30 + (d2 - d1);
}

// The year length behind actual/actual for from <= to (YEARFRAC basis 1): the
// year's own length inside one year, the average length of the calendar years
// touched when the span is longer than a year.
double actualYearLength(const QDate &from, const QDate &to)
{
    const int y1 = from.year();
    const int y2 = to.year();
    if (y1 == y2) {
        return daysInYear(y1);
    }
    const bool withinAYear = y2 == y1 + 1
        && (from.month() > to.month() || (from.month() == to.month() && from.day() >= to.day()));
    if (withinAYear) {
        if (QDate::isLeapYear(y1) && from.month() <= 2) {
            return 366; // the span starts before Feb 29 of a leap year
        }
        if (QDate::isLeapYear(y2) && (to.month() > 2 || (to.month() == 2 && to.day() == 29))) {
            return 366;
        }
        return 365;
    }
    double total = 0;
    for (int y = y1; y <= y2; ++y) {
        total += daysInYear(y);
    }
    return total / double(y2 - y1 + 1);
}

} // namespace

bool isLastDayOfMonth(const QDate &date)
{
    return date.day() == date.daysInMonth();
}

QDate shiftMonths(const QDate &date, int months, bool lastDay)
{
    const int index = date.year() * 12 + (date.month() - 1) + months;
    const int year = index / 12 - (index % 12 < 0 ? 1 : 0);
    const int month = ((index % 12) + 12) % 12 + 1;
    const int last = daysInMonthOf(year, month);
    return QDate(year, month, lastDay ? last : std::min(date.day(), last));
}

int days(const QDate &from, const QDate &to, int basis)
{
    if (to < from) {
        return -days(to, from, basis);
    }
    switch (basis) {
    case 0: return days360Us(from, to);
    case 4: return days360European(from, to);
    default: return int(from.daysTo(to));
    }
}

double yearFrac(const QDate &a, const QDate &b, int basis)
{
    if (a == b) {
        return 0.0;
    }
    const QDate from = std::min(a, b);
    const QDate to = std::max(a, b);
    const double length = basis == 1 ? actualYearLength(from, to) : (basis == 3 ? 365.0 : 360.0);
    return double(days(from, to, basis)) / length;
}

Coupon coupon(const QDate &settlement, const QDate &maturity, int frequency, int basis)
{
    const int step = 12 / frequency;
    const bool lastDay = isLastDayOfMonth(maturity);
    const auto date = [&](int k) { return shiftMonths(maturity, -k * step, lastDay); };
    // The first k >= 1 whose date is on or before settlement.
    const int months = (maturity.year() - settlement.year()) * 12 + (maturity.month() - settlement.month());
    int k = std::max(1, months / step);
    while (date(k) > settlement) {
        ++k;
    }
    while (k > 1 && date(k - 1) <= settlement) {
        --k;
    }
    Coupon out;
    out.previous = date(k);
    out.next = date(k - 1);
    out.count = k;
    const bool thirty360 = basis == 0 || basis == 4;
    out.daysFromStart = days(out.previous, settlement, basis);
    out.periodDays = basis == 1 ? double(out.previous.daysTo(out.next))
                                : (basis == 3 ? 365.0 : 360.0) / frequency;
    // For the 30/360 bases Excel counts the days to the next coupon as what
    // is left of the nominal period, so the two parts always add up to E.
    out.daysToNext = thirty360 ? out.periodDays - out.daysFromStart : double(settlement.daysTo(out.next));
    return out;
}

Grid::Grid(const QDate &anchor, int frequency)
    : m_anchor(anchor)
    , m_frequency(frequency)
    , m_step(12 / frequency)
    , m_lastDay(isLastDayOfMonth(anchor))
{
}

QDate Grid::at(int period) const
{
    return shiftMonths(m_anchor, period * m_step, m_lastDay);
}

int Grid::periodOf(const QDate &date) const
{
    const int months = (date.year() - m_anchor.year()) * 12 + (date.month() - m_anchor.month());
    int i = months >= 0 ? months / m_step : -((-months + m_step - 1) / m_step);
    while (at(i) > date) {
        --i;
    }
    while (at(i + 1) <= date) {
        ++i;
    }
    return i;
}

double Grid::normalLength(int period, int basis) const
{
    if (basis == 1) {
        return double(at(period).daysTo(at(period + 1)));
    }
    return (basis == 3 ? 365.0 : 360.0) / m_frequency;
}

double Grid::periodsBetween(const QDate &from, const QDate &to, int basis) const
{
    if (to <= from) {
        return 0.0;
    }
    if (basis != 1) {
        // AGENT-GUARD: count the whole span in one go for every basis but 1.
        // Every period has the same normal length there, and 30/360 counts do
        // not add up piecewise across a February end or a 31st (8/29 to 6/7
        // is 278 days, but 8/29 to 2/28 plus 2/28 to 6/7 is 179 + 97): summing
        // quasi-coupon pieces would disagree with Excel and YEARFRAC.
        return double(days(from, to, basis)) / normalLength(0, basis);
    }
    double sum = 0.0;
    for (int i = periodOf(from);; ++i) {
        const QDate start = at(i);
        const QDate end = at(i + 1);
        if (start >= to) {
            break;
        }
        sum += double(days(std::max(from, start), std::min(to, end), basis)) / normalLength(i, basis);
    }
    return sum;
}

} // namespace QindaOffice::Calc::DayCount
