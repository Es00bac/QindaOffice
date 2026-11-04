// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Trendline and error-bar arithmetic (M105, D-122): the regressions Excel's
// Add Trendline offers — linear, exponential, logarithmic, polynomial
// (order 2..6), power and moving average — with the optional set intercept,
// forecast forward and backward, the equation and R² Excel shows, and the
// amounts of error bars (fixed value, percentage, standard deviation,
// standard error, custom).
//
// AGENT-NOTE: exponential and power fits are least squares on the
// logarithms (Excel's and LINEST's way), and their R² is that of the
// transformed fit, as Excel reports it. A fit with a set intercept is the
// regression with that constant fixed; its R² is 1 − SSres/SStot about the
// mean of y.

#include "chart_model.h"

#include <QPointF>

#include <functional>

namespace QindaOffice::Chart {

struct Fit {
    bool ok = false;
    QList<double> coefficients;  // polynomial: c0 + c1 x + ... ; others: see equation
    double rSquared = 0;
    std::function<double(double)> evaluate;
    QString equation;            // "y = 0.5x + 2", as Excel's trendline label
};

// A fit of `type` to the points (NaN pairs skipped; log/power fits need
// positive x, exponential/power fits positive y — others are dropped as Excel
// does). `format` shapes the equation's numbers ("General" when empty).
[[nodiscard]] Fit fitTrendline(const Trendline &line, const QList<double> &x, const QList<double> &y,
                               const std::function<QString(double, const QString &)> &format = {});

// The line to draw, from x = (first x − backward) to (last x + forward) in
// `steps` segments (a moving average: one point per x from the period on).
[[nodiscard]] QList<QPointF> trendlinePoints(const Trendline &line, const Fit &fit, const QList<double> &x,
                                             const QList<double> &y, int steps = 60);

// Excel's default trendline name: "Linear (Series1)".
[[nodiscard]] QString trendlineName(const Trendline &line, const QString &seriesName);

// The label's text: the equation and/or R² as Excel writes them.
[[nodiscard]] QString trendlineLabelText(const Trendline &line, const Fit &fit,
                                         const std::function<QString(double, const QString &)> &format = {});

struct ErrorAmounts {
    QList<double> plus;          // per point; NaN = no bar
    QList<double> minus;
};

// The amounts of `bars` for the points of `values` (the y values, or the x
// values of an x-direction bar).
[[nodiscard]] ErrorAmounts errorAmounts(const ErrorBars &bars, const QList<double> &values);

// Basic statistics over the non-NaN entries.
[[nodiscard]] double mean(const QList<double> &values);
[[nodiscard]] double standardDeviation(const QList<double> &values); // sample, n-1
[[nodiscard]] double standardError(const QList<double> &values);

} // namespace QindaOffice::Chart
