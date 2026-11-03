// SPDX-License-Identifier: GPL-3.0-or-later
// Statistical functions added for Excel interchange (M61, D-069): the
// Excel 2010 spellings (PERCENTILE.INC/EXC, QUARTILE.INC/EXC, MODE.SNGL,
// RANK.AVG, COVARIANCE.P/S), DEVSQ, and the normal distribution family
// (NORM.DIST, NORM.S.DIST, NORM.INV, NORM.S.INV, STANDARDIZE and their
// pre-2010 names). Registered after statistical.cpp, so MODE here replaces
// the old one, whose tie-break followed hash order instead of the data.

#include "functions.h"

#include "../eval_array.h"
#include "stats_math.h"

#include <cmath>
#include <numeric>

namespace QindaOffice::Calc {

namespace {

// Every number the arguments carry, in data order. Text is skipped (the
// engine's rule for aggregates, shared with SUM); the first error wins.
Value orderedNumbers(const EvalContext &ctx, const QVector<Arg> &args, qsizetype first, qsizetype last,
                     QVector<double> *out)
{
    for (qsizetype i = first; i <= last && i < args.size(); ++i) {
        QVector<Value> values;
        if (const Value err = flatArgValues(ctx, args.at(i), &values); isErr(err)) {
            return err;
        }
        for (const Value &v : std::as_const(values)) {
            if (isBlank(v) || isText(v)) {
                continue;
            }
            if (const auto d = toNumber(v)) {
                out->append(*d);
            }
        }
    }
    return {};
}

// Linear interpolation at a fractional 0-based rank of sorted data.
double interpolate(const QVector<double> &sorted, double rank)
{
    const auto lower = qsizetype(std::floor(rank));
    const qsizetype upper = qMin(lower + 1, sorted.size() - 1);
    return sorted.at(lower) + (sorted.at(upper) - sorted.at(lower)) * (rank - double(lower));
}

// PERCENTILE.EXC rank rule: k*(n+1) must land inside 1..n.
Value percentileExclusive(QVector<double> nums, double k)
{
    std::sort(nums.begin(), nums.end());
    const double n = double(nums.size());
    if (nums.isEmpty() || k <= 0.0 || k >= 1.0) return Err::Num;
    const double rank = k * (n + 1.0);
    if (rank < 1.0 || rank > n) return Err::Num;
    return interpolate(nums, rank - 1.0);
}

FunctionSpec exclusive(bool quartile)
{
    return FunctionSpec{2, 2, false, [quartile](EvalContext &ctx, const QVector<Arg> &args) -> Value {
        QVector<double> nums;
        if (const Value err = orderedNumbers(ctx, args, 0, 0, &nums); isErr(err)) return err;
        const Value kValue = scalarOrValue(args.at(1));
        if (isErr(kValue)) return kValue;
        const auto k = toNumber(kValue);
        if (!k) return Err::Value;
        if (!quartile) return percentileExclusive(nums, *k);
        const double quart = std::floor(*k);
        if (quart <= 0.0 || quart >= 4.0) return Err::Num;
        return percentileExclusive(nums, quart / 4.0);
    }};
}

// Pairs of numbers from two equally shaped arguments, skipping any pair
// where either side is not a number (Excel's rule for COVARIANCE/CORREL).
Value numberPairs(const EvalContext &ctx, const Arg &a, const Arg &b, QVector<double> *xs,
                  QVector<double> *ys)
{
    QVector<Value> av;
    QVector<Value> bv;
    if (const Value err = flatArgValues(ctx, a, &av); isErr(err)) return err;
    if (const Value err = flatArgValues(ctx, b, &bv); isErr(err)) return err;
    if (av.size() != bv.size()) return Err::NA;
    for (qsizetype i = 0; i < av.size(); ++i) {
        if (isNumber(av.at(i)) && isNumber(bv.at(i))) {
            xs->append(std::get<double>(av.at(i)));
            ys->append(std::get<double>(bv.at(i)));
        }
    }
    return {};
}

FunctionSpec covariance(bool sample)
{
    return FunctionSpec{2, 2, false, [sample](EvalContext &ctx, const QVector<Arg> &args) -> Value {
        QVector<double> xs;
        QVector<double> ys;
        if (const Value err = numberPairs(ctx, args.at(0), args.at(1), &xs, &ys); isErr(err)) return err;
        const double n = double(xs.size());
        if (n < (sample ? 2.0 : 1.0)) return Err::Div0;
        const double mx = std::accumulate(xs.begin(), xs.end(), 0.0) / n;
        const double my = std::accumulate(ys.begin(), ys.end(), 0.0) / n;
        double acc = 0.0;
        for (qsizetype i = 0; i < xs.size(); ++i) {
            acc += (xs.at(i) - mx) * (ys.at(i) - my);
        }
        return acc / (sample ? n - 1.0 : n);
    }};
}

// The leading arguments as numbers (errors propagate, text is #VALUE!).
Value scalars(const QVector<Arg> &args, int count, double *out)
{
    for (int i = 0; i < count; ++i) {
        const Value v = scalarOrValue(args.at(i));
        if (isErr(v)) return v;
        const auto d = toNumber(v);
        if (!d) return Err::Value;
        out[i] = *d;
    }
    return {};
}

FunctionSpec normalDistribution(bool standard, bool cumulativeArgument)
{
    const int count = (standard ? 1 : 3) + (cumulativeArgument ? 1 : 0);
    return FunctionSpec{count, count, false, [standard, cumulativeArgument](EvalContext &, const QVector<Arg> &args) -> Value {
        double v[4] = {0, 0, 1, 1};
        if (const Value err = scalars(args, int(args.size()), v); isErr(err)) return err;
        const double mean = standard ? 0.0 : v[1];
        const double sd = standard ? 1.0 : v[2];
        const bool cumulative = !cumulativeArgument || v[args.size() - 1] != 0.0;
        if (sd <= 0.0) return Err::Num;
        const double z = (v[0] - mean) / sd;
        return cumulative ? StatsMath::normalCdf(z) : StatsMath::normalDensity(z) / sd;
    }};
}

FunctionSpec normalInverse(bool standard)
{
    const int count = standard ? 1 : 3;
    return FunctionSpec{count, count, false, [standard](EvalContext &, const QVector<Arg> &args) -> Value {
        double v[3] = {0, 0, 1};
        if (const Value err = scalars(args, int(args.size()), v); isErr(err)) return err;
        const double mean = standard ? 0.0 : v[1];
        const double sd = standard ? 1.0 : v[2];
        if (v[0] <= 0.0 || v[0] >= 1.0 || sd <= 0.0) return Err::Num;
        return mean + sd * StatsMath::normalQuantile(v[0]);
    }};
}

} // namespace

void registerStatisticalMoreFunctions(QHash<QString, FunctionSpec> &r)
{
    r.insert(QStringLiteral("PERCENTILE.INC"), r.value(QStringLiteral("PERCENTILE")));
    r.insert(QStringLiteral("QUARTILE.INC"), r.value(QStringLiteral("QUARTILE")));
    r.insert(QStringLiteral("PERCENTILE.EXC"), exclusive(false));
    r.insert(QStringLiteral("QUARTILE.EXC"), exclusive(true));
    // MODE: the most frequent value; on a tie, the one met first in the
    // data (Excel's rule — the old version's choice followed hash order).
    const FunctionSpec mode{1, 255, false, [](EvalContext &ctx, const QVector<Arg> &args) -> Value {
        QVector<double> nums;
        if (const Value err = orderedNumbers(ctx, args, 0, args.size() - 1, &nums); isErr(err)) return err;
        QHash<double, int> counts;
        for (const double x : std::as_const(nums)) {
            ++counts[x];
        }
        int best = 1;
        std::optional<double> winner;
        for (const double x : std::as_const(nums)) {
            if (counts.value(x) > best) {
                best = counts.value(x);
                winner = x;
            }
        }
        return winner.has_value() ? Value(*winner) : Value(Err::NA);
    }};
    r.insert(QStringLiteral("MODE"), mode);
    r.insert(QStringLiteral("MODE.SNGL"), mode);
    // RANK.AVG(number, ref, [order]): ties share the average of their ranks.
    r.insert(QStringLiteral("RANK.AVG"),
             FunctionSpec{2, 3, false, [](EvalContext &ctx, const QVector<Arg> &args) -> Value {
                 const Value xValue = scalarOrValue(args.at(0));
                 if (isErr(xValue)) return xValue;
                 const auto x = toNumber(xValue);
                 if (!x) return Err::Value;
                 QVector<double> nums;
                 if (const Value err = orderedNumbers(ctx, args, 1, 1, &nums); isErr(err)) return err;
                 const bool ascending = args.size() > 2 && scalarNumber(args.at(2)).value_or(0.0) != 0.0;
                 double before = 0.0;
                 double equal = 0.0;
                 for (const double n : std::as_const(nums)) {
                     if (n == *x) {
                         equal += 1.0;
                     } else if (ascending ? n < *x : n > *x) {
                         before += 1.0;
                     }
                 }
                 if (equal == 0.0) return Err::NA;
                 return before + (equal + 1.0) / 2.0;
             }});
    r.insert(QStringLiteral("COVARIANCE.P"), covariance(false));
    r.insert(QStringLiteral("COVAR"), covariance(false));
    r.insert(QStringLiteral("COVARIANCE.S"), covariance(true));
    // DEVSQ: the sum of squared deviations from the mean.
    r.insert(QStringLiteral("DEVSQ"),
             FunctionSpec{1, 255, false, [](EvalContext &ctx, const QVector<Arg> &args) -> Value {
                 QVector<double> nums;
                 if (const Value err = orderedNumbers(ctx, args, 0, args.size() - 1, &nums); isErr(err)) return err;
                 if (nums.isEmpty()) return Err::Num;
                 const double mean = std::accumulate(nums.begin(), nums.end(), 0.0) / double(nums.size());
                 double acc = 0.0;
                 for (const double x : std::as_const(nums)) {
                     acc += (x - mean) * (x - mean);
                 }
                 return acc;
             }});
    r.insert(QStringLiteral("NORM.DIST"), normalDistribution(false, true));
    r.insert(QStringLiteral("NORMDIST"), normalDistribution(false, true));
    r.insert(QStringLiteral("NORM.S.DIST"), normalDistribution(true, true));
    r.insert(QStringLiteral("NORMSDIST"), normalDistribution(true, false));
    r.insert(QStringLiteral("NORM.INV"), normalInverse(false));
    r.insert(QStringLiteral("NORMINV"), normalInverse(false));
    r.insert(QStringLiteral("NORM.S.INV"), normalInverse(true));
    r.insert(QStringLiteral("NORMSINV"), normalInverse(true));
    r.insert(QStringLiteral("STANDARDIZE"),
             FunctionSpec{3, 3, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
                 double v[3] = {0, 0, 0};
                 if (const Value err = scalars(args, 3, v); isErr(err)) return err;
                 if (v[2] <= 0.0) return Err::Num;
                 return (v[0] - v[1]) / v[2];
             }});
}

} // namespace QindaOffice::Calc
