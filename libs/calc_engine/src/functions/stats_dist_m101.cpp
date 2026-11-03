// SPDX-License-Identifier: GPL-3.0-or-later
// M101 (D-117): the continuous distributions and their inverses — BETA.DIST,
// BETA.INV, CHISQ.DIST(.RT), CHISQ.INV(.RT), F.DIST(.RT), F.INV(.RT),
// GAMMA.DIST, GAMMA.INV, GAUSS, PHI, LOGNORM.DIST, LOGNORM.INV, T.DIST
// (.2T, .RT), T.INV(.2T), WEIBULL.DIST — and the pre-2010 spellings
// BETADIST, BETAINV, CHIDIST, CHIINV, FDIST, FINV, GAMMADIST, GAMMAINV,
// LOGINV, LOGNORMDIST, TDIST, TINV, WEIBULL.
//
// Argument rules are Microsoft's help for each function: degrees of freedom
// are truncated and must lie in [1, 10^10); a probability outside [0, 1] is
// #NUM!. Where the help is silent about an endpoint (a probability of 0 or 1,
// a density that is infinite) the answer is the mathematical one, or #NUM!
// when that is not a finite number; LibreOffice 25.2 agrees except where
// tests/fixtures/functions/exprs_m101.txt says otherwise.

#include "stats_args.h"
#include "stats_m101.h"
#include "stats_math.h"

namespace QindaOffice::Calc {

namespace {

using namespace Stats;
namespace M = StatsMath;

constexpr double kDfLimit = 1e10;

// Truncates a degrees-of-freedom argument; false when it is out of range.
bool degreesOfFreedom(double *df, bool includeLimit = false)
{
    *df = std::trunc(*df);
    return *df >= 1.0 && (includeLimit ? *df <= kDfLimit : *df < kDfLimit);
}

Value betaDistribution(double x, double a, double b, bool cumulative, double lo, double hi)
{
    if (a <= 0.0 || b <= 0.0 || x < lo || x > hi || lo == hi) {
        return Err::Num;
    }
    const double span = hi - lo;
    if (cumulative) {
        return M::betaTails((x - lo) / span, (hi - x) / span, a, b).lower;
    }
    return finiteOrNum(M::betaDensity((x - lo) / span, a, b) / span);
}

Value betaInverse(double p, double a, double b, double lo, double hi)
{
    if (a <= 0.0 || b <= 0.0 || p <= 0.0 || p > 1.0 || lo >= hi) {
        return Err::Num;
    }
    if (p == 1.0) {
        return hi;
    }
    const auto x = M::betaQuantile(p, a, b);
    return x ? Value(lo + *x * (hi - lo)) : Value(Err::NA);
}

Value quantileOrNA(const std::optional<double> &q)
{
    return q ? finiteOrNum(*q) : Value(Err::NA);
}

void registerBeta(QHash<QString, FunctionSpec> &r)
{
    add(r, "BETA.DIST", 4, 6, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        const double alpha = a.number(1);
        const double beta = a.number(2);
        const bool cumulative = a.flag(3);
        const double lo = a.numberOr(4, 0.0);
        const double hi = a.numberOr(5, 1.0);
        return a.failed() ? a.error() : betaDistribution(x, alpha, beta, cumulative, lo, hi);
    });
    add(r, "BETADIST", 3, 5, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        const double alpha = a.number(1);
        const double beta = a.number(2);
        const double lo = a.numberOr(3, 0.0);
        const double hi = a.numberOr(4, 1.0);
        return a.failed() ? a.error() : betaDistribution(x, alpha, beta, true, lo, hi);
    });
    add(r, "BETA.INV", 3, 5, [](EvalContext &, ArgReader &a) -> Arg {
        const double p = a.number(0);
        const double alpha = a.number(1);
        const double beta = a.number(2);
        const double lo = a.numberOr(3, 0.0);
        const double hi = a.numberOr(4, 1.0);
        return a.failed() ? a.error() : betaInverse(p, alpha, beta, lo, hi);
    });
    alias(r, "BETAINV", "BETA.INV");
}

void registerChiSquare(QHash<QString, FunctionSpec> &r)
{
    add(r, "CHISQ.DIST", 3, 3, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        double df = a.number(1);
        const bool cumulative = a.flag(2);
        if (a.failed()) {
            return a.error();
        }
        if (x < 0.0 || !degreesOfFreedom(&df, true)) {
            return Err::Num;
        }
        if (cumulative) {
            return M::chiSquareTails(x, df).lower;
        }
        return finiteOrNum(M::chiSquareDensity(x, df));
    });
    add(r, "CHISQ.DIST.RT", 2, 2, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        double df = a.number(1);
        if (a.failed()) {
            return a.error();
        }
        return x < 0.0 || !degreesOfFreedom(&df, true) ? Value(Err::Num) : Value(M::chiSquareTails(x, df).upper);
    });
    add(r, "CHISQ.INV", 2, 2, [](EvalContext &, ArgReader &a) -> Arg {
        const double p = a.number(0);
        double df = a.number(1);
        if (a.failed()) {
            return a.error();
        }
        if (p < 0.0 || p > 1.0 || !degreesOfFreedom(&df)) {
            return Err::Num;
        }
        return p == 0.0 ? Value(0.0) : (p == 1.0 ? Value(Err::Num) : quantileOrNA(M::chiSquareQuantile(p, df)));
    });
    add(r, "CHISQ.INV.RT", 2, 2, [](EvalContext &, ArgReader &a) -> Arg {
        const double p = a.number(0);
        double df = a.number(1);
        if (a.failed()) {
            return a.error();
        }
        if (p < 0.0 || p > 1.0 || !degreesOfFreedom(&df)) {
            return Err::Num;
        }
        return p == 1.0 ? Value(0.0) : (p == 0.0 ? Value(Err::Num) : quantileOrNA(M::chiSquareQuantileUpper(p, df)));
    });
    alias(r, "CHIDIST", "CHISQ.DIST.RT");
    alias(r, "CHIINV", "CHISQ.INV.RT");
}

void registerF(QHash<QString, FunctionSpec> &r)
{
    add(r, "F.DIST", 4, 4, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        double d1 = a.number(1);
        double d2 = a.number(2);
        const bool cumulative = a.flag(3);
        if (a.failed()) {
            return a.error();
        }
        if (x < 0.0 || !degreesOfFreedom(&d1) || !degreesOfFreedom(&d2)) {
            return Err::Num;
        }
        return cumulative ? Value(M::fTails(x, d1, d2).lower) : finiteOrNum(M::fDensity(x, d1, d2));
    });
    add(r, "F.DIST.RT", 3, 3, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        double d1 = a.number(1);
        double d2 = a.number(2);
        if (a.failed()) {
            return a.error();
        }
        if (x < 0.0 || !degreesOfFreedom(&d1) || !degreesOfFreedom(&d2)) {
            return Err::Num;
        }
        return M::fTails(x, d1, d2).upper;
    });
    add(r, "F.INV", 3, 3, [](EvalContext &, ArgReader &a) -> Arg {
        const double p = a.number(0);
        double d1 = a.number(1);
        double d2 = a.number(2);
        if (a.failed()) {
            return a.error();
        }
        if (p < 0.0 || p > 1.0 || !degreesOfFreedom(&d1) || !degreesOfFreedom(&d2)) {
            return Err::Num;
        }
        return p == 0.0 ? Value(0.0) : (p == 1.0 ? Value(Err::Num) : quantileOrNA(M::fQuantile(p, d1, d2)));
    });
    add(r, "F.INV.RT", 3, 3, [](EvalContext &, ArgReader &a) -> Arg {
        const double p = a.number(0);
        double d1 = a.number(1);
        double d2 = a.number(2);
        if (a.failed()) {
            return a.error();
        }
        if (p < 0.0 || p > 1.0 || !degreesOfFreedom(&d1) || !degreesOfFreedom(&d2)) {
            return Err::Num;
        }
        return p == 1.0 ? Value(0.0) : (p == 0.0 ? Value(Err::Num) : quantileOrNA(M::fQuantileUpper(p, d1, d2)));
    });
    alias(r, "FDIST", "F.DIST.RT");
    alias(r, "FINV", "F.INV.RT");
}

void registerGammaFamily(QHash<QString, FunctionSpec> &r)
{
    add(r, "GAMMA.DIST", 4, 4, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        const double alpha = a.number(1);
        const double beta = a.number(2);
        const bool cumulative = a.flag(3);
        if (a.failed()) {
            return a.error();
        }
        if (x < 0.0 || alpha <= 0.0 || beta <= 0.0) {
            return Err::Num;
        }
        if (cumulative) {
            return M::gammaDistTails(x, alpha, beta).lower;
        }
        // x^(alpha - 1) at 0 is a division by zero for alpha < 1, as Excel shows it.
        return x == 0.0 && alpha < 1.0 ? Value(Err::Div0) : finiteOrNum(M::gammaDensity(x, alpha, beta));
    });
    add(r, "GAMMA.INV", 3, 3, [](EvalContext &, ArgReader &a) -> Arg {
        const double p = a.number(0);
        const double alpha = a.number(1);
        const double beta = a.number(2);
        if (a.failed()) {
            return a.error();
        }
        if (p < 0.0 || p > 1.0 || alpha <= 0.0 || beta <= 0.0) {
            return Err::Num;
        }
        return p == 0.0 ? Value(0.0) : (p == 1.0 ? Value(Err::Num) : quantileOrNA(M::gammaQuantile(p, alpha, beta)));
    });
    alias(r, "GAMMADIST", "GAMMA.DIST");
    alias(r, "GAMMAINV", "GAMMA.INV");
    // GAUSS(z) = NORM.S.DIST(z, TRUE) - 0.5, taken from erf so that a small z keeps its digits.
    add(r, "GAUSS", 1, 1, [](EvalContext &, ArgReader &a) -> Arg {
        const double z = a.number(0);
        return a.failed() ? a.error() : finiteOrNum(0.5 * std::erf(z * M_SQRT1_2));
    });
    add(r, "PHI", 1, 1, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        return a.failed() ? a.error() : finiteOrNum(M::normalDensity(x));
    });
}

void registerLognormalAndWeibull(QHash<QString, FunctionSpec> &r)
{
    add(r, "LOGNORM.DIST", 4, 4, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        const double mean = a.number(1);
        const double sd = a.number(2);
        const bool cumulative = a.flag(3);
        if (a.failed()) {
            return a.error();
        }
        if (x <= 0.0 || sd <= 0.0) {
            return Err::Num;
        }
        const double z = (std::log(x) - mean) / sd;
        return cumulative ? finiteOrNum(M::normalCdf(z)) : finiteOrNum(M::normalDensity(z) / (x * sd));
    });
    // LOGNORMDIST(x, mean, standard_dev): the cumulative form only.
    add(r, "LOGNORMDIST", 3, 3, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        const double mean = a.number(1);
        const double sd = a.number(2);
        if (a.failed()) {
            return a.error();
        }
        return x <= 0.0 || sd <= 0.0 ? Value(Err::Num) : finiteOrNum(M::normalCdf((std::log(x) - mean) / sd));
    });
    add(r, "LOGNORM.INV", 3, 3, [](EvalContext &, ArgReader &a) -> Arg {
        const double p = a.number(0);
        const double mean = a.number(1);
        const double sd = a.number(2);
        if (a.failed()) {
            return a.error();
        }
        if (p <= 0.0 || p >= 1.0 || sd <= 0.0) {
            return Err::Num;
        }
        return finiteOrNum(std::exp(mean + sd * M::normalQuantile(p)));
    });
    alias(r, "LOGINV", "LOGNORM.INV");
    add(r, "WEIBULL.DIST", 4, 4, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        const double alpha = a.number(1);
        const double beta = a.number(2);
        const bool cumulative = a.flag(3);
        if (a.failed()) {
            return a.error();
        }
        if (x < 0.0 || alpha <= 0.0 || beta <= 0.0) {
            return Err::Num;
        }
        const double scaled = std::pow(x / beta, alpha);
        if (cumulative) {
            return finiteOrNum(-std::expm1(-scaled));
        }
        if (x == 0.0) {
            return alpha < 1.0 ? Value(Err::Num) : Value(alpha == 1.0 ? 1.0 / beta : 0.0);
        }
        return finiteOrNum(alpha / beta * std::pow(x / beta, alpha - 1.0) * std::exp(-scaled));
    });
    alias(r, "WEIBULL", "WEIBULL.DIST");
}

void registerStudent(QHash<QString, FunctionSpec> &r)
{
    add(r, "T.DIST", 3, 3, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        double df = a.number(1);
        const bool cumulative = a.flag(2);
        if (a.failed()) {
            return a.error();
        }
        if (!degreesOfFreedom(&df, true)) {
            return Err::Num;
        }
        return cumulative ? Value(M::studentTails(x, df).lower) : finiteOrNum(M::studentDensity(x, df));
    });
    add(r, "T.DIST.2T", 2, 2, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        double df = a.number(1);
        if (a.failed()) {
            return a.error();
        }
        return x < 0.0 || !degreesOfFreedom(&df, true) ? Value(Err::Num) : Value(2.0 * M::studentTails(x, df).upper);
    });
    add(r, "T.DIST.RT", 2, 2, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        double df = a.number(1);
        if (a.failed()) {
            return a.error();
        }
        return !degreesOfFreedom(&df, true) ? Value(Err::Num) : Value(M::studentTails(x, df).upper);
    });
    // TDIST(x, deg_freedom, tails): x >= 0, tails 1 or 2.
    add(r, "TDIST", 3, 3, [](EvalContext &, ArgReader &a) -> Arg {
        const double x = a.number(0);
        double df = a.number(1);
        const double tails = std::trunc(a.number(2));
        if (a.failed()) {
            return a.error();
        }
        if (x < 0.0 || !degreesOfFreedom(&df, true) || (tails != 1.0 && tails != 2.0)) {
            return Err::Num;
        }
        return tails * M::studentTails(x, df).upper;
    });
    add(r, "T.INV", 2, 2, [](EvalContext &, ArgReader &a) -> Arg {
        const double p = a.number(0);
        double df = a.number(1);
        if (a.failed()) {
            return a.error();
        }
        if (p <= 0.0 || p >= 1.0 || !degreesOfFreedom(&df, true)) {
            return Err::Num;
        }
        return quantileOrNA(M::studentQuantile(p, df));
    });
    add(r, "T.INV.2T", 2, 2, [](EvalContext &, ArgReader &a) -> Arg {
        const double p = a.number(0);
        double df = a.number(1);
        if (a.failed()) {
            return a.error();
        }
        if (p <= 0.0 || p > 1.0 || !degreesOfFreedom(&df, true)) {
            return Err::Num;
        }
        return p == 1.0 ? Value(0.0) : quantileOrNA(M::studentQuantileUpper(p / 2.0, df));
    });
    alias(r, "TINV", "T.INV.2T");
}

} // namespace

void registerStatsDistributionFunctions(QHash<QString, FunctionSpec> &registry)
{
    registerBeta(registry);
    registerChiSquare(registry);
    registerF(registry);
    registerGammaFamily(registry);
    registerLognormalAndWeibull(registry);
    registerStudent(registry);
}

} // namespace QindaOffice::Calc
