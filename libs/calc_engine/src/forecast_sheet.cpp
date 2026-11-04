// SPDX-License-Identifier: GPL-3.0-or-later
// Data ▸ Forecast Sheet (forecast_sheet.h, M108, D-125).

#include "forecast_sheet.h"

#include "chart_data.h"

#include "filter_dates.h"
#include "functions/forecast_ets.h"
#include "structure.h"
#include "table_edit.h"
#include "workbook.h"

#include <QDate>

#include <algorithm>
#include <cmath>

namespace QindaOffice::Calc {

namespace {

struct Point {
    double at = 0.0;
    std::optional<double> value;
};

struct Timeline {
    QList<Point> history; // sorted by timeline, source order kept among equals
    double step = 1.0;    // counts months when `monthly`
    bool monthly = false;
    bool monthEnd = false;
    int dayOfMonth = 1;
    QString error;
};

// A column or a row of cells as a list; the first cell is a label when it is text.
QList<CellAddr> cellsOf(const CellRange &range)
{
    QList<CellAddr> out;
    if (range.topLeft.row == range.bottomRight.row) {
        for (qint32 c = range.topLeft.col; c <= range.bottomRight.col; ++c) {
            out.append({range.topLeft.row, c});
        }
    } else {
        for (qint32 r = range.topLeft.row; r <= range.bottomRight.row; ++r) {
            out.append({r, range.topLeft.col});
        }
    }
    return out;
}

QDate dateOf(double serial)
{
    return dateTimeFromSerial(serial).date();
}

int monthsBetween(const QDate &a, const QDate &b)
{
    return (b.year() - a.year()) * 12 + (b.month() - a.month());
}

Timeline readTimeline(const Workbook &book, qint32 sheet, const CellRange &timeline, const CellRange &values, QString *label,
                      QString *valueLabel)
{
    Timeline out;
    if (!timeline.isValid() || !values.isValid()) {
        out.error = QStringLiteral("Choose a timeline range and a values range.");
        return out;
    }
    QList<CellAddr> t = cellsOf(timeline);
    QList<CellAddr> v = cellsOf(values);
    if (t.size() != v.size() || (timeline.topLeft.row == timeline.bottomRight.row) != (values.topLeft.row == values.bottomRight.row)) {
        out.error = QStringLiteral("The timeline and the values need the same number of cells.");
        return out;
    }
    // A text first cell is the label of the column; it is not data.
    if (!t.isEmpty() && isText(book.cellValue(sheet, t.first().row, t.first().col))) {
        *label = toText(book.cellValue(sheet, t.first().row, t.first().col));
        t.removeFirst();
        if (isText(book.cellValue(sheet, v.first().row, v.first().col))) {
            *valueLabel = toText(book.cellValue(sheet, v.first().row, v.first().col));
        }
        v.removeFirst();
    }
    for (qsizetype i = 0; i < t.size(); ++i) {
        const Value tv = book.cellValue(sheet, t.at(i).row, t.at(i).col);
        const Value vv = book.cellValue(sheet, v.at(i).row, v.at(i).col);
        if (!isNumber(tv)) {
            out.error = QStringLiteral("The timeline range needs numbers or dates.");
            return out;
        }
        Point p;
        p.at = std::get<double>(tv);
        if (isNumber(vv)) {
            p.value = std::get<double>(vv);
        } else if (!isBlank(vv)) {
            out.error = QStringLiteral("The values range needs numbers.");
            return out;
        }
        out.history.append(p);
    }
    std::stable_sort(out.history.begin(), out.history.end(), [](const Point &a, const Point &b) { return a.at < b.at; });
    QList<double> distinct;
    for (const Point &p : std::as_const(out.history)) {
        if (distinct.isEmpty() || distinct.last() != p.at) {
            distinct.append(p.at);
        }
    }
    if (distinct.size() < 3) {
        out.error = QStringLiteral("A forecast needs at least three timeline points.");
        return out;
    }
    // A constant step: any unit (days, years …) when every gap is a whole
    // multiple of the smallest; else whole months between dates that share a
    // day of the month (or are all month ends).
    double smallest = distinct.at(1) - distinct.at(0);
    for (qsizetype i = 2; i < distinct.size(); ++i) {
        smallest = std::min(smallest, distinct.at(i) - distinct.at(i - 1));
    }
    bool linear = smallest > 0;
    for (qsizetype i = 1; i < distinct.size() && linear; ++i) {
        const double ratio = (distinct.at(i) - distinct.at(i - 1)) / smallest;
        linear = std::abs(ratio - std::round(ratio)) < 1e-9;
    }
    if (linear) {
        out.step = smallest;
        return out;
    }
    bool monthly = true;
    int monthStep = 0;
    bool allEnds = true;
    const int monthDay = dateOf(distinct.first()).day();
    for (qsizetype i = 0; i < distinct.size() && monthly; ++i) {
        const QDate d = dateOf(distinct.at(i));
        monthly = std::floor(distinct.at(i)) == distinct.at(i);
        allEnds = allEnds && d.day() == d.daysInMonth();
        if (i > 0 && monthly) {
            const int gap = monthsBetween(dateOf(distinct.at(i - 1)), d);
            monthly = gap > 0;
            monthStep = monthStep == 0 ? gap : std::min(monthStep, gap);
        }
    }
    for (qsizetype i = 1; i < distinct.size() && monthly; ++i) {
        const QDate d = dateOf(distinct.at(i));
        monthly = (d.day() == monthDay || (allEnds && d.day() == d.daysInMonth()))
            && monthsBetween(dateOf(distinct.first()), d) % std::max(1, monthStep) == 0;
    }
    if (!monthly) {
        out.error = QStringLiteral("The timeline range needs a constant step between its values.");
        return out;
    }
    out.monthly = true;
    out.step = monthStep;
    out.monthEnd = allEnds;
    out.dayOfMonth = monthDay;
    return out;
}

// The point `n` steps after `from`.
double advance(const Timeline &t, double from, int n)
{
    if (!t.monthly) {
        return from + t.step * n;
    }
    const QDate base = dateOf(from);
    QDate next = QDate(base.year(), base.month(), 1).addMonths(int(t.step) * n);
    next.setDate(next.year(), next.month(), t.monthEnd ? next.daysInMonth() : std::min(t.dayOfMonth, next.daysInMonth()));
    return serialFromDate(next);
}

} // namespace

ForecastDefaults forecastDefaults(const Workbook &book, qint32 sheet, const CellRange &timeline, const CellRange &values)
{
    ForecastDefaults out;
    QString label;
    QString valueLabel;
    const Timeline t = readTimeline(book, sheet, timeline, values, &label, &valueLabel);
    if (!t.error.isEmpty()) {
        out.error = t.error;
        return out;
    }
    out.last = t.history.last().at;
    out.step = t.step;
    out.monthly = t.monthly;
    out.points = qint32(t.history.size());
    // A few steps on: a quarter of the history, at least two.
    out.end = advance(t, out.last, std::max(2, int(t.history.size() / 4)));
    const CellAddr first = cellsOf(timeline).last();
    const CellStyle *style = book.style(book.sheetAt(sheet).styleIdAt(first));
    out.dates = style != nullptr && isDateFormatCode(style->numberFormat);
    QVector<double> series;
    for (const Point &p : t.history) {
        series.append(p.value.value_or(0.0));
    }
    out.seasonality = Stats::detectSeasonality(series);
    return out;
}

ForecastSheetResult makeForecastSheet(Workbook &book, qint32 sourceSheet, const ForecastSheetOptions &options)
{
    ForecastSheetResult result;
    QString label;
    QString valueLabel;
    const Timeline t = readTimeline(book, sourceSheet, options.timeline, options.values, &label, &valueLabel);
    if (!t.error.isEmpty()) {
        result.error = t.error;
        return result;
    }
    const double lastAt = t.history.last().at;
    if (!(options.forecastEnd > lastAt) && !options.forecastStart.has_value()) {
        result.error = QStringLiteral("The forecast end needs to be after the last point of the timeline.");
        return result;
    }
    if (options.confidence <= 0.0 || options.confidence >= 1.0) {
        result.error = QStringLiteral("The confidence interval needs to be between 0 and 100 percent.");
        return result;
    }
    const double start = options.forecastStart.value_or(lastAt);
    if (start < t.history.first().at || start > lastAt) {
        result.error = QStringLiteral("The forecast start needs to be within the timeline, or at its last point.");
        return result;
    }
    // The forecast rows: from the first history row at or after the start, then on past the history.
    const qsizetype histRows = t.history.size();
    qsizetype firstForecast = histRows;
    for (qsizetype i = 0; i < histRows; ++i) {
        if (t.history.at(i).at >= start) {
            firstForecast = i;
            break;
        }
    }
    QList<double> extra;
    for (int n = 1; n < 100000; ++n) {
        const double next = advance(t, lastAt, n);
        if (next > options.forecastEnd + 1e-9) {
            break;
        }
        extra.append(next);
    }
    if (extra.isEmpty() && firstForecast >= histRows - 1) {
        result.error = QStringLiteral("The forecast end leaves no points to forecast.");
        return result;
    }
    // The model uses the history before the forecast starts, but the last point itself joins the line.
    const qsizetype modelEnd = start >= lastAt ? histRows : firstForecast; // rows [0, modelEnd) feed the model
    if (modelEnd < 3) {
        result.error = QStringLiteral("A forecast needs at least three timeline points before it starts.");
        return result;
    }

    // The new sheet, before the source (Excel's place).
    QString name;
    for (int n = 1; name.isEmpty() || book.sheetIndex(name) >= 0; ++n) {
        name = QStringLiteral("Sheet%1").arg(n);
    }
    if (!insertSheetAt(book, sourceSheet, name)) {
        result.error = QStringLiteral("The forecast sheet could not be added.");
        return result;
    }
    const qint32 created = sourceSheet; // inserted at the source's place: the source moved up one
    Sheet &sheet = book.sheetAt(created);
    const qint32 sourceNow = sourceSheet + 1;
    const CellAddr firstTime = cellsOf(options.timeline).last();
    const qint32 timeStyle = book.sheetAt(sourceNow).styleIdAt(firstTime);

    const QString timeName = label.isEmpty() ? QStringLiteral("Timeline") : label;
    const QString valueName = valueLabel.isEmpty() ? QStringLiteral("Values") : valueLabel;
    const bool interval = options.showInterval;
    const int columns = interval ? 5 : 3;
    book.beginBatch();
    book.setCellValue(created, {0, 0}, Value(timeName));
    book.setCellValue(created, {0, 1}, Value(valueName));
    book.setCellValue(created, {0, 2}, Value(QStringLiteral("Forecast(%1)").arg(valueName)));
    if (interval) {
        book.setCellValue(created, {0, 3}, Value(QStringLiteral("Lower Confidence Bound(%1)").arg(valueName)));
        book.setCellValue(created, {0, 4}, Value(QStringLiteral("Upper Confidence Bound(%1)").arg(valueName)));
    }
    const qint32 rows = qint32(histRows + extra.size());
    const QString values = QStringLiteral("$B$2:$B$%1").arg(modelEnd + 1);
    const QString timeline = QStringLiteral("$A$2:$A$%1").arg(modelEnd + 1);
    const QString tail = QStringLiteral("%1,%2,%3").arg(options.seasonality).arg(options.dataCompletion).arg(options.aggregation);
    for (qint32 i = 0; i < rows; ++i) {
        const qint32 row = i + 1;
        const bool inHistory = i < histRows;
        const double at = inHistory ? t.history.at(i).at : extra.at(i - histRows);
        book.setCellValue(created, {row, 0}, Value(at));
        sheet.setStyleIdAt({row, 0}, timeStyle);
        if (inHistory && t.history.at(i).value.has_value()) {
            book.setCellValue(created, {row, 1}, Value(*t.history.at(i).value));
        }
        const bool joins = inHistory && i == histRows - 1 && start >= lastAt; // the line starts from the last real value
        if (joins) {
            book.setCellInput(created, {row, 2}, QStringLiteral("=B%1").arg(row + 1));
            if (interval) {
                book.setCellInput(created, {row, 3}, QStringLiteral("=B%1").arg(row + 1));
                book.setCellInput(created, {row, 4}, QStringLiteral("=B%1").arg(row + 1));
            }
        } else if (i >= firstForecast) {
            book.setCellInput(created, {row, 2}, QStringLiteral("=FORECAST.ETS(A%1,%2,%3,%4)").arg(row + 1).arg(values, timeline, tail));
            if (interval) {
                const QString band = QStringLiteral("FORECAST.ETS.CONFINT(A%1,%2,%3,%4,%5)")
                                         .arg(row + 1).arg(values, timeline).arg(QString::number(options.confidence, 'g', 15), tail);
                book.setCellInput(created, {row, 3}, QStringLiteral("=C%1-%2").arg(row + 1).arg(band));
                book.setCellInput(created, {row, 4}, QStringLiteral("=C%1+%2").arg(row + 1).arg(band));
            }
        }
    }
    // The statistics block beside the table.
    if (options.statistics) {
        const QString statTail = QStringLiteral("%1,%2,%3").arg(options.seasonality).arg(options.dataCompletion).arg(options.aggregation);
        book.setCellValue(created, {0, columns + 1}, Value(QStringLiteral("Forecast Statistics")));
        const QStringList names{QStringLiteral("Alpha"), QStringLiteral("Beta"), QStringLiteral("Gamma"), QStringLiteral("MASE"),
                                QStringLiteral("SMAPE"), QStringLiteral("MAE"), QStringLiteral("RMSE")};
        for (int s = 0; s < names.size(); ++s) {
            book.setCellValue(created, {s + 1, columns + 1}, Value(names.at(s)));
            book.setCellInput(created, {s + 1, columns + 2}, QStringLiteral("=FORECAST.ETS.STAT(%1,%2,%3,%4)").arg(values, timeline).arg(s + 1).arg(statTail));
        }
    }
    book.endBatch();
    result.table = {{0, 0}, {rows, columns - 1}};
    result.sheet = created;
    result.forecastRows = qint32(rows - firstForecast);
    QString tableError;
    static_cast<void>(createTable(book, created, result.table, &tableError));
    // Wide enough for dates and headings.
    sheet.setColumnWidth(0, 100);
    for (int c = 1; c < columns; ++c) {
        sheet.setColumnWidth(c, 150);
    }
    if (options.statistics) {
        sheet.setColumnWidth(columns + 1, 130);
    }

    // The chart: a line or columns over the table, beside it — made the way
    // Insert ▸ Chart makes one (M105's chart model, chart_data.h), so it has
    // a chart part to draw, edit and save: the headings name the series, the
    // timeline the categories.
    ChartLayout layout;
    layout.seriesInColumns = true;
    layout.headerRow = true;
    layout.headerColumn = true;
    const CellRange plotted{{0, 0}, {rows, columns - 1}};
    book.charts.append(makeChart(book, options.columnChart ? QStringLiteral("column.clustered") : QStringLiteral("line.standard"),
                                 created, plotted, layout, QStringLiteral("Forecast"), options.statistics ? 9 : 1, columns + 1));
    return result;
}

} // namespace QindaOffice::Calc
