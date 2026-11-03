// SPDX-License-Identifier: GPL-3.0-or-later
// The continuous distributions of the M101 statistics (stats_math.h) and the
// quantile search that inverts them. Densities follow R's nmath (dt, df,
// dgamma, dbeta over the saddle-point primitives); tails come from the
// incomplete gamma and beta functions of stats_special.cpp.

#include "stats_math.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace QindaOffice::Calc::StatsMath {

// ---- normal ----

double normalDensity(double z)
{
    return 0.398942280401432677939946059934 * std::exp(-0.5 * z * z);
}

Tails normalTails(double z)
{
    return {0.5 * std::erfc(-z * M_SQRT1_2), 0.5 * std::erfc(z * M_SQRT1_2)};
}

double normalCdf(double z)
{
    return 0.5 * std::erfc(-z * M_SQRT1_2);
}

// AGENT-NOTE: moved here from stats_more.cpp (M61) so the t, lognormal and
// confidence functions share it; the coefficients are Wichura's AS241
// (PPND16), accurate to about 1e-16.
double normalQuantile(double p)
{
    const double q = p - 0.5;
    if (std::abs(q) <= 0.425) {
        const double r = 0.180625 - q * q;
        return q * (((((((r * 2509.0809287301226727 + 33430.575583588128105) * r + 67265.770927008700853) * r
                         + 45921.953931549871457) * r + 13731.693765509461125) * r + 1971.5909503065514427) * r
                     + 133.14166789178437745) * r + 3.387132872796366608)
            / (((((((r * 5226.495278852545925 + 28729.085735721942674) * r + 39307.89580009271061) * r
                   + 21213.794301586595867) * r + 5394.1960214247511077) * r + 687.1870074920579083) * r
                 + 42.313330701600911252) * r + 1.0);
    }
    double r = std::sqrt(-std::log(q < 0.0 ? p : 1.0 - p));
    double value = 0.0;
    if (r <= 5.0) {
        r -= 1.6;
        value = (((((((r * 7.7454501427834140764e-4 + 0.0227238449892691845833) * r + 0.24178072517745061177) * r
                     + 1.27045825245236838258) * r + 3.64784832476320460504) * r + 5.7694972214606914055) * r
                  + 4.6303378461565452959) * r + 1.42343711074968357734)
            / (((((((r * 1.05075007164441684324e-9 + 5.475938084995344946e-4) * r + 0.0151986665636164571966) * r
                   + 0.14810397642748007459) * r + 0.68976733498510000455) * r + 1.6763848301838038494) * r
                 + 2.05319162663775882187) * r + 1.0);
    } else {
        r -= 5.0;
        value = (((((((r * 2.01033439929228813265e-7 + 2.71155556874348757815e-5) * r + 0.0012426609473880784386) * r
                     + 0.026532189526576123093) * r + 0.29656057182850489123) * r + 1.7848265399172913358) * r
                  + 5.4637849111641143699) * r + 6.6579046435011037772)
            / (((((((r * 2.04426310338993978564e-15 + 1.4215117583164458887e-7) * r + 1.8463183175100546818e-5) * r
                   + 7.868691311456132591e-4) * r + 0.0148753612908506148525) * r + 0.13692988092273580531) * r
                 + 0.59983220655588793769) * r + 1.0);
    }
    return q < 0.0 ? -value : value;
}

// ---- Student t, chi-square, F, gamma, beta ----

Tails studentTails(double t, double df)
{
    // P(|T| > |t|) = I_x(df / 2, 1 / 2) with x = df / (df + t^2).
    const double t2 = t * t;
    double x = 0.0;
    double y = 1.0;
    if (std::isfinite(t2)) {
        const double denominator = df + t2;
        x = df / denominator;
        y = t2 / denominator;
    }
    const Tails two = betaTails(x, y, df / 2.0, 0.5);
    const double tail = 0.5 * two.lower;
    const double centre = 0.5 + 0.5 * two.upper;
    return t >= 0.0 ? Tails{centre, tail} : Tails{tail, centre};
}

double studentDensity(double x, double n)
{
    const double t = -deviance(n / 2.0, (n + 1.0) / 2.0) + stirlingError((n + 1.0) / 2.0) - stirlingError(n / 2.0);
    const double x2n = x * x / n;
    const bool large = x2n > 1.0 / DBL_EPSILON;
    double logRoot = 0.0; // ln(sqrt(1 + x^2 / n))
    double u = 0.0;
    double absX = 0.0;
    if (large) {
        absX = std::fabs(x);
        logRoot = std::log(absX) - std::log(n) / 2.0;
        u = n * logRoot;
    } else if (x2n > 0.2) {
        logRoot = std::log(1.0 + x2n) / 2.0;
        u = n * logRoot;
    } else {
        logRoot = std::log1p(x2n) / 2.0;
        u = -deviance(n / 2.0, (n + x * x) / 2.0) + x * x / 2.0;
    }
    const double inverseRoot = large ? std::sqrt(n) / absX : std::exp(-logRoot);
    return std::exp(t - u) * 0.398942280401432677939946059934 * inverseRoot;
}

Tails chiSquareTails(double x, double df)
{
    return gammaTails(df / 2.0, x / 2.0);
}

double gammaDensity(double x, double shape, double scale)
{
    if (x < 0.0) {
        return 0.0;
    }
    if (x == 0.0) {
        return shape < 1.0 ? INFINITY : (shape > 1.0 ? 0.0 : 1.0 / scale);
    }
    if (shape < 1.0) {
        return poissonDensity(shape, x / scale) * shape / x;
    }
    return poissonDensity(shape - 1.0, x / scale) / scale;
}

double chiSquareDensity(double x, double df)
{
    return gammaDensity(x, df / 2.0, 2.0);
}

Tails fTails(double x, double df1, double df2)
{
    if (!(x > 0.0)) {
        return {0.0, 1.0};
    }
    const double scaled = df1 * x;
    if (!std::isfinite(scaled)) {
        return {1.0, 0.0};
    }
    const double denominator = scaled + df2;
    return betaTails(scaled / denominator, df2 / denominator, df1 / 2.0, df2 / 2.0);
}

double fDensity(double x, double m, double n)
{
    if (x < 0.0) {
        return 0.0;
    }
    if (x == 0.0) {
        return m > 2.0 ? 0.0 : (m == 2.0 ? 1.0 : INFINITY);
    }
    double f = 1.0 / (n + x * m);
    const double q = n * f;
    const double p = x * m * f;
    if (m >= 2.0) {
        f = m * q / 2.0;
        return f * binomialDensity((m - 2.0) / 2.0, (m + n - 2.0) / 2.0, p, q);
    }
    f = m * m * q / (2.0 * p * (m + n));
    return f * binomialDensity(m / 2.0, (m + n) / 2.0, p, q);
}

Tails gammaDistTails(double x, double shape, double scale)
{
    return gammaTails(shape, x / scale);
}

Tails betaDistTails(double x, double a, double b)
{
    return betaTails(x, 1.0 - x, a, b);
}

double betaDensity(double x, double a, double b)
{
    if (x < 0.0 || x > 1.0) {
        return 0.0;
    }
    if (x == 0.0) {
        return a > 1.0 ? 0.0 : (a < 1.0 ? INFINITY : b);
    }
    if (x == 1.0) {
        return b > 1.0 ? 0.0 : (b < 1.0 ? INFINITY : a);
    }
    if (a <= 2.0 || b <= 2.0) {
        return std::exp((a - 1.0) * std::log(x) + (b - 1.0) * std::log1p(-x) - logBeta(a, b));
    }
    return (a + b - 1.0) * binomialDensity(a - 1.0, a + b - 2.0, x, 1.0 - x);
}

// ---- the quantile search ----

namespace {

// Solves tail(x) == target for the lower (increasing) or upper (decreasing)
// tail, 0 < target <= 0.5, on x > 0, working on g(x) = ±(ln tail(x) - ln
// target), which is increasing and well scaled however small the target, and
// stepping in u = ln x: a multiplicative Newton step x * exp(-g / (x g'))
// stays positive and is exact for the power law a quantile near 0 follows
// (a gamma quantile of 1e-200 with shape 0.3 takes two steps, not 660
// bisections). A bracket [low, high] with g(low) <= 0 <= g(high) is kept; a
// step that leaves it, or the fifth Newton step in a row, is replaced by a
// geometric bisection, so the search always converges.
std::optional<double> solveTail(const QuantileProblem &problem, double target, bool upperTail)
{
    const double sign = upperTail ? -1.0 : 1.0;
    const double logTarget = std::log(target);
    const auto tailAt = [&](double x) {
        const Tails t = problem.tails(x);
        return upperTail ? t.upper : t.lower;
    };
    const auto g = [&](double x) {
        const double v = tailAt(x);
        return sign * ((v > 0.0 ? std::log(v) : -INFINITY) - logTarget);
    };
    // dg/du = x g'(x) = x pdf(x) / tail(x) > 0, or 0 where it cannot be had.
    const auto logSlope = [&](double x) {
        const double v = tailAt(x);
        const double d = problem.density(x);
        const double s = x * d / v;
        return v > 0.0 && std::isfinite(s) ? s : 0.0;
    };

    constexpr double kTiny = 1e-300;
    const double top = std::isfinite(problem.hi) ? problem.hi : DBL_MAX / 4.0;
    double x = std::isfinite(problem.guess) ? std::clamp(problem.guess, std::max(problem.lo, kTiny), top) : 1.0;
    double low = 0.0;  // g(low) <= 0 (0 stands for "below anything representable")
    double high = top; // g(high) >= 0
    double f = g(x);
    if (f == 0.0) {
        return x;
    }
    // Widen from the guess by growing factors (4, 16, 256, …) until the target is bracketed.
    double factor = 4.0;
    if (f < 0.0) {
        low = x;
        for (int i = 0; i < 40; ++i) {
            const double next = std::min(top, x * factor);
            const double value = g(next);
            if (value >= 0.0) {
                high = next;
                break;
            }
            low = next;
            if (next >= top) {
                return std::nullopt; // beyond double range
            }
            x = next;
            factor *= factor;
            if (!std::isfinite(factor)) {
                factor = 1e100;
            }
        }
        if (low == top || g(high) < 0.0) {
            return std::nullopt;
        }
        x = std::sqrt(low) * std::sqrt(high);
    } else {
        high = x;
        for (int i = 0; i < 40; ++i) {
            const double next = std::max(x / factor, kTiny);
            if (g(next) <= 0.0) {
                low = next;
                break;
            }
            if (next == kTiny) {
                break; // below double range: the root is not representable
            }
            high = next;
            x = next;
            factor *= factor;
            if (!std::isfinite(factor)) {
                factor = 1e100;
            }
        }
        if (low == 0.0) {
            return std::nullopt;
        }
        x = std::sqrt(low) * std::sqrt(high);
    }

    int newtonRun = 0;
    f = g(x);
    for (int iteration = 0; iteration < 400; ++iteration) {
        if (f == 0.0 || std::fabs(f) <= 1e-15) {
            return x;
        }
        if (f < 0.0) {
            low = x;
        } else {
            high = x;
        }
        if (high - low <= 4e-16 * high) {
            return x;
        }
        double next = 0.0;
        const double slope = logSlope(x);
        bool newton = false;
        if (slope > 0.0 && newtonRun < 5 && std::isfinite(f)) {
            next = x * std::exp(-f / slope);
            newton = next > low && next < high && std::isfinite(next);
        }
        if (newton) {
            ++newtonRun;
        } else {
            newtonRun = 0;
            next = std::sqrt(low) * std::sqrt(high);
            if (!(next > low && next < high)) {
                return x; // the bracket is as narrow as doubles go
            }
        }
        const bool settled = std::fabs(next - x) <= 4e-16 * std::fabs(next);
        x = next;
        if (settled && newton) {
            return x;
        }
        f = g(x);
    }
    return std::nullopt;
}

} // namespace

std::optional<double> solveLower(const QuantileProblem &problem, double p)
{
    if (!(p > 0.0 && p < 1.0)) {
        return std::nullopt;
    }
    return p <= 0.5 ? solveTail(problem, p, false) : solveTail(problem, 1.0 - p, true);
}

std::optional<double> solveUpper(const QuantileProblem &problem, double q)
{
    if (!(q > 0.0 && q < 1.0)) {
        return std::nullopt;
    }
    return q <= 0.5 ? solveTail(problem, q, true) : solveTail(problem, 1.0 - q, false);
}

namespace {

double wilsonHilferty(double z, double shape)
{
    // The gamma(shape) quantile at normal score z (chi-square with 2 shape df, halved).
    const double c = 1.0 / (9.0 * shape);
    const double base = 1.0 - c + z * std::sqrt(c);
    return base > 0.0 ? shape * base * base * base : shape * 1e-3;
}

} // namespace

std::optional<double> studentQuantileUpper(double q, double df)
{
    // t >= 0 with P(T > t) = q; q <= 0.5.
    if (q == 0.5) {
        return 0.0;
    }
    const double z = -normalQuantile(q);
    QuantileProblem problem;
    problem.tails = [df](double t) { return studentTails(t, df); };
    problem.density = [df](double t) { return studentDensity(t, df); };
    problem.lo = 0.0;
    problem.hi = INFINITY;
    problem.guess = std::max(z + (z * z * z + z) / (4.0 * df), 1e-6);
    return solveUpper(problem, q);
}

std::optional<double> studentQuantile(double p, double df)
{
    if (p == 0.5) {
        return 0.0;
    }
    const auto t = p < 0.5 ? studentQuantileUpper(p, df) : studentQuantileUpper(1.0 - p, df);
    return t ? std::optional<double>(p < 0.5 ? -*t : *t) : std::nullopt;
}

namespace {

QuantileProblem chiSquareProblem(double df, double p)
{
    QuantileProblem problem;
    problem.tails = [df](double x) { return chiSquareTails(x, df); };
    problem.density = [df](double x) { return chiSquareDensity(x, df); };
    problem.lo = 0.0;
    problem.hi = INFINITY;
    problem.guess = 2.0 * wilsonHilferty(normalQuantile(std::clamp(p, 1e-300, 1.0 - 1e-16)), df / 2.0);
    return problem;
}

} // namespace

std::optional<double> chiSquareQuantile(double p, double df)
{
    return solveLower(chiSquareProblem(df, p), p);
}

std::optional<double> chiSquareQuantileUpper(double q, double df)
{
    return solveUpper(chiSquareProblem(df, 1.0 - q), q);
}

namespace {

QuantileProblem fProblem(double df1, double df2)
{
    QuantileProblem problem;
    problem.tails = [df1, df2](double x) { return fTails(x, df1, df2); };
    problem.density = [df1, df2](double x) { return fDensity(x, df1, df2); };
    problem.lo = 0.0;
    problem.hi = INFINITY;
    problem.guess = df2 > 2.0 ? df2 / (df2 - 2.0) : 1.0;
    return problem;
}

} // namespace

std::optional<double> fQuantile(double p, double df1, double df2)
{
    return solveLower(fProblem(df1, df2), p);
}

std::optional<double> fQuantileUpper(double q, double df1, double df2)
{
    return solveUpper(fProblem(df1, df2), q);
}

std::optional<double> gammaQuantile(double p, double shape, double scale)
{
    QuantileProblem problem;
    problem.tails = [shape](double x) { return gammaTails(shape, x); };
    problem.density = [shape](double x) { return gammaDensity(x, shape, 1.0); };
    problem.lo = 0.0;
    problem.hi = INFINITY;
    problem.guess = wilsonHilferty(normalQuantile(std::clamp(p, 1e-300, 1.0 - 1e-16)), shape);
    const auto x = solveLower(problem, p);
    return x ? std::optional<double>(*x * scale) : std::nullopt;
}

std::optional<double> betaQuantile(double p, double a, double b)
{
    QuantileProblem problem;
    problem.tails = [a, b](double x) { return betaDistTails(x, a, b); };
    problem.density = [a, b](double x) { return betaDensity(x, a, b); };
    problem.lo = 0.0;
    problem.hi = 1.0;
    problem.guess = a / (a + b);
    return solveLower(problem, p);
}

} // namespace QindaOffice::Calc::StatsMath
