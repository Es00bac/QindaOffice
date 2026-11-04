// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Number formats for chart text (M105, D-122): axis labels, data labels,
// trendline equations, data tables. office_chart cannot reach calc_engine's
// NumberFormat (the engine links this library), so the painter takes a
// formatter as an option: QindaCalc passes the engine's, every other
// consumer gets basicFormat() — Excel's General, fixed and thousands
// patterns, percent, scientific, literal text and the common date and time
// patterns, enough for what a chart shows.

#include <QDateTime>
#include <QString>

#include <functional>

namespace QindaOffice::Chart {

// Formats `value` with an Excel format code ("General" when empty).
using NumberFormatter = std::function<QString(double value, const QString &formatCode)>;

[[nodiscard]] QString basicFormat(double value, const QString &formatCode);

// Excel's General: up to ten significant digits, shortest form, scientific
// when very large or small.
[[nodiscard]] QString generalFormat(double value);

// A date serial (1900 system; 1904 when `date1904`) as a date.
[[nodiscard]] bool serialToDateTime(double serial, bool date1904, QDateTime *out);

} // namespace QindaOffice::Chart
