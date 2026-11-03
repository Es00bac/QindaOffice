// SPDX-License-Identifier: GPL-3.0-or-later
// M101 (D-117): the discrete distributions — BINOM.DIST (rewritten: M69's
// overflowed at 1000 trials), BINOM.DIST.RANGE, BINOM.INV, HYPGEOM.DIST,
// NEGBINOM.DIST — and the pre-2010 CRITBINOM, HYPGEOMDIST (no cumulative
// argument) and NEGBINOMDIST (likewise). Counts are truncated
// to whole numbers, as Microsoft's help says for each; the error rules are
// the help's, in the order it lists them.

#include "stats_args.h"
#include "stats_m101.h"
#include "stats_math.h"

namespace QindaOffice::Calc {

namespace {

using namespace Stats;
namespace M = StatsMath;

// The smallest k whose cumulative binomial probability reaches alpha. The
// comparison allows 1e-12 of slack so that alpha = BINOM.DIST(k, …, TRUE)
// answers k (the round trip) instead of k + 1 through a last-bit difference.
double binomialCritical(double n, double p, double alpha)
{
    if (alpha <= 0.0 || p <= 0.0) {
        return 0.0;
    }
    if (alpha >= 1.0 || p >= 1.0) {
        return n;
    }
    const double wanted = alpha * (1.0 - 1e-12);
    double lo = 0.0;
    double hi = n;
    while (lo < hi) {
        const double middle = std::floor((lo + hi) / 2.0);
        if (M::binomialTails(middle, n, p).lower >= wanted) {
            hi = middle;
        } else {
            lo = middle + 1.0;
        }
    }
    return lo;
}

// Microsoft's HYPGEOM.DIST argument rules; false means #NUM!.
bool hypergeometricArguments(double k, double n, double K, double N)
{
    if (k < 0.0 || k > std::min(n, K) || k < std::max(0.0, n - N + K)) {
        return false;
    }
    return n > 0.0 && n <= N && K > 0.0 && K <= N && N > 0.0;
}

Value hypergeometric(double k, double n, double K, double N, bool cumulative)
{
    k = std::trunc(k);
    n = std::trunc(n);
    K = std::trunc(K);
    N = std::trunc(N);
    if (!hypergeometricArguments(k, n, K, N)) {
        return Err::Num;
    }
    return finiteOrNum(cumulative ? M::hypergeometricTails(k, n, K, N).lower : M::hypergeometricPmf(k, n, K, N));
}

Value negativeBinomial(double f, double s, double p, bool cumulative)
{
    f = std::trunc(f);
    s = std::trunc(s);
    if (f < 0.0 || s < 1.0 || p < 0.0 || p > 1.0) {
        return Err::Num;
    }
    return finiteOrNum(cumulative ? M::negativeBinomialTails(f, s, p).lower : M::negativeBinomialPmf(f, s, p));
}

} // namespace

void registerStatsDiscreteFunctions(QHash<QString, FunctionSpec> &r)
{
    // BINOM.DIST(number_s, trials, probability_s, cumulative) - M69's version summed products of
    // binomial coefficients (NaN at 1000 trials, quadratic time); this one is exact to rounding.
    add(r, "BINOM.DIST", 4, 4, [](EvalContext &, ArgReader &a) -> Arg {
        const double k = std::trunc(a.number(0));
        const double n = std::trunc(a.number(1));
        const double p = a.number(2);
        const bool cumulative = a.flag(3);
        if (a.failed()) {
            return a.error();
        }
        if (k < 0.0 || k > n || p < 0.0 || p > 1.0) {
            return Err::Num;
        }
        return finiteOrNum(cumulative ? M::binomialTails(k, n, p).lower : M::binomialPmf(k, n, p));
    });
    alias(r, "BINOMDIST", "BINOM.DIST");
    // BINOM.DIST.RANGE(trials, probability_s, number_s, [number_s2]): the
    // probability of number_s successes, or of between number_s and number_s2.
    add(r, "BINOM.DIST.RANGE", 3, 4, [](EvalContext &, ArgReader &a) -> Arg {
        const double trials = std::trunc(a.number(0));
        const double p = a.number(1);
        const double low = std::trunc(a.number(2));
        const bool ranged = a.given(3);
        const double high = ranged ? std::trunc(a.number(3)) : low;
        if (a.failed()) {
            return a.error();
        }
        if (trials < 0.0 || p < 0.0 || p > 1.0 || low < 0.0 || low > trials) {
            return Err::Num;
        }
        if (ranged && (high < low || high > trials)) {
            return Err::Num;
        }
        return finiteOrNum(ranged ? M::binomialRange(low, high, trials, p) : M::binomialPmf(low, trials, p));
    });
    add(r, "BINOM.INV", 3, 3, [](EvalContext &, ArgReader &a) -> Arg {
        const double trials = std::trunc(a.number(0));
        const double p = a.number(1);
        const double alpha = a.number(2);
        if (a.failed()) {
            return a.error();
        }
        if (trials < 0.0 || p < 0.0 || p > 1.0 || alpha < 0.0 || alpha > 1.0) {
            return Err::Num;
        }
        return binomialCritical(trials, p, alpha);
    });
    alias(r, "CRITBINOM", "BINOM.INV");
    add(r, "HYPGEOM.DIST", 5, 5, [](EvalContext &, ArgReader &a) -> Arg {
        const double k = a.number(0);
        const double n = a.number(1);
        const double K = a.number(2);
        const double N = a.number(3);
        const bool cumulative = a.flag(4);
        return a.failed() ? a.error() : hypergeometric(k, n, K, N, cumulative);
    });
    add(r, "HYPGEOMDIST", 4, 4, [](EvalContext &, ArgReader &a) -> Arg {
        const double k = a.number(0);
        const double n = a.number(1);
        const double K = a.number(2);
        const double N = a.number(3);
        return a.failed() ? a.error() : hypergeometric(k, n, K, N, false);
    });
    add(r, "NEGBINOM.DIST", 4, 4, [](EvalContext &, ArgReader &a) -> Arg {
        const double f = a.number(0);
        const double s = a.number(1);
        const double p = a.number(2);
        const bool cumulative = a.flag(3);
        return a.failed() ? a.error() : negativeBinomial(f, s, p, cumulative);
    });
    add(r, "NEGBINOMDIST", 3, 3, [](EvalContext &, ArgReader &a) -> Arg {
        const double f = a.number(0);
        const double s = a.number(1);
        const double p = a.number(2);
        return a.failed() ? a.error() : negativeBinomial(f, s, p, false);
    });
}

} // namespace QindaOffice::Calc
