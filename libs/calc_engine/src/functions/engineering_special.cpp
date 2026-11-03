// SPDX-License-Identifier: GPL-3.0-or-later
// Bessel functions and the error function (M100, D-116): BESSELI BESSELJ
// BESSELK BESSELY, ERF ERF.PRECISE ERFC ERFC.PRECISE.
//
// AGENT-NOTE: Excel's Bessel functions are not exact. Its documented
// results - BESSELJ(1.9,2) = 0.329925829 (exact 0.329925728), BESSELI(1.5,1)
// = 0.981666428 (exact ...4286), BESSELK(1.5,1) = 0.277387804 (exact
// 0.277387800) - are what the classic polynomial approximations of
// Abramowitz & Stegun (9.4.1-9.4.6, 9.8.1-9.8.8) give for orders 0 and 1,
// continued to higher orders by Miller's downward recurrence (J, I) or the
// upward one (Y, K), starting from the number of steps that method was
// published with. Those are reproduced here step for step, so the examples
// in tst_calc_functions_m100.cpp come out to the printed digits; exact values
// (cyl_bessel_*) differ in the 7th-9th digit. LibreOffice computes J and I
// more exactly, which is why the fixture compares them to 1e-6 only.
//
// AGENT-GUARD: do not swap these for std::cyl_bessel_* "to be more accurate".
// The Microsoft digits above are the specification; the exact functions give
// BESSELJ(1.9,2) = 0.329925728 and fail tst_calc_functions_m100_eng. The
// recurrences start where the published algorithm starts (millerStart), which
// is also why BESSELI of order 2 and up strays from the exact value as x grows
// (1e-7 at x = 30, 1e-5 at 50, 5e-4 at 100).

#include "functions.h"

#include "m100_args.h"

#include <array>
#include <cmath>

namespace QindaOffice::Calc {

namespace {

using M100::ArgReader;

// Horner evaluation of c[0] + c[1] y + c[2] y^2 + ...
template <std::size_t N>
double poly(const std::array<double, N> &c, double y)
{
    double sum = c[N - 1];
    for (std::size_t i = N - 1; i-- > 0;) {
        sum = sum * y + c[i];
    }
    return sum;
}

constexpr double kTwoOverPi = 0.636619772;

// The large-argument form shared by J and Y: sqrt(2/(pi x)) (cos|sin(x - phase)
// P(y) -/+ z ...) with y = (8/x)^2.
struct Asymptotic {
    double p;
    double q;
    double z;
    double scale;
};

Asymptotic asymptotic(double x, const std::array<double, 5> &pc, const std::array<double, 5> &qc)
{
    const double z = 8.0 / x;
    const double y = z * z;
    return {poly(pc, y), poly(qc, y), z, std::sqrt(kTwoOverPi / x)};
}

const std::array<double, 5> kJ0P{1.0, -0.1098628627e-2, 0.2734510407e-4, -0.2073370639e-5, 0.2093887211e-6};
const std::array<double, 5> kJ0Q{-0.1562499995e-1, 0.1430488765e-3, -0.6911147651e-5, 0.7621095161e-6, -0.934945152e-7};
const std::array<double, 5> kJ1P{1.0, 0.183105e-2, -0.3516396496e-4, 0.2457520174e-5, -0.240337019e-6};
const std::array<double, 5> kJ1Q{0.04687499995, -0.2002690873e-3, 0.8449199096e-5, -0.88228987e-6, 0.105787412e-6};

double besselJ0(double x)
{
    const double ax = std::abs(x);
    if (ax < 8.0) {
        const double y = x * x;
        return poly(std::array<double, 6>{57568490574.0, -13362590354.0, 651619640.7, -11214424.18, 77392.33017, -184.9052456}, y)
            / poly(std::array<double, 6>{57568490411.0, 1029532985.0, 9494680.718, 59272.64853, 267.8532712, 1.0}, y);
    }
    const Asymptotic a = asymptotic(ax, kJ0P, kJ0Q);
    const double phase = ax - 0.785398164;
    return a.scale * (std::cos(phase) * a.p - a.z * std::sin(phase) * a.q);
}

double besselJ1(double x)
{
    const double ax = std::abs(x);
    if (ax < 8.0) {
        const double y = x * x;
        return x * poly(std::array<double, 6>{72362614232.0, -7895059235.0, 242396853.1, -2972611.439, 15704.48260, -30.16036606}, y)
            / poly(std::array<double, 6>{144725228442.0, 2300535178.0, 18583304.74, 99447.43394, 376.9991397, 1.0}, y);
    }
    const Asymptotic a = asymptotic(ax, kJ1P, kJ1Q);
    const double phase = ax - 2.356194491;
    const double value = a.scale * (std::cos(phase) * a.p - a.z * std::sin(phase) * a.q);
    return x < 0.0 ? -value : value;
}

double besselY0(double x)
{
    if (x < 8.0) {
        const double y = x * x;
        return poly(std::array<double, 6>{-2957821389.0, 7062834065.0, -512359803.6, 10879881.29, -86327.92757, 228.4622733}, y)
                / poly(std::array<double, 6>{40076544269.0, 745249964.8, 7189466.438, 47447.26470, 226.1030244, 1.0}, y)
            + kTwoOverPi * besselJ0(x) * std::log(x);
    }
    const Asymptotic a = asymptotic(x, kJ0P, kJ0Q);
    const double phase = x - 0.785398164;
    return a.scale * (std::sin(phase) * a.p + a.z * std::cos(phase) * a.q);
}

double besselY1(double x)
{
    if (x < 8.0) {
        const double y = x * x;
        return x * poly(std::array<double, 6>{-0.4900604943e13, 0.1275274390e13, -0.5153438139e11, 0.7349264551e9, -0.4237922726e7, 0.8511937935e4}, y)
                / poly(std::array<double, 7>{0.2499580570e14, 0.4244419664e12, 0.3733650367e10, 0.2245904002e8, 0.1020426050e6, 0.3549632885e3, 1.0}, y)
            + kTwoOverPi * (besselJ1(x) * std::log(x) - 1.0 / x);
    }
    const Asymptotic a = asymptotic(x, kJ1P, kJ1Q);
    const double phase = x - 2.356194491;
    return a.scale * (std::sin(phase) * a.p + a.z * std::cos(phase) * a.q);
}

double besselI0(double x)
{
    const double ax = std::abs(x);
    if (ax < 3.75) {
        const double t = x / 3.75;
        return poly(std::array<double, 7>{1.0, 3.5156229, 3.0899424, 1.2067492, 0.2659732, 0.360768e-1, 0.45813e-2}, t * t);
    }
    return std::exp(ax) / std::sqrt(ax)
        * poly(std::array<double, 9>{0.39894228, 0.1328592e-1, 0.225319e-2, -0.157565e-2, 0.916281e-2, -0.2057706e-1,
                                     0.2635537e-1, -0.1647633e-1, 0.392377e-2}, 3.75 / ax);
}

double besselI1(double x)
{
    const double ax = std::abs(x);
    double value = 0.0;
    if (ax < 3.75) {
        const double t = x / 3.75;
        value = ax * poly(std::array<double, 7>{0.5, 0.87890594, 0.51498869, 0.15084934, 0.2658733e-1, 0.301532e-2, 0.32411e-3}, t * t);
    } else {
        value = std::exp(ax) / std::sqrt(ax)
            * poly(std::array<double, 9>{0.39894228, -0.3988024e-1, -0.362018e-2, 0.163801e-2, -0.1031555e-1, 0.2282967e-1,
                                         -0.2895312e-1, 0.1787654e-1, -0.420059e-2}, 3.75 / ax);
    }
    return x < 0.0 ? -value : value;
}

double besselK0(double x)
{
    if (x <= 2.0) {
        return -std::log(x / 2.0) * besselI0(x)
            + poly(std::array<double, 7>{-0.57721566, 0.42278420, 0.23069756, 0.3488590e-1, 0.262698e-2, 0.10750e-3, 0.74e-5}, x * x / 4.0);
    }
    return std::exp(-x) / std::sqrt(x)
        * poly(std::array<double, 7>{1.25331414, -0.7832358e-1, 0.2189568e-1, -0.1062446e-1, 0.587872e-2, -0.251540e-2, 0.53208e-3}, 2.0 / x);
}

double besselK1(double x)
{
    if (x <= 2.0) {
        return std::log(x / 2.0) * besselI1(x)
            + poly(std::array<double, 7>{1.0, 0.15443144, -0.67278579, -0.18156897, -0.1919402e-1, -0.110404e-2, -0.4686e-4}, x * x / 4.0) / x;
    }
    return std::exp(-x) / std::sqrt(x)
        * poly(std::array<double, 7>{1.25331414, 0.23498619, -0.3655620e-1, 0.1504268e-1, -0.780353e-2, 0.325614e-2, -0.68245e-3}, 2.0 / x);
}

// Miller's algorithm starts this many steps above the order: the published
// rule, 40 digits of safety.
int millerStart(int n)
{
    return int(std::sqrt(40.0 * n));
}

constexpr double kBig = 1.0e10;
constexpr double kSmall = 1.0e-10;

double besselJ(int n, double x)
{
    if (n == 0) return besselJ0(x);
    if (n == 1) return besselJ1(x);
    const double ax = std::abs(x);
    double result = 0.0;
    if (ax == 0.0) return 0.0;
    const double twoOverX = 2.0 / ax;
    if (ax > double(n)) {
        double below = besselJ0(ax);
        double at = besselJ1(ax);
        for (int j = 1; j < n; ++j) {
            const double above = j * twoOverX * at - below;
            below = at;
            at = above;
        }
        result = at;
    } else {
        double above = 0.0;
        double at = 1.0;
        double sum = 0.0;
        bool even = false;
        const int start = 2 * ((n + millerStart(n)) / 2);
        for (int j = start; j > 0; --j) {
            const double below = j * twoOverX * at - above;
            above = at;
            at = below;
            if (std::abs(at) > kBig) {
                at *= kSmall;
                above *= kSmall;
                result *= kSmall;
                sum *= kSmall;
            }
            if (even) sum += at;
            even = !even;
            if (j == n) result = above;
        }
        result /= 2.0 * sum - at;
    }
    return x < 0.0 && (n & 1) ? -result : result;
}

double besselI(int n, double x)
{
    if (n == 0) return besselI0(x);
    if (n == 1) return besselI1(x);
    if (x == 0.0) return 0.0;
    const double twoOverX = 2.0 / std::abs(x);
    double above = 0.0;
    double at = 1.0;
    double result = 0.0;
    for (int j = 2 * (n + millerStart(n)); j > 0; --j) {
        const double below = above + j * twoOverX * at;
        above = at;
        at = below;
        if (std::abs(at) > kBig) {
            result *= kSmall;
            at *= kSmall;
            above *= kSmall;
        }
        if (j == n) result = above;
    }
    result *= besselI0(x) / at;
    return x < 0.0 && (n & 1) ? -result : result;
}

double besselY(int n, double x)
{
    if (n == 0) return besselY0(x);
    double below = besselY0(x);
    double at = besselY1(x);
    for (int j = 1; j < n; ++j) {
        const double above = j * (2.0 / x) * at - below;
        below = at;
        at = above;
    }
    return at;
}

double besselK(int n, double x)
{
    if (n == 0) return besselK0(x);
    double below = besselK0(x);
    double at = besselK1(x);
    for (int j = 1; j < n; ++j) {
        const double above = below + j * (2.0 / x) * at;
        below = at;
        at = above;
    }
    return at;
}

enum class Kind { J, I, K, Y };

// BESSEL?(x, n): n is truncated; a negative n is #NUM!, and so is a x <= 0
// for the functions that blow up there (K, Y). x = 0 is exact for J and I.
FunctionSpec bessel(Kind kind)
{
    return FunctionSpec{2, 2, false, [kind](EvalContext &, const QVector<Arg> &args) -> Value {
        ArgReader in(args);
        const double x = in.number(0);
        const double order = std::trunc(in.number(1));
        if (!in.ok()) return in.error();
        if (order < 0.0 || order > 1.0e6 || ((kind == Kind::K || kind == Kind::Y) && !(x > 0.0))) return Err::Num;
        const int n = int(order);
        double result = 0.0;
        switch (kind) {
        case Kind::J: result = x == 0.0 ? (n == 0 ? 1.0 : 0.0) : besselJ(n, x); break;
        case Kind::I: result = x == 0.0 ? (n == 0 ? 1.0 : 0.0) : besselI(n, x); break;
        case Kind::K: result = besselK(n, x); break;
        case Kind::Y: result = besselY(n, x); break;
        }
        return std::isfinite(result) ? Value(result) : Value(Err::Num);
    }};
}

// ERF(lower, [upper]) integrates from lower to upper, or from 0 to lower.
// Excel 2010 and later accept negative limits (the older documented #NUM!).
Value errorFunction(const QVector<Arg> &args, double (*f)(double), bool twoLimits)
{
    ArgReader in(args);
    const double a = in.number(0);
    const double b = twoLimits && !in.omitted(1) ? in.number(1) : 0.0;
    if (!in.ok()) return in.error();
    const double result = twoLimits && !in.omitted(1) ? f(b) - f(a) : f(a);
    return std::isfinite(result) ? Value(result) : Value(Err::Num);
}

double erfValue(double x) { return std::erf(x); }
double erfcValue(double x) { return std::erfc(x); }

} // namespace

void registerSpecialFunctions(QHash<QString, FunctionSpec> &r)
{
    r.insert(QStringLiteral("BESSELJ"), bessel(Kind::J));
    r.insert(QStringLiteral("BESSELI"), bessel(Kind::I));
    r.insert(QStringLiteral("BESSELK"), bessel(Kind::K));
    r.insert(QStringLiteral("BESSELY"), bessel(Kind::Y));
    r.insert(QStringLiteral("ERF"), FunctionSpec{1, 2, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        return errorFunction(args, erfValue, true);
    }});
    r.insert(QStringLiteral("ERF.PRECISE"), FunctionSpec{1, 1, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        return errorFunction(args, erfValue, false);
    }});
    r.insert(QStringLiteral("ERFC"), FunctionSpec{1, 1, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        return errorFunction(args, erfcValue, false);
    }});
    r.insert(QStringLiteral("ERFC.PRECISE"), FunctionSpec{1, 1, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        return errorFunction(args, erfcValue, false);
    }});
}

} // namespace QindaOffice::Calc
