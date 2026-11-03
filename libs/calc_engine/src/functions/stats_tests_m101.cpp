// SPDX-License-Identifier: GPL-3.0-or-later
// M101 (D-117): the significance tests and the odd statistics — CHISQ.TEST,
// CONFIDENCE.T, F.TEST, PROB, T.TEST, Z.TEST, STEYX, MODE.MULT, STDEVPA,
// VARPA — with the pre-2010 CHITEST, FTEST, TTEST and ZTEST. The rules are
// Microsoft's help for each function; where LibreOffice 25.2 answers
// differently (a degenerate sample, mismatched sizes) the tests in
// tst_calc_stats follow the help.

#include "stats_args.h"
#include "stats_m101.h"
#include "stats_math.h"

#include <QSet>

#include <numeric>
#include <tuple>

namespace QindaOffice::Calc {

namespace {

using namespace Stats;
namespace M = StatsMath;

// An argument as a grid with no error cell in it; the error otherwise.
Value gridOf(const EvalContext &ctx, const Arg &arg, ArrayValue *grid)
{
    if (const Value err = arrayFromArg(ctx, arg, grid); isErr(err)) {
        return err;
    }
    for (const Value &v : std::as_const(grid->cells)) {
        if (isErr(v)) {
            return v;
        }
    }
    return {};
}

double mean(const QVector<double> &xs)
{
    return std::accumulate(xs.begin(), xs.end(), 0.0) / double(xs.size());
}

// Sum of squared deviations from the mean, two-pass.
double deviationSquares(const QVector<double> &xs, double m)
{
    double sum = 0.0;
    for (const double x : xs) {
        sum += (x - m) * (x - m);
    }
    return sum;
}

Value chiSquareTest(const EvalContext &ctx, const Arg &actualArg, const Arg &expectedArg)
{
    ArrayValue actual;
    ArrayValue expected;
    if (const Value err = gridOf(ctx, actualArg, &actual); isErr(err)) {
        return err;
    }
    if (const Value err = gridOf(ctx, expectedArg, &expected); isErr(err)) {
        return err;
    }
    if (actual.rows != expected.rows || actual.cols != expected.cols) {
        return Err::NA;
    }
    if (actual.rows == 1 && actual.cols == 1) {
        return Err::NA; // r = c = 1 is not allowed (Microsoft's help)
    }
    double statistic = 0.0;
    for (qsizetype i = 0; i < actual.cells.size(); ++i) {
        if (!isNumber(actual.cells.at(i)) || !isNumber(expected.cells.at(i))) {
            return Err::Value;
        }
        const double e = std::get<double>(expected.cells.at(i));
        if (e == 0.0) {
            return Err::Div0;
        }
        const double d = std::get<double>(actual.cells.at(i)) - e;
        statistic += d * d / e;
    }
    const double df = actual.rows > 1 && actual.cols > 1 ? double(actual.rows - 1) * double(actual.cols - 1)
                                                         : double(std::max(actual.rows, actual.cols) - 1);
    return finiteOrNum(M::chiSquareTails(statistic, df).upper);
}

Value fTest(const EvalContext &ctx, const Arg &first, const Arg &second)
{
    QVector<double> a;
    QVector<double> b;
    if (const Value err = gatherNumbers(ctx, first, &a); isErr(err)) {
        return err;
    }
    if (const Value err = gatherNumbers(ctx, second, &b); isErr(err)) {
        return err;
    }
    if (a.size() < 2 || b.size() < 2) {
        return Err::Div0;
    }
    const double va = deviationSquares(a, mean(a)) / double(a.size() - 1);
    const double vb = deviationSquares(b, mean(b)) / double(b.size() - 1);
    if (va == 0.0 || vb == 0.0) {
        return Err::Div0;
    }
    // Two-tailed: twice the smaller tail of F = var1 / var2.
    const M::Tails tails = M::fTails(va / vb, double(a.size() - 1), double(b.size() - 1));
    return finiteOrNum(std::min(1.0, 2.0 * std::min(tails.lower, tails.upper)));
}

Value tTest(const EvalContext &ctx, const Arg &first, const Arg &second, double tails, double type)
{
    ArrayValue ga;
    ArrayValue gb;
    if (const Value err = gridOf(ctx, first, &ga); isErr(err)) {
        return err;
    }
    if (const Value err = gridOf(ctx, second, &gb); isErr(err)) {
        return err;
    }
    if ((tails != 1.0 && tails != 2.0) || (type != 1.0 && type != 2.0 && type != 3.0)) {
        return Err::Num;
    }
    QVector<double> a;
    QVector<double> b;
    if (type == 1.0) {
        if (ga.cells.size() != gb.cells.size()) {
            return Err::NA;
        }
        for (qsizetype i = 0; i < ga.cells.size(); ++i) {
            if (isNumber(ga.cells.at(i)) && isNumber(gb.cells.at(i))) {
                a.append(std::get<double>(ga.cells.at(i)));
                b.append(std::get<double>(gb.cells.at(i)));
            }
        }
    } else {
        for (const Value &v : std::as_const(ga.cells)) {
            if (isNumber(v)) {
                a.append(std::get<double>(v));
            }
        }
        for (const Value &v : std::as_const(gb.cells)) {
            if (isNumber(v)) {
                b.append(std::get<double>(v));
            }
        }
    }
    if (a.size() < 2 || b.size() < 2) {
        return Err::Div0;
    }
    double t = 0.0;
    double df = 0.0;
    if (type == 1.0) {
        QVector<double> d(a.size());
        for (qsizetype i = 0; i < a.size(); ++i) {
            d[i] = a.at(i) - b.at(i);
        }
        const double n = double(d.size());
        const double variance = deviationSquares(d, mean(d)) / (n - 1.0);
        if (variance == 0.0) {
            return Err::Div0;
        }
        t = mean(d) / std::sqrt(variance / n);
        df = n - 1.0;
    } else {
        const double n1 = double(a.size());
        const double n2 = double(b.size());
        const double v1 = deviationSquares(a, mean(a)) / (n1 - 1.0);
        const double v2 = deviationSquares(b, mean(b)) / (n2 - 1.0);
        if (type == 2.0) {
            const double pooled = ((n1 - 1.0) * v1 + (n2 - 1.0) * v2) / (n1 + n2 - 2.0);
            if (pooled == 0.0) {
                return Err::Div0;
            }
            t = (mean(a) - mean(b)) / std::sqrt(pooled * (1.0 / n1 + 1.0 / n2));
            df = n1 + n2 - 2.0;
        } else {
            const double s1 = v1 / n1;
            const double s2 = v2 / n2;
            if (s1 + s2 == 0.0) {
                return Err::Div0;
            }
            t = (mean(a) - mean(b)) / std::sqrt(s1 + s2);
            df = (s1 + s2) * (s1 + s2) / (s1 * s1 / (n1 - 1.0) + s2 * s2 / (n2 - 1.0));
        }
    }
    return finiteOrNum(std::min(1.0, tails * M::studentTails(std::fabs(t), df).upper));
}

Value zTest(const EvalContext &ctx, const Arg &data, double x, std::optional<double> sigma)
{
    QVector<double> xs;
    if (const Value err = gatherNumbers(ctx, data, &xs); isErr(err)) {
        return err;
    }
    if (xs.isEmpty()) {
        return Err::NA;
    }
    const double n = double(xs.size());
    const double m = mean(xs);
    double sd = 0.0;
    if (sigma) {
        if (*sigma <= 0.0) {
            return Err::Num;
        }
        sd = *sigma;
    } else {
        if (xs.size() < 2) {
            return Err::Div0;
        }
        sd = std::sqrt(deviationSquares(xs, m) / (n - 1.0));
        if (sd == 0.0) {
            return Err::Div0;
        }
    }
    return finiteOrNum(M::normalTails((m - x) / (sd / std::sqrt(n))).upper);
}

// PROB(x_range, prob_range, lower_limit, [upper_limit]).
Value probability(const EvalContext &ctx, const Arg &xArg, const Arg &pArg, double lower, std::optional<double> upper)
{
    ArrayValue xs;
    ArrayValue ps;
    if (const Value err = gridOf(ctx, xArg, &xs); isErr(err)) {
        return err;
    }
    if (const Value err = gridOf(ctx, pArg, &ps); isErr(err)) {
        return err;
    }
    if (xs.cells.size() != ps.cells.size()) {
        return Err::NA;
    }
    double total = 0.0;
    double inside = 0.0;
    for (qsizetype i = 0; i < xs.cells.size(); ++i) {
        if (!isNumber(xs.cells.at(i)) || !isNumber(ps.cells.at(i))) {
            return Err::Value;
        }
        const double x = std::get<double>(xs.cells.at(i));
        const double p = std::get<double>(ps.cells.at(i));
        if (p < 0.0 || p > 1.0) {
            return Err::Num;
        }
        total += p;
        if (upper ? (x >= lower && x <= *upper) : x == lower) {
            inside += p;
        }
    }
    return std::fabs(total - 1.0) > 1e-7 ? Value(Err::Num) : Value(std::min(inside, 1.0));
}

// STEYX(known_y's, known_x's): sqrt((Syy - Sxy^2 / Sxx) / (n - 2)).
Value standardErrorYX(const EvalContext &ctx, const Arg &yArg, const Arg &xArg)
{
    ArrayValue ys;
    ArrayValue xs;
    if (const Value err = gridOf(ctx, yArg, &ys); isErr(err)) {
        return err;
    }
    if (const Value err = gridOf(ctx, xArg, &xs); isErr(err)) {
        return err;
    }
    if (ys.cells.size() != xs.cells.size()) {
        return Err::NA;
    }
    QVector<double> y;
    QVector<double> x;
    for (qsizetype i = 0; i < ys.cells.size(); ++i) {
        if (isNumber(ys.cells.at(i)) && isNumber(xs.cells.at(i))) {
            y.append(std::get<double>(ys.cells.at(i)));
            x.append(std::get<double>(xs.cells.at(i)));
        }
    }
    if (x.size() < 3) {
        return Err::Div0;
    }
    const double mx = mean(x);
    const double my = mean(y);
    double sxx = 0.0;
    double syy = 0.0;
    double sxy = 0.0;
    for (qsizetype i = 0; i < x.size(); ++i) {
        sxx += (x.at(i) - mx) * (x.at(i) - mx);
        syy += (y.at(i) - my) * (y.at(i) - my);
        sxy += (x.at(i) - mx) * (y.at(i) - my);
    }
    if (sxx == 0.0) {
        return Err::Div0;
    }
    return std::sqrt(std::max(0.0, (syy - sxy * sxy / sxx) / double(x.size() - 2)));
}

// The values STDEVPA / VARPA count: numbers, TRUE = 1, FALSE = 0, and text
// in a range or array as 0 (a typed value must still read as a number).
// AGENT-NOTE: read sparsely — empty cells are not values here, and the sparse
// reader walks every area of a union reference ((A1:A2,C1:C2), M102/D-118);
// the flat reader refuses a union, which made these four #VALUE! after the
// M101 and M102 merge (tst_calc_refops everyAcceptingFunctionReadsEveryArea).
Value gatherAllValues(const EvalContext &ctx, const Arg &arg, QVector<double> *out)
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
    if (const Value err = sparseArgValues(ctx, arg, &values); isErr(err)) {
        return err;
    }
    for (const Value &v : std::as_const(values)) {
        if (isNumber(v)) {
            out->append(std::get<double>(v));
        } else if (isBool(v)) {
            out->append(std::get<bool>(v) ? 1.0 : 0.0);
        } else if (isText(v)) {
            out->append(0.0);
        }
    }
    return {};
}

// STDEVA / VARA (sample, n - 1) and STDEVPA / VARPA (population, n).
Value deviationOfAll(const EvalContext &ctx, const QVector<Arg> &args, bool root, bool sample)
{
    QVector<double> xs;
    for (const Arg &arg : args) {
        if (const Value err = gatherAllValues(ctx, arg, &xs); isErr(err)) {
            return err;
        }
    }
    if (xs.size() < (sample ? 2 : 1)) {
        return Err::Div0;
    }
    const double variance = deviationSquares(xs, mean(xs)) / double(sample ? xs.size() - 1 : xs.size());
    return root ? std::sqrt(variance) : variance;
}

// MODE.MULT: every most-frequent value, in order of first appearance.
Arg modeMultiple(const EvalContext &ctx, const QVector<Arg> &args)
{
    QVector<double> xs;
    for (const Arg &arg : args) {
        if (const Value err = gatherNumbers(ctx, arg, &xs); isErr(err)) {
            return err;
        }
    }
    QHash<double, int> counts;
    int best = 1;
    for (const double x : std::as_const(xs)) {
        best = std::max(best, ++counts[x]);
    }
    if (best < 2) {
        return Err::NA;
    }
    ArrayValue out;
    out.cols = 1;
    QSet<double> seen;
    for (const double x : std::as_const(xs)) {
        if (counts.value(x) == best && !seen.contains(x)) {
            seen.insert(x);
            out.cells.append(x);
        }
    }
    out.rows = qint32(out.cells.size());
    return out;
}

} // namespace

void registerStatsTestFunctions(QHash<QString, FunctionSpec> &r)
{
    add(r, "CHISQ.TEST", 2, 2,
        [](EvalContext &ctx, ArgReader &a) -> Arg { return chiSquareTest(ctx, a.arg(0), a.arg(1)); }, 3);
    alias(r, "CHITEST", "CHISQ.TEST");
    add(r, "F.TEST", 2, 2, [](EvalContext &ctx, ArgReader &a) -> Arg { return fTest(ctx, a.arg(0), a.arg(1)); }, 3);
    alias(r, "FTEST", "F.TEST");
    add(r, "T.TEST", 4, 4, [](EvalContext &ctx, ArgReader &a) -> Arg {
        const double tails = std::trunc(a.number(2));
        const double type = std::trunc(a.number(3));
        return a.failed() ? a.error() : tTest(ctx, a.arg(0), a.arg(1), tails, type);
    }, 3);
    alias(r, "TTEST", "T.TEST");
    add(r, "Z.TEST", 2, 3, [](EvalContext &ctx, ArgReader &a) -> Arg {
        const double x = a.number(1);
        const double sigma = a.numberOr(2, 0.0);
        if (a.failed()) {
            return a.error();
        }
        return zTest(ctx, a.arg(0), x, a.given(2) ? std::optional<double>(sigma) : std::nullopt);
    }, 1);
    alias(r, "ZTEST", "Z.TEST");
    add(r, "PROB", 3, 4, [](EvalContext &ctx, ArgReader &a) -> Arg {
        const double lower = a.number(2);
        const double upper = a.numberOr(3, 0.0);
        if (a.failed()) {
            return a.error();
        }
        return probability(ctx, a.arg(0), a.arg(1), lower, a.given(3) ? std::optional<double>(upper) : std::nullopt);
    }, 3);
    add(r, "STEYX", 2, 2,
        [](EvalContext &ctx, ArgReader &a) -> Arg { return standardErrorYX(ctx, a.arg(0), a.arg(1)); }, 3);
    // CONFIDENCE.T(alpha, standard_dev, size): the half-width of the t interval.
    add(r, "CONFIDENCE.T", 3, 3, [](EvalContext &, ArgReader &a) -> Arg {
        const double alpha = a.number(0);
        const double sd = a.number(1);
        const double size = std::trunc(a.number(2));
        if (a.failed()) {
            return a.error();
        }
        if (alpha <= 0.0 || alpha >= 1.0 || sd <= 0.0 || size < 1.0) {
            return Err::Num;
        }
        if (size == 1.0) {
            return Err::Div0;
        }
        const auto t = M::studentQuantileUpper(alpha / 2.0, size - 1.0);
        return t ? finiteOrNum(*t * sd / std::sqrt(size)) : Value(Err::NA);
    });
    FunctionSpec modeMult{1, 255, false, [](EvalContext &ctx, const QVector<Arg> &args) -> Arg {
                              return modeMultiple(ctx, args);
                          }};
    modeMult.arrayParams = ~quint64(0);
    r.insert(QStringLiteral("MODE.MULT"), modeMult);
    for (const auto &[name, root, sample] :
         {std::tuple<const char *, bool, bool>{"STDEVA", true, true}, {"VARA", false, true}, {"STDEVPA", true, false},
          {"VARPA", false, false}}) {
        r.insert(QString::fromLatin1(name),
                 FunctionSpec{1, 255, false, [root, sample](EvalContext &ctx, const QVector<Arg> &args) -> Arg {
                                  return deviationOfAll(ctx, args, root, sample);
                              }});
    }
}

} // namespace QindaOffice::Calc
