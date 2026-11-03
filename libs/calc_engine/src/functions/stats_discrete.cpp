// SPDX-License-Identifier: GPL-3.0-or-later
// The discrete distributions of the M101 statistics (stats_math.h): binomial,
// negative binomial and hypergeometric. Point probabilities come from
// Loader's saddle-point binomial density (exact to rounding for any size);
// cumulative probabilities from the incomplete beta function or, for the
// hypergeometric, from a term recurrence summed away from the tail's mass.

#include "stats_math.h"

#include <algorithm>
#include <cmath>

namespace QindaOffice::Calc::StatsMath {

namespace {

constexpr double kRelativeStop = 1e-17;
constexpr double kMaxTerms = 5.0e7;

} // namespace

double binomialPmf(double k, double n, double p)
{
    if (k < 0.0 || k > n) {
        return 0.0;
    }
    return binomialDensity(k, n, p, 1.0 - p);
}

Tails binomialTails(double k, double n, double p)
{
    if (k < 0.0) {
        return {0.0, 1.0};
    }
    if (k >= n || p <= 0.0) {
        return {1.0, 0.0};
    }
    if (p >= 1.0) {
        return {0.0, 1.0};
    }
    // P(X <= k) = I_{1-p}(n - k, k + 1).
    return betaTails(1.0 - p, p, n - k, k + 1.0);
}

double negativeBinomialPmf(double k, double s, double p)
{
    if (k < 0.0 || p <= 0.0) {
        return 0.0;
    }
    if (p >= 1.0) {
        return k == 0.0 ? 1.0 : 0.0;
    }
    // C(k + s - 1, k) p^s q^k = s / (k + s) * binomial density of s in k + s.
    return s / (k + s) * binomialDensity(s, k + s, p, 1.0 - p);
}

Tails negativeBinomialTails(double k, double s, double p)
{
    if (k < 0.0 || p <= 0.0) {
        return {0.0, 1.0};
    }
    if (p >= 1.0) {
        return {1.0, 0.0};
    }
    // P(failures <= k) = I_p(s, k + 1).
    return betaTails(p, 1.0 - p, s, k + 1.0);
}

double hypergeometricPmf(double k, double n, double K, double N)
{
    // Three binomial densities at p = n / N: the powers of p and q cancel
    // exactly, leaving C(K, k) C(N - K, n - k) / C(N, n).
    const double p = n / N;
    const double q = (N - n) / N;
    const double p3 = binomialDensity(n, N, p, q);
    if (p3 == 0.0) {
        return 0.0;
    }
    return binomialDensity(k, K, p, q) * binomialDensity(n - k, N - K, p, q) / p3;
}

Tails hypergeometricTails(double k, double n, double K, double N)
{
    const double lowest = std::max(0.0, n - (N - K));
    const double highest = std::min(n, K);
    if (k < lowest) {
        return {0.0, 1.0};
    }
    if (k >= highest) {
        return {1.0, 0.0};
    }
    double sum = 0.0;
    double count = 0.0;
    if (k < n * K / N) {
        // The lower tail, summed from k downwards: p(j - 1) = p(j) j (N - K - n + j) / ((K - j + 1)(n - j + 1)).
        double term = hypergeometricPmf(k, n, K, N);
        for (double j = k; j >= lowest && count < kMaxTerms; j -= 1.0, count += 1.0) {
            sum += term;
            term *= j * (N - K - n + j) / ((K - j + 1.0) * (n - j + 1.0));
            if (term < sum * kRelativeStop) {
                break;
            }
        }
        sum = std::min(sum, 1.0);
        return {sum, 1.0 - sum};
    }
    // The upper tail, summed from k + 1 upwards: p(j + 1) = p(j) (K - j)(n - j) / ((j + 1)(N - K - n + j + 1)).
    double term = hypergeometricPmf(k + 1.0, n, K, N);
    for (double j = k + 1.0; j <= highest && count < kMaxTerms; j += 1.0, count += 1.0) {
        sum += term;
        term *= (K - j) * (n - j) / ((j + 1.0) * (N - K - n + j + 1.0));
        if (term < sum * kRelativeStop) {
            break;
        }
    }
    sum = std::min(sum, 1.0);
    return {1.0 - sum, sum};
}

double binomialRange(double lo, double hi, double n, double p)
{
    if (p <= 0.0) {
        return lo <= 0.0 && hi >= 0.0 ? 1.0 : 0.0;
    }
    if (p >= 1.0) {
        return lo <= n && hi >= n ? 1.0 : 0.0;
    }
    const double q = 1.0 - p;
    if (hi - lo < 200000.0) {
        // Sum the terms outwards from the one nearest the mode: no underflow
        // of the first term can hide the rest.
        const double start = std::clamp(std::floor((n + 1.0) * p), lo, hi);
        const double peak = binomialDensity(start, n, p, q);
        double sum = peak;
        double term = peak;
        for (double j = start; j < hi; j += 1.0) {
            term *= (n - j) / (j + 1.0) * (p / q);
            sum += term;
            if (term < sum * kRelativeStop) {
                break;
            }
        }
        term = peak;
        for (double j = start; j > lo; j -= 1.0) {
            term *= j / (n - j + 1.0) * (q / p);
            sum += term;
            if (term < sum * kRelativeStop) {
                break;
            }
        }
        return std::min(sum, 1.0);
    }
    // A wide range: the difference of two cumulative sums, taken in the tail
    // away from the mean so that both are small.
    const Tails atHigh = binomialTails(hi, n, p);
    const Tails belowLow = binomialTails(lo - 1.0, n, p);
    const double value = lo > n * p ? belowLow.upper - atHigh.upper : atHigh.lower - belowLow.lower;
    return std::clamp(value, 0.0, 1.0);
}

} // namespace QindaOffice::Calc::StatsMath
