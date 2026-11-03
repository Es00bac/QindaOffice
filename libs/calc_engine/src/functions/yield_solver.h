// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The yield solver behind YIELD and ODDFYIELD (M100, D-116). Microsoft
// documents both as Newton iterations on the price formula, repeated up to
// 100 times, with #NUM! when they do not settle. The price of a bond falls
// as its yield rises, so the root is unique; it is bracketed here and
// found by Newton steps that never leave the bracket, which reaches the
// same root as Excel's iteration from a start where that converges, and
// fails (nullopt) only when no yield can produce the price.

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>

namespace QindaOffice::Calc {

// The yield y > -frequency at which price(y) == target. `guess` is the
// start (Excel starts from the coupon rate).
[[nodiscard]] inline std::optional<double> solveYield(const std::function<double(double)> &price, double target,
                                                       double frequency, double guess)
{
    double lo = -frequency * (1.0 - 1e-9);
    double hi = std::max(guess, 0.1);
    if (!(price(lo) >= target)) {
        return std::nullopt;
    }
    for (int i = 0; price(hi) > target; ++i) {
        lo = hi;
        hi *= 2.0;
        if (i > 60) {
            return std::nullopt;
        }
    }
    double y = std::clamp(guess, lo, hi);
    for (int i = 0; i < 200; ++i) {
        const double miss = price(y) - target;
        if (miss == 0.0) {
            return y;
        }
        if (miss > 0.0) {
            lo = y;
        } else {
            hi = y;
        }
        const double step = 1e-7 * std::max(1.0, std::abs(y));
        const double slope = (price(y + step) - price(y - step)) / (2.0 * step);
        double next = slope < 0.0 ? y - miss / slope : (lo + hi) / 2.0;
        if (!(next > lo && next < hi)) {
            next = (lo + hi) / 2.0;
        }
        const double scale = std::max(1.0, std::abs(y));
        if (std::abs(next - y) <= 1e-15 * scale || hi - lo <= 1e-16 * scale) {
            return next;
        }
        y = next;
    }
    return std::nullopt;
}

} // namespace QindaOffice::Calc
