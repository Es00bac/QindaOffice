// SPDX-License-Identifier: GPL-3.0-or-later
// FORECAST.ETS input: the values and timeline put on a regular grid, and the
// detection of the season length (forecast_ets.h).

#include "forecast_ets.h"

#include "stats_math.h"

#include "../eval_array.h"

#include <QDate>

#include <algorithm>
#include <cmath>

namespace QindaOffice::Calc::Stats {

namespace {

constexpr qint64 kMaxGridSteps = 1000000;
constexpr double kStepTolerance = 1e-7;

// True when every gap between the (sorted, distinct) stamps is a whole
// multiple of the smallest one; that smallest gap is the step.
bool regularStep(const QVector<double> &stamps, double *step)
{
    double smallest = INFINITY;
    for (qsizetype i = 0; i + 1 < stamps.size(); ++i) {
        smallest = std::min(smallest, stamps.at(i + 1) - stamps.at(i));
    }
    if (!(smallest > 0.0) || !std::isfinite(smallest)) {
        return false;
    }
    for (qsizetype i = 0; i + 1 < stamps.size(); ++i) {
        const double ratio = (stamps.at(i + 1) - stamps.at(i)) / smallest;
        if (std::fabs(ratio - std::round(ratio)) > kStepTolerance * std::max(1.0, ratio)) {
            return false;
        }
    }
    *step = smallest;
    return true;
}

double monthIndex(const QDate &date)
{
    return double(date.year()) * 12.0 + double(date.month() - 1);
}

// Whole-day stamps that fall on one day of the month (or all on its last
// day): a monthly, quarterly or yearly series, whose gaps in days differ.
bool monthlyStamps(const QVector<double> &stamps, QVector<double> *months, int *dayOfMonth)
{
    bool sameDay = true;
    bool allMonthEnd = true;
    int first = 0;
    for (const double stamp : stamps) {
        if (stamp != std::floor(stamp) || stamp < 1.0 || stamp > 2958465.0) {
            return false;
        }
        const QDate date = dateFromSerial(stamp);
        if (first == 0) {
            first = date.day();
        }
        sameDay = sameDay && date.day() == first;
        allMonthEnd = allMonthEnd && date.day() == date.daysInMonth();
        months->append(monthIndex(date));
    }
    if (!allMonthEnd && !(sameDay && first <= 28)) {
        return false;
    }
    *dayOfMonth = allMonthEnd ? 0 : first;
    return true;
}

double aggregate(QVector<double> group, int method)
{
    switch (method) {
    case 2: // COUNT
    case 3: // COUNTA
        return double(group.size());
    case 4: // MAX
        return *std::max_element(group.begin(), group.end());
    case 5: { // MEDIAN
        std::sort(group.begin(), group.end());
        const qsizetype mid = group.size() / 2;
        return group.size() % 2 == 1 ? group.at(mid) : (group.at(mid - 1) + group.at(mid)) / 2.0;
    }
    case 6: // MIN
        return *std::min_element(group.begin(), group.end());
    case 7: { // SUM
        double sum = 0.0;
        for (const double v : group) {
            sum += v;
        }
        return sum;
    }
    default: { // 1: AVERAGE
        double sum = 0.0;
        for (const double v : group) {
            sum += v;
        }
        return sum / double(group.size());
    }
    }
}

} // namespace

bool EtsSeries::positionOf(double stamp, double *position) const
{
    if (!monthly) {
        *position = (stamp - origin) / step;
        return std::isfinite(*position);
    }
    if (stamp < 1.0 || stamp > 2958465.0) {
        return false;
    }
    const QDate date = dateFromSerial(stamp);
    const int reference = dayOfMonth == 0 ? date.daysInMonth() : dayOfMonth;
    const double fraction = double(date.day() - reference) / double(date.daysInMonth());
    *position = (monthIndex(date) + fraction - origin) / step;
    return true;
}

Value readEtsSeries(const EvalContext &ctx, const Arg &valuesArg, const Arg &timelineArg, int completion,
                    int aggregation, EtsSeries *out)
{
    ArrayValue gridValues;
    ArrayValue gridTimes;
    if (const Value err = arrayFromArg(ctx, valuesArg, &gridValues); isErr(err)) {
        return err;
    }
    if (const Value err = arrayFromArg(ctx, timelineArg, &gridTimes); isErr(err)) {
        return err;
    }
    if (gridValues.cells.size() != gridTimes.cells.size()) {
        return Err::NA;
    }
    if ((completion != 0 && completion != 1) || aggregation < 1 || aggregation > 7) {
        return Err::Num;
    }
    QVector<QPair<double, double>> pairs; // (time stamp, value); a blank value is a missing point
    for (qsizetype i = 0; i < gridValues.cells.size(); ++i) {
        const Value &time = gridTimes.cells.at(i);
        const Value &value = gridValues.cells.at(i);
        if (isErr(time)) {
            return time;
        }
        if (isErr(value)) {
            return value;
        }
        if (!isNumber(time)) {
            return Err::Value;
        }
        if (isBlank(value)) {
            continue;
        }
        if (!isNumber(value)) {
            return Err::Value;
        }
        pairs.append({std::get<double>(time), std::get<double>(value)});
    }
    std::stable_sort(pairs.begin(), pairs.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    QVector<double> stamps;
    QVector<double> aggregated;
    for (qsizetype i = 0; i < pairs.size();) {
        qsizetype end = i;
        QVector<double> group;
        while (end < pairs.size() && pairs.at(end).first == pairs.at(i).first) {
            group.append(pairs.at(end).second);
            ++end;
        }
        stamps.append(pairs.at(i).first);
        aggregated.append(aggregate(group, aggregation));
        i = end;
    }
    if (stamps.size() < 3) {
        return Err::Value;
    }

    // The grid: a constant step in the stamps themselves, or in months.
    QVector<double> coordinates = stamps;
    double step = 1.0;
    out->monthly = false;
    out->dayOfMonth = 0;
    if (!regularStep(stamps, &step)) {
        QVector<double> months;
        int day = 0;
        coordinates.clear();
        if (!monthlyStamps(stamps, &months, &day) || !regularStep(months, &step)) {
            return Err::Num; // no constant step can be identified
        }
        coordinates = months;
        out->monthly = true;
        out->dayOfMonth = day;
    }
    const double span = std::round((coordinates.last() - coordinates.first()) / step);
    if (span + 1.0 > double(kMaxGridSteps)) {
        return Err::Num;
    }
    const qsizetype n = qsizetype(span) + 1;
    out->values.fill(0.0, n);
        QVector<qsizetype> positions(stamps.size());
    for (qsizetype i = 0; i < stamps.size(); ++i) {
        positions[i] = qsizetype(std::llround((coordinates.at(i) - coordinates.first()) / step));
        out->values[positions.at(i)] = aggregated.at(i);
    }
    if (completion == 1) {
        for (qsizetype i = 0; i + 1 < positions.size(); ++i) {
            const qsizetype a = positions.at(i);
            const qsizetype b = positions.at(i + 1);
            for (qsizetype k = a + 1; k < b; ++k) {
                out->values[k] = out->values.at(a) + (out->values.at(b) - out->values.at(a)) * double(k - a) / double(b - a);
            }
        }
    }
    out->origin = coordinates.first();
    out->step = step;
    return {};
}

// How strongly a season of length `period` is present: the series is
// detrended by a centred moving average one season long (which removes a
// straight line and averages a repeating pattern to its mean), and the
// remainder is analysed by phase - a one-way analysis of variance of the
// `period` phase means. Returns false when the test cannot be made; otherwise
// the p-value of the F statistic and the adjusted share of variance the
// phases explain.
bool seasonalStrength(const QVector<double> &y, const QVector<double> &prefix, int period, double *pValue,
                      double *adjusted)
{
    const qsizetype n = y.size();
    const bool even = period % 2 == 0;
    const qsizetype half = even ? period / 2 : (period - 1) / 2;
    QVector<double> sum(period, 0.0);
    QVector<qsizetype> count(period, 0);
    double total = 0.0;
    double totalSquares = 0.0;
    qsizetype used = 0;
    for (qsizetype t = half; t + half < n; ++t) {
        double average = 0.0;
        if (even) {
            // 2 x period moving average: half weight on both ends.
            average = (prefix.at(t + half) - prefix.at(t - half + 1) + 0.5 * (y.at(t - half) + y.at(t + half)))
                / double(period);
        } else {
            average = (prefix.at(t + half + 1) - prefix.at(t - half)) / double(period);
        }
        const double d = y.at(t) - average;
        const int phase = int(t % period);
        sum[phase] += d;
        ++count[phase];
        total += d;
        totalSquares += d * d;
        ++used;
    }
    if (used - period < 3) {
        return false;
    }
    for (const qsizetype c : std::as_const(count)) {
        if (c == 0) {
            return false;
        }
    }
    const double grand = total / double(used);
    const double sst = totalSquares - double(used) * grand * grand;
    if (!(sst > 1e-24 * (totalSquares + 1e-300))) {
        return false;
    }
    double ssb = 0.0;
    for (int j = 0; j < period; ++j) {
        const double m = sum.at(j) / double(count.at(j)) - grand;
        ssb += double(count.at(j)) * m * m;
    }
    const double ssw = std::max(0.0, sst - ssb);
    const double dfBetween = double(period - 1);
    const double dfWithin = double(used - period);
    *adjusted = 1.0 - (ssw / dfWithin) / (sst / double(used - 1));
    *pValue = ssw <= 1e-14 * sst ? 0.0 : StatsMath::fTails((ssb / dfBetween) / (ssw / dfWithin), dfBetween, dfWithin).upper;
    return true;
}

int detectSeasonality(const QVector<double> &all)
{
    // The most recent values only, so that the cost stays near n^2 / 2 for n <= 6000.
    const qsizetype n = std::min<qsizetype>(all.size(), 6000);
    const QVector<double> y = all.mid(all.size() - n);
    if (n < 6) {
        return 1;
    }
    QVector<double> prefix(n + 1, 0.0); // prefix[i] = y[0] + ... + y[i-1]
    for (qsizetype i = 0; i < n; ++i) {
        prefix[i + 1] = prefix.at(i) + y.at(i);
    }
    const int maxPeriod = int(std::min<qsizetype>(n / 2, 8760));
    if (maxPeriod < 2) {
        return 1;
    }
    // Bonferroni: one test per candidate length, 1 % overall.
    const double level = 0.01 / double(maxPeriod - 1);
    QVector<int> found;
    QVector<double> strength;
    double best = 0.0;
    for (int period = 2; period <= maxPeriod; ++period) {
        double p = 1.0;
        double adjusted = 0.0;
        if (seasonalStrength(y, prefix, period, &p, &adjusted) && p <= level && adjusted > 0.25) {
            found.append(period);
            strength.append(adjusted);
            best = std::max(best, adjusted);
        }
    }
    // The best-explained length - or a shorter significant one, explaining
    // nearly as much, of which it is (nearly) a multiple: a year of months is
    // also half a two-year pattern, and noise may favour 23 or 25 over 24 / 2 x 12.
    // Lengths merely close to the best (23 beside 24) do not count.
    qsizetype chosen = -1;
    for (qsizetype i = 0; i < found.size(); ++i) {
        if (chosen < 0 || strength.at(i) > strength.at(chosen) + 1e-12) {
            chosen = i;
        }
    }
    if (chosen < 0) {
        return 1;
    }
    const int longest = found.at(chosen);
    for (qsizetype i = 0; i < found.size() && found.at(i) < longest; ++i) {
        const int shorter = found.at(i);
        const int multiple = int(std::lround(double(longest) / double(shorter)));
        if (multiple >= 2 && std::abs(longest - multiple * shorter) <= multiple && strength.at(i) >= 0.9 * best) {
            return shorter;
        }
    }
    return found.at(chosen);
}

} // namespace QindaOffice::Calc::Stats
