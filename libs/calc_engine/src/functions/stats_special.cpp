// SPDX-License-Identifier: GPL-3.0-or-later
// Special-function primitives of the M101 statistics (stats_math.h): the
// saddle-point densities, ln B(a, b), and the regularized incomplete gamma
// and beta functions by series and modified-Lentz continued fractions.

#include "stats_math.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace QindaOffice::Calc::StatsMath {

namespace {

constexpr double kLnSqrt2Pi = 0.918938533204672741780329736406;
constexpr double kLn2Pi = 1.837877066409345483560659472811;
constexpr double kEps = 1.1102230246251565e-16; // half an ulp of 1.0: the series stop here
constexpr double kFpMin = 1e-300;

double clampUnit(double v)
{
    return std::clamp(v, 0.0, 1.0);
}

// Iteration allowance for a series / fraction whose length grows like
// sqrt(scale) when its argument sits at the distribution's centre.
int iterationLimit(double scale)
{
    return int(std::min(5.0e7, 2000.0 + 60.0 * std::sqrt(std::max(scale, 1.0))));
}

} // namespace

double stirlingError(double n)
{
    if (n <= 0.0) {
        return 0.0; // the limit that makes the x = 0 and x = n binomial cases agree
    }
    if (n <= 15.0) {
        return std::lgamma(n + 1.0) - (n + 0.5) * std::log(n) + n - kLnSqrt2Pi;
    }
    constexpr double s0 = 1.0 / 12.0;
    constexpr double s1 = 1.0 / 360.0;
    constexpr double s2 = 1.0 / 1260.0;
    constexpr double s3 = 1.0 / 1680.0;
    constexpr double s4 = 1.0 / 1188.0;
    const double nn = n * n;
    if (n > 500.0) {
        return (s0 - s1 / nn) / n;
    }
    if (n > 80.0) {
        return (s0 - (s1 - s2 / nn) / nn) / n;
    }
    if (n > 35.0) {
        return (s0 - (s1 - (s2 - s3 / nn) / nn) / nn) / n;
    }
    return (s0 - (s1 - (s2 - (s3 - s4 / nn) / nn) / nn) / nn) / n;
}

double deviance(double x, double np)
{
    if (!std::isfinite(x) || !std::isfinite(np) || np == 0.0) {
        return std::nan("");
    }
    if (std::fabs(x - np) < 0.1 * (x + np)) {
        double v = (x - np) / (x + np);
        double s = (x - np) * v;
        if (std::fabs(s) < DBL_MIN) {
            return s;
        }
        double ej = 2.0 * x * v;
        v *= v;
        for (int j = 1; j < 1000; ++j) {
            ej *= v;
            const double next = s + ej / double((j << 1) + 1);
            if (next == s) {
                return next;
            }
            s = next;
        }
    }
    return x * std::log(x / np) + np - x;
}

double binomialDensity(double x, double n, double p, double q)
{
    if (p == 0.0) {
        return x == 0.0 ? 1.0 : 0.0;
    }
    if (q == 0.0) {
        return x == n ? 1.0 : 0.0;
    }
    if (x == 0.0) {
        if (n == 0.0) {
            return 1.0;
        }
        return std::exp(p < 0.1 ? -deviance(n, n * q) - n * p : n * std::log(q));
    }
    if (x == n) {
        return std::exp(q < 0.1 ? -deviance(n, n * p) - n * q : n * std::log(p));
    }
    if (x < 0.0 || x > n) {
        return 0.0;
    }
    const double lc = stirlingError(n) - stirlingError(x) - stirlingError(n - x) - deviance(x, n * p)
        - deviance(n - x, n * q);
    const double lf = kLn2Pi + std::log(x) + std::log1p(-x / n);
    return std::exp(lc - 0.5 * lf);
}

double poissonDensity(double x, double lambda)
{
    if (lambda == 0.0) {
        return x == 0.0 ? 1.0 : 0.0;
    }
    if (!std::isfinite(lambda) || x < 0.0) {
        return 0.0;
    }
    if (x <= lambda * DBL_MIN) {
        return std::exp(-lambda);
    }
    if (lambda < x * DBL_MIN) {
        return std::isfinite(x) ? std::exp(-lambda + x * std::log(lambda) - std::lgamma(x + 1.0)) : 0.0;
    }
    return std::exp(-stirlingError(x) - deviance(x, lambda)) / std::sqrt(2.0 * M_PI * x);
}

double logBeta(double a, double b)
{
    const double p = std::min(a, b);
    const double q = std::max(a, b);
    if (p < 0.0) {
        return std::nan("");
    }
    if (p == 0.0) {
        return INFINITY;
    }
    if (!std::isfinite(q)) {
        return -INFINITY;
    }
    if (p >= 10.0) {
        const double corr = stirlingError(p) + stirlingError(q) - stirlingError(p + q);
        return std::log(q) * -0.5 + kLnSqrt2Pi + corr + (p - 0.5) * std::log(p / (p + q))
            + q * std::log1p(-p / (p + q));
    }
    if (q >= 10.0) {
        const double corr = stirlingError(q) - stirlingError(p + q);
        return std::lgamma(p) + corr + p - p * std::log(p + q) + (q - 0.5) * std::log1p(-p / (p + q));
    }
    if (p < 1e-306) {
        return std::lgamma(p) + (std::lgamma(q) - std::lgamma(p + q));
    }
    return std::log(std::tgamma(p) * (std::tgamma(q) / std::tgamma(p + q)));
}

Tails gammaTails(double a, double x)
{
    if (!(x > 0.0)) {
        return {0.0, 1.0};
    }
    if (!std::isfinite(x)) {
        return {1.0, 0.0};
    }
    const double prefactor = poissonDensity(a, x); // x^a e^-x / Gamma(a + 1)
    const int limit = iterationLimit(a);
    if (x < a + 1.0) {
        // P(a, x) = prefactor * sum_n x^n / ((a + 1) ... (a + n)).
        double term = 1.0;
        double sum = 1.0;
        double denominator = a;
        for (int i = 0; i < limit; ++i) {
            denominator += 1.0;
            term *= x / denominator;
            sum += term;
            if (term < sum * kEps) {
                break;
            }
        }
        const double lower = clampUnit(prefactor * sum);
        return {lower, 1.0 - lower};
    }
    // Q(a, x) = prefactor * a * 1 / (x + 1 - a - 1 (1 - a) / (x + 3 - a - ...)).
    double b = x + 1.0 - a;
    double c = 1.0 / kFpMin;
    double d = 1.0 / b;
    double h = d;
    for (int i = 1; i <= limit; ++i) {
        const double an = -double(i) * (double(i) - a);
        b += 2.0;
        d = an * d + b;
        if (std::fabs(d) < kFpMin) {
            d = kFpMin;
        }
        c = b + an / c;
        if (std::fabs(c) < kFpMin) {
            c = kFpMin;
        }
        d = 1.0 / d;
        const double delta = d * c;
        h *= delta;
        if (std::fabs(delta - 1.0) < 2 * kEps) {
            break;
        }
    }
    const double upper = clampUnit(prefactor * a * h);
    return {1.0 - upper, upper};
}

Tails betaTails(double x, double y, double a, double b)
{
    if (!(x > 0.0)) {
        return {0.0, 1.0};
    }
    if (!(y > 0.0)) {
        return {1.0, 0.0};
    }
    // The fraction converges quickly below the mean x = (a + 1) / (a + b + 2);
    // above it, I_x(a, b) = 1 - I_y(b, a) is the side to evaluate.
    const bool flipped = x > (a + 1.0) / (a + b + 2.0);
    const double xx = flipped ? y : x;
    const double yy = flipped ? x : y;
    const double aa = flipped ? b : a;
    const double bb = flipped ? a : b;
    // x^a y^b / (a B(a, b)). Loader's binomial form when both shapes are
    // large; logs of x and y taken from whichever of x, y is the small one.
    double front = 0.0;
    if (aa > 2.0 && bb > 2.0) {
        front = binomialDensity(aa, aa + bb, xx, yy) * bb / (aa + bb);
    } else {
        const double logX = xx < 0.5 ? std::log(xx) : std::log1p(-yy);
        const double logY = yy < 0.5 ? std::log(yy) : std::log1p(-xx);
        front = std::exp(aa * logX + bb * logY - logBeta(aa, bb)) / aa;
    }
    // The fraction is evaluated in long double: with a in the millions and x
    // within (b + 1) / a of 1, its first terms are differences of numbers
    // equal to 1e-10, and double loses six digits there.
    using Real = long double;
    const Real qab = Real(aa) + Real(bb);
    const Real qap = Real(aa) + 1.0L;
    const Real qam = Real(aa) - 1.0L;
    const Real wide = xx > 0.5 ? 1.0L - Real(yy) : Real(xx); // 1 - y, not the rounded x
    const Real tiny = Real(kFpMin);
    Real c = 1.0L;
    Real d = 1.0L - qab * wide / qap;
    if (std::fabs(d) < tiny) {
        d = tiny;
    }
    d = 1.0L / d;
    Real h = d;
    const int limit = iterationLimit(std::max(aa, bb));
    for (int m = 1; m <= limit; ++m) {
        const Real dm = Real(m);
        const Real m2 = 2.0L * dm;
        Real coefficient = dm * (Real(bb) - dm) * wide / ((qam + m2) * (Real(aa) + m2));
        d = 1.0L + coefficient * d;
        if (std::fabs(d) < tiny) {
            d = tiny;
        }
        c = 1.0L + coefficient / c;
        if (std::fabs(c) < tiny) {
            c = tiny;
        }
        d = 1.0L / d;
        h *= d * c;
        coefficient = -(Real(aa) + dm) * (qab + dm) * wide / ((Real(aa) + m2) * (qap + m2));
        d = 1.0L + coefficient * d;
        if (std::fabs(d) < tiny) {
            d = tiny;
        }
        c = 1.0L + coefficient / c;
        if (std::fabs(c) < tiny) {
            c = tiny;
        }
        d = 1.0L / d;
        const Real delta = d * c;
        h *= delta;
        if (std::fabs(delta - 1.0L) < 2 * kEps) {
            break;
        }
    }
    const double tail = clampUnit(double(Real(front) * h));
    return flipped ? Tails{1.0 - tail, tail} : Tails{tail, 1.0 - tail};
}

} // namespace QindaOffice::Calc::StatsMath
