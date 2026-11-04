// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The arithmetic AutoFill and the Series dialog share (fill_series.h):
// internal to calc_engine, no state.

#include "fill_series.h"

#include <QList>

namespace QindaOffice::Calc::FillMath {

// Rounded to 15 significant digits (Excel stores no more): 0.1 + 0.2 is 0.3.
[[nodiscard]] double clean(double value);
[[nodiscard]] Value numberValue(double value);

struct Line {
    double intercept = 0;
    double slope = 0;
    [[nodiscard]] double at(double x) const { return intercept + slope * x; }
};
// Least squares through (0, y0), (1, y1), ...; one point is a flat line.
[[nodiscard]] Line fitLine(const QList<double> &y);

// The `count` values after the numbers `y`, on their linear (or growth) trend;
// a single number steps by `singleStep` (added, or the ratio for growth).
[[nodiscard]] QList<Value> numberTrend(const QList<double> &y, qint32 count, bool growth, double singleStep);

// Whole months between two dates on the same day of the month (or both on a
// month's last day); nullopt otherwise.
[[nodiscard]] std::optional<int> wholeMonthsBetween(double a, double b);
[[nodiscard]] QDate addWeekdays(QDate date, int steps);
// start + n units of `unit` (Days, Weekdays, Months, Years), keeping the time of day.
[[nodiscard]] double dateAdvance(double start, FillKind unit, qint64 n);

} // namespace QindaOffice::Calc::FillMath
