// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Numerical kernels behind the statistical worksheet functions (M101, D-117):
// the incomplete gamma and beta functions, the normal / Student t /
// chi-square / F / gamma / beta distributions, the discrete distributions,
// and the inverse search that turns a tail probability into a quantile.
// Pure double arithmetic — no Value, no Qt types — so the functions that use
// them stay thin and the kernels are testable on their own.
//
// AGENT-NOTE: every distribution returns BOTH tails (Tails). A right tail of
// 1e-12 cannot be had as 1 - lower without losing every digit, and Excel's
// right-tail functions (CHISQ.DIST.RT, F.DIST.RT, T.DIST.RT) and the inverse
// searches depend on it. Callers pick the tail they need; nobody subtracts.
//
// AGENT-NOTE: the incomplete gamma / beta prefactors use Catherine Loader's
// saddle-point forms (stirlingError, deviance, binomialDensity,
// poissonDensity — the algorithm R's nmath documents in "Fast and Accurate
// Computation of Binomial Probabilities", 2000). Evaluated naively,
// x^a e^-x / Gamma(a+1) and x^a (1-x)^b / B(a,b) lose every digit once a or
// b reaches the millions, and Excel accepts 10^10 degrees of freedom.

#include <QtGlobal>

#include <functional>
#include <optional>

namespace QindaOffice::Calc::StatsMath {

// A distribution function at one point: P(X <= x) and P(X > x).
struct Tails {
    double lower = 0.0;
    double upper = 1.0;
};

// ---- primitives (stats_special.cpp) ----

// ln(n!) - ln(sqrt(2 pi n) (n / e)^n): the error of Stirling's formula.
[[nodiscard]] double stirlingError(double n);
// x ln(x / np) + np - x without cancellation when x is close to np.
[[nodiscard]] double deviance(double x, double np);
// C(n, x) p^x q^(n-x) for real x, n (q = 1 - p, passed so it stays exact).
[[nodiscard]] double binomialDensity(double x, double n, double p, double q);
// lambda^x e^-lambda / Gamma(x + 1) for real x.
[[nodiscard]] double poissonDensity(double x, double lambda);
// ln B(a, b), accurate for large arguments.
[[nodiscard]] double logBeta(double a, double b);
// Regularized lower / upper incomplete gamma P(a, x), Q(a, x); a > 0.
[[nodiscard]] Tails gammaTails(double a, double x);
// Regularized incomplete beta I_x(a, b) and its complement; y must be 1 - x
// (the caller usually has it more precisely than a subtraction gives).
[[nodiscard]] Tails betaTails(double x, double y, double a, double b);

// ---- continuous distributions (stats_distributions.cpp) ----

[[nodiscard]] double normalDensity(double z);
[[nodiscard]] Tails normalTails(double z);
[[nodiscard]] double normalCdf(double z);
// Wichura's AS241: the inverse standard normal CDF, 0 < p < 1.
[[nodiscard]] double normalQuantile(double p);

[[nodiscard]] Tails studentTails(double t, double df);
[[nodiscard]] double studentDensity(double t, double df);
[[nodiscard]] Tails chiSquareTails(double x, double df);
[[nodiscard]] double chiSquareDensity(double x, double df);
[[nodiscard]] Tails fTails(double x, double df1, double df2);
[[nodiscard]] double fDensity(double x, double df1, double df2);
[[nodiscard]] Tails gammaDistTails(double x, double shape, double scale);
[[nodiscard]] double gammaDensity(double x, double shape, double scale);
[[nodiscard]] Tails betaDistTails(double x, double a, double b);
[[nodiscard]] double betaDensity(double x, double a, double b);

// ---- discrete distributions (stats_discrete.cpp); counts are whole numbers ----

[[nodiscard]] double binomialPmf(double k, double n, double p);
[[nodiscard]] Tails binomialTails(double k, double n, double p);
// Failures k before the s-th success.
[[nodiscard]] double negativeBinomialPmf(double k, double s, double p);
[[nodiscard]] Tails negativeBinomialTails(double k, double s, double p);
// k successes in a sample of n from a population of N holding K successes.
[[nodiscard]] double hypergeometricPmf(double k, double n, double K, double N);
[[nodiscard]] Tails hypergeometricTails(double k, double n, double K, double N);
// P(lo <= X <= hi) for a binomial, whichever way is accurate for the range.
[[nodiscard]] double binomialRange(double lo, double hi, double n, double p);

// ---- quantiles ----

struct QuantileProblem {
    std::function<Tails(double)> tails;
    std::function<double(double)> density;
    double lo = 0.0;       // smallest admissible x
    double hi = 0.0;       // largest admissible x (infinity allowed)
    double guess = 1.0;    // where to start; any point of [lo, hi]
};

// The x at which the LOWER tail equals p (0 < p < 1), or the UPPER tail does
// (solveUpper). The smaller tail is solved, so a probability of 1 - 1e-12 is
// not rounded away. Safeguarded Newton on ln(tail): converges to the
// distribution's own precision; nullopt when it does not (Excel: #N/A after
// 100 iterations) or the answer is outside double range.
[[nodiscard]] std::optional<double> solveLower(const QuantileProblem &problem, double p);
[[nodiscard]] std::optional<double> solveUpper(const QuantileProblem &problem, double p);

// Quantile functions (Excel's inverse functions), parameters already valid.
[[nodiscard]] std::optional<double> studentQuantile(double p, double df);
[[nodiscard]] std::optional<double> studentQuantileUpper(double q, double df); // t with P(T > t) = q, q <= 0.5 for t >= 0
[[nodiscard]] std::optional<double> chiSquareQuantile(double p, double df);
[[nodiscard]] std::optional<double> chiSquareQuantileUpper(double q, double df);
[[nodiscard]] std::optional<double> fQuantile(double p, double df1, double df2);
[[nodiscard]] std::optional<double> fQuantileUpper(double q, double df1, double df2);
[[nodiscard]] std::optional<double> gammaQuantile(double p, double shape, double scale);
[[nodiscard]] std::optional<double> betaQuantile(double p, double a, double b);

} // namespace QindaOffice::Calc::StatsMath
