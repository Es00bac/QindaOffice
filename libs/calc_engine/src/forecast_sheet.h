// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Data ▸ Forecast ▸ Forecast Sheet (M108, D-125): Excel's Forecast Sheet
// over the Workbook. From a timeline range and a values range it makes a new
// worksheet with the history and the forecast as a table —
//   Timeline | Values | Forecast(Values) | Lower Confidence Bound | Upper …
// whose forecast cells are FORECAST.ETS and FORECAST.ETS.CONFINT formulas
// over the history on that sheet (the forecast column joins the history at its
// last point), optionally the seven FORECAST.ETS.STAT statistics, and a line or
// column chart over the table through the workbook's chart list (the same
// ChartSpec Insert ▸ Chart makes). The forecast numbers are the functions' own
// (docs/qindacalc.md, M101): the new sheet recalculates like any other.
//
// The timeline needs a constant step: a number step (days, years …), or dates
// a whole number of months apart on one day of the month (the month end
// staying the month end). A Forecast Start before the last point forecasts
// from the history before it, so the forecast can be compared with what
// happened.
//
// Qt Core only.

#include "value.h"

#include <QList>
#include <QString>

#include <optional>

namespace QindaOffice::Calc {

class Workbook;

struct ForecastSheetOptions {
    CellRange timeline;  // a column or a row; a first cell that is text is its label
    CellRange values;    // the same shape
    // The last timeline value the forecast runs to (a date serial for dates).
    double forecastEnd = 0.0;
    // Where the forecast starts; nullopt: at the last point of the history.
    std::optional<double> forecastStart;
    double confidence = 0.95;
    bool showInterval = true;       // the lower and upper bound columns
    int seasonality = 1;            // FORECAST.ETS's: 1 detect, 0 none, n >= 2 the length
    bool statistics = false;        // Include forecast statistics
    int dataCompletion = 1;         // 1 interpolate missing points, 0 zeros
    int aggregation = 1;            // FORECAST.ETS's 1 … 7: AVERAGE COUNT COUNTA MAX MEDIAN MIN SUM
    bool columnChart = false;       // Create a column chart (else line)
};

struct ForecastSheetResult {
    QString error;
    qint32 sheet = -1;      // the new sheet
    CellRange table;        // the table on it
    qint32 forecastRows = 0;
};

// Makes the sheet before `sourceSheet` (Excel's place), named Sheet<N>, and
// the chart. Nothing changes when `error` is set.
[[nodiscard]] ForecastSheetResult makeForecastSheet(Workbook &book, qint32 sourceSheet, const ForecastSheetOptions &options);

// The numbers the sheet would show, for the dialog's preview chart: one row
// per timeline point — the history, then the forecast — computed by making
// the sheet on a scratch workbook that holds only the two ranges, so the
// preview and the result agree to the digit and `book` is never touched.
struct ForecastPreviewRow {
    double at = 0.0;
    std::optional<double> history;
    std::optional<double> forecast;
    std::optional<double> lower;
    std::optional<double> upper;
};
struct ForecastPreview {
    QString error;
    QList<ForecastPreviewRow> rows;
    int forecastRows = 0;
};
[[nodiscard]] ForecastPreview forecastPreview(const Workbook &book, qint32 sheet, const ForecastSheetOptions &options);

// What the dialog opens with for a timeline range: the step (and whether it
// counts months), the last point, and a Forecast End a few steps on.
struct ForecastDefaults {
    QString error;
    double last = 0.0;
    double end = 0.0;
    double step = 1.0;
    bool monthly = false;
    qint32 points = 0;
    int seasonality = 1;  // the length the data suggest, 1 when it finds none
    bool dates = false;   // the timeline is formatted as dates
};
[[nodiscard]] ForecastDefaults forecastDefaults(const Workbook &book, qint32 sheet, const CellRange &timeline, const CellRange &values);

} // namespace QindaOffice::Calc
