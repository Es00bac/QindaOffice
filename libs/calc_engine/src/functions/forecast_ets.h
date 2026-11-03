// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// FORECAST.ETS and its companions (M101, D-117): exponential triple smoothing,
// the AAA form — additive error, additive trend, additive seasonality — that
// Microsoft names for these functions.
//
// AGENT-NOTE: Microsoft documents the arguments, the statistics and the error
// values of these functions but not the optimiser or the starting states, so
// the numbers are the engine's own and agree with Excel's exactly only where
// the answer does not depend on them: a series that the model fits without
// error (a straight line, a line plus a repeating pattern) is continued
// exactly, whatever the optimiser does. On noisy data the smoothing
// parameters, and with them the forecasts, differ from Excel's in the last
// digits to a few percent (docs/qindacalc.md, "M101 statistics"). The model:
//   forecast  y^[t] = l[t-1] + b[t-1] + s[t-m]          (m = season length, 0 = none)
//   level     l[t] = a (y[t] - s[t-m]) + (1 - a)(l[t-1] + b[t-1])
//   trend     b[t] = B (l[t] - l[t-1]) + (1 - B) b[t-1]
//   season    s[t] = G (y[t] - l[t]) + (1 - G) s[t-m]
// with a, B, G in [0, 1] chosen to minimise the sum of squared one-step errors.

#include "functions.h"

namespace QindaOffice::Calc::Stats {

// The values placed on a regular grid: one per step from the first time
// stamp to the last, gaps filled, duplicates aggregated.
struct EtsSeries {
    QVector<double> values;
    double origin = 0.0;   // coordinate of values[0] (days, or months for monthly dates)
    double step = 1.0;     // coordinate units per grid step
    bool monthly = false;  // dates on one day of the month: the coordinate counts months
    int dayOfMonth = 0;    // that day (0 = the last day of each month)
    // The grid position of a time stamp as the target of a forecast (may be
    // fractional); false when it cannot be placed.
    [[nodiscard]] bool positionOf(double stamp, double *position) const;
};

// Reads `values` and `timeline` (equal size, else #N/A) into a grid.
// completion: 1 interpolates missing points, 0 makes them zeros; aggregation
// 1..7 = AVERAGE, COUNT, COUNTA, MAX, MEDIAN, MIN, SUM. Errors are Excel's:
// #N/A sizes, #VALUE! non-numbers, #NUM! no constant step or bad options.
[[nodiscard]] Value readEtsSeries(const EvalContext &ctx, const Arg &values, const Arg &timeline, int completion,
                                  int aggregation, EtsSeries *out);

// Season length found in the data (FORECAST.ETS.SEASONALITY): the position of
// the strongest repeat in the autocorrelation of the detrended series, the
// shortest one among equally strong; 1 when there is none.
[[nodiscard]] int detectSeasonality(const QVector<double> &values);

struct EtsModel {
    int period = 0;          // season length used, 0 = none
    double alpha = 0.0;      // level
    double beta = 0.0;       // trend
    double gamma = 0.0;      // season
    double level = 0.0;      // states after the last point
    double trend = 0.0;
    QVector<double> season;  // ring: season[t % period] for the last t of each phase
    QVector<double> fitted;  // one-step forecasts of each grid value
    double mae = 0.0;
    double rmse = 0.0;
    double smape = 0.0;
    double mase = 0.0;       // NaN when the naive scale is zero but the error is not
    // Forecast `ahead` grid steps past the last value (fractions interpolate;
    // 0 is the fitted value of the last point).
    [[nodiscard]] double forecast(double ahead) const;
    // Half-width of the interval at `ahead` steps for a confidence level
    // (the normal quantile times the forecast standard deviation).
    [[nodiscard]] double interval(double ahead, double confidence) const;
};

// Fits the model; `period` 0 or >= 2 (2 * period values needed when seasonal).
[[nodiscard]] EtsModel fitEtsModel(const QVector<double> &values, int period);

} // namespace QindaOffice::Calc::Stats
