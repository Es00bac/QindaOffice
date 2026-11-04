// SPDX-License-Identifier: GPL-3.0-or-later
// M108 (D-125): Data ▸ Forecast Sheet — the new sheet's table (timeline,
// values, Forecast(...) and the confidence bounds as FORECAST.ETS and
// FORECAST.ETS.CONFINT formulas over the history on that sheet, joining the
// history at its last point), the timeline's constant step (numbers, days,
// whole months on a day or a month end, years), a Forecast Start inside the
// history, the seven statistics, the chart through the workbook's chart list,
// and Excel's refusals.

#include "forecast_sheet.h"

#include "sheet.h"
#include "workbook.h"

#include "functions/functions.h"

#include <QtTest>

#include <cmath>

using namespace QindaOffice::Calc;

namespace {

CellAddr at(qint32 row, qint32 col)
{
    return {row, col};
}

double num(const Workbook &book, qint32 sheet, qint32 row, qint32 col)
{
    return toNumber(book.cellValue(sheet, row, col)).value_or(-99999.0);
}

// A source sheet "Data": timeline in column A, values in column B, rows 1.. (no label).
struct Fixture {
    Workbook book;
    Fixture(const QList<double> &timeline, const QList<double> &values, bool labels = false)
    {
        Sheet &sheet = book.addSheet(QStringLiteral("Data"));
        Q_UNUSED(sheet)
        qint32 row = 0;
        if (labels) {
            book.setCellInput(0, at(0, 0), QStringLiteral("Date"));
            book.setCellInput(0, at(0, 1), QStringLiteral("Sales"));
            row = 1;
        }
        for (qsizetype i = 0; i < timeline.size(); ++i) {
            book.setCellValue(0, at(row + qint32(i), 0), Value(timeline.at(i)));
            book.setCellValue(0, at(row + qint32(i), 1), Value(values.at(i)));
        }
    }
    ForecastSheetOptions options(qint32 rows, bool labels = false) const
    {
        ForecastSheetOptions o;
        o.timeline = {at(0, 0), at(rows - 1 + (labels ? 1 : 0), 0)};
        o.values = {at(0, 1), at(rows - 1 + (labels ? 1 : 0), 1)};
        return o;
    }
};

QList<double> line(int n, double from, double step)
{
    QList<double> out;
    for (int i = 0; i < n; ++i) {
        out.append(from + step * i);
    }
    return out;
}

} // namespace

class CalcForecastSheetTest : public QObject {
    Q_OBJECT
private slots:
    void anExactLineContinuesWithTheFormulasExcelWrites();
    void labelsNameTheColumns();
    void datesAMonthApartAndMonthEnds();
    void yearsAndTheStatisticsBlock();
    void aSeasonalSeriesIsContinuedExactly();
    void aForecastStartInsideTheHistory();
    void withoutTheIntervalAndAColumnChart();
    void excelsRefusals();
    void defaultsForTheDialog();
};

void CalcForecastSheetTest::anExactLineContinuesWithTheFormulasExcelWrites()
{
    Fixture f(line(6, 1, 1), line(6, 10, 10)); // t = 1..6, y = 10, 20 … 60
    ForecastSheetOptions o = f.options(6);
    o.forecastEnd = 9;
    const ForecastSheetResult r = makeForecastSheet(f.book, 0, o);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    // Before the source sheet, named SheetN; the source moved up by one.
    QCOMPARE(r.sheet, 0);
    QCOMPARE(f.book.sheetName(0), QStringLiteral("Sheet1"));
    QCOMPARE(f.book.sheetName(1), QStringLiteral("Data"));
    QCOMPARE(r.table, (CellRange{at(0, 0), at(9, 4)}));
    QCOMPARE(r.forecastRows, 4); // the last history row and three more
    const Workbook &book = f.book;
    QCOMPARE(toText(book.cellValue(0, 0, 0)), QStringLiteral("Timeline"));
    QCOMPARE(toText(book.cellValue(0, 0, 1)), QStringLiteral("Values"));
    QCOMPARE(toText(book.cellValue(0, 0, 2)), QStringLiteral("Forecast(Values)"));
    QCOMPARE(toText(book.cellValue(0, 0, 3)), QStringLiteral("Lower Confidence Bound(Values)"));
    QCOMPARE(toText(book.cellValue(0, 0, 4)), QStringLiteral("Upper Confidence Bound(Values)"));
    // The history is copied; the forecast column joins it at the last real value.
    QCOMPARE(num(book, 0, 1, 1), 10.0);
    QCOMPARE(num(book, 0, 6, 1), 60.0);
    QCOMPARE(book.sheetAt(0).cellAt(at(6, 2))->formula, QStringLiteral("B7"));
    QCOMPARE(num(book, 0, 6, 2), 60.0);
    QVERIFY(isBlank(book.cellValue(0, 7, 1))); // no real value after the history
    // Then FORECAST.ETS and FORECAST.ETS.CONFINT, over the history on this sheet.
    QCOMPARE(book.sheetAt(0).cellAt(at(7, 2))->formula, QStringLiteral("FORECAST.ETS(A8,$B$2:$B$7,$A$2:$A$7,1,1,1)"));
    QCOMPARE(book.sheetAt(0).cellAt(at(7, 3))->formula,
             QStringLiteral("C8-FORECAST.ETS.CONFINT(A8,$B$2:$B$7,$A$2:$A$7,0.95,1,1,1)"));
    QCOMPARE(book.sheetAt(0).cellAt(at(7, 4))->formula,
             QStringLiteral("C8+FORECAST.ETS.CONFINT(A8,$B$2:$B$7,$A$2:$A$7,0.95,1,1,1)"));
    // An exactly fitted line is continued exactly, with no uncertainty.
    QVERIFY(std::abs(num(book, 0, 7, 2) - 70.0) < 1e-6);
    QVERIFY(std::abs(num(book, 0, 8, 2) - 80.0) < 1e-6);
    QVERIFY(std::abs(num(book, 0, 9, 2) - 90.0) < 1e-6);
    QVERIFY(std::abs(num(book, 0, 9, 3) - 90.0) < 1e-6);
    QVERIFY(std::abs(num(book, 0, 9, 4) - 90.0) < 1e-6);
    // The timeline continues the step.
    QCOMPARE(num(book, 0, 7, 0), 7.0);
    QCOMPARE(num(book, 0, 9, 0), 9.0);
    // The source was not touched, and the table and the chart exist.
    QCOMPARE(num(book, 1, 5, 1), 60.0);
    QCOMPARE(f.book.sheetAt(0).tables().size(), 1);
    QCOMPARE(f.book.charts.size(), 1);
    QCOMPARE(f.book.charts.first().kind, ChartSpec::Kind::Line);
    QCOMPARE(f.book.charts.first().sheet, 0);
    // M105's chart model (makeChart): a chart part over A1:E10 — the headings
    // naming the series, the timeline the categories: one series per column
    // after it (Values, Forecast, Lower and Upper Confidence Bound).
    QVERIFY(f.book.charts.first().part != nullptr);
    QCOMPARE(f.book.charts.first().series.size(), 4);
}

void CalcForecastSheetTest::labelsNameTheColumns()
{
    Fixture f(line(5, 1, 1), line(5, 100, 5), true);
    ForecastSheetOptions o = f.options(5, true);
    o.forecastEnd = 7;
    const ForecastSheetResult r = makeForecastSheet(f.book, 0, o);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(toText(f.book.cellValue(0, 0, 0)), QStringLiteral("Date"));
    QCOMPARE(toText(f.book.cellValue(0, 0, 1)), QStringLiteral("Sales"));
    QCOMPARE(toText(f.book.cellValue(0, 0, 2)), QStringLiteral("Forecast(Sales)"));
    QCOMPARE(toText(f.book.cellValue(0, 0, 4)), QStringLiteral("Upper Confidence Bound(Sales)"));
    QCOMPARE(num(f.book, 0, 1, 1), 100.0); // the label row is not data
    QVERIFY(std::abs(num(f.book, 0, 7, 2) - 130.0) < 1e-6);
}

void CalcForecastSheetTest::datesAMonthApartAndMonthEnds()
{
    QList<double> firsts;
    for (int m = 1; m <= 6; ++m) {
        firsts.append(serialFromDate(QDate(2026, m, 1)));
    }
    Fixture f(firsts, line(6, 10, 10));
    ForecastSheetOptions o = f.options(6);
    o.forecastEnd = serialFromDate(QDate(2026, 9, 1));
    ForecastSheetResult r = makeForecastSheet(f.book, 0, o);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(num(f.book, 0, 7, 0), serialFromDate(QDate(2026, 7, 1)));
    QCOMPARE(num(f.book, 0, 9, 0), serialFromDate(QDate(2026, 9, 1)));
    QVERIFY(std::abs(num(f.book, 0, 9, 2) - 90.0) < 1e-3);
    // Month ends stay month ends (Jan 31, Feb 28, Mar 31 …).
    QList<double> ends;
    for (int m = 1; m <= 6; ++m) {
        const QDate first(2026, m, 1);
        ends.append(serialFromDate(QDate(2026, m, first.daysInMonth())));
    }
    Fixture g(ends, line(6, 5, 1));
    ForecastSheetOptions p = g.options(6);
    p.forecastEnd = serialFromDate(QDate(2026, 9, 30));
    r = makeForecastSheet(g.book, 0, p);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(num(g.book, 0, 7, 0), serialFromDate(QDate(2026, 7, 31)));
    QCOMPARE(num(g.book, 0, 8, 0), serialFromDate(QDate(2026, 8, 31)));
    QCOMPARE(num(g.book, 0, 9, 0), serialFromDate(QDate(2026, 9, 30)));
    // Dates a day apart count days.
    Fixture h(line(6, serialFromDate(QDate(2026, 3, 1)), 1), line(6, 1, 1));
    ForecastSheetOptions q = h.options(6);
    q.forecastEnd = serialFromDate(QDate(2026, 3, 9));
    r = makeForecastSheet(h.book, 0, q);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(num(h.book, 0, 7, 0), serialFromDate(QDate(2026, 3, 7)));
    QCOMPARE(r.forecastRows, 4);
}

void CalcForecastSheetTest::yearsAndTheStatisticsBlock()
{
    QList<double> years;
    for (int y = 2020; y <= 2025; ++y) {
        years.append(serialFromDate(QDate(y, 1, 1)));
    }
    Fixture f(years, line(6, 10, 10));
    ForecastSheetOptions o = f.options(6);
    o.forecastEnd = serialFromDate(QDate(2027, 1, 1));
    o.statistics = true;
    const ForecastSheetResult r = makeForecastSheet(f.book, 0, o);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(num(f.book, 0, 7, 0), serialFromDate(QDate(2026, 1, 1)));
    QCOMPARE(num(f.book, 0, 8, 0), serialFromDate(QDate(2027, 1, 1)));
    // The statistics: "Forecast Statistics" over Alpha … RMSE, FORECAST.ETS.STAT with 1 … 7.
    const Sheet &sheet = f.book.sheetAt(0);
    QCOMPARE(toText(f.book.cellValue(0, 0, 6)), QStringLiteral("Forecast Statistics"));
    const QStringList names{QStringLiteral("Alpha"), QStringLiteral("Beta"), QStringLiteral("Gamma"), QStringLiteral("MASE"),
                            QStringLiteral("SMAPE"), QStringLiteral("MAE"), QStringLiteral("RMSE")};
    for (int s = 0; s < names.size(); ++s) {
        QCOMPARE(toText(f.book.cellValue(0, s + 1, 6)), names.at(s));
        QCOMPARE(sheet.cellAt(at(s + 1, 7))->formula,
                 QStringLiteral("FORECAST.ETS.STAT($B$2:$B$7,$A$2:$A$7,%1,1,1,1)").arg(s + 1));
        QVERIFY2(!isErr(f.book.cellValue(0, s + 1, 7)), qPrintable(names.at(s)));
    }
    // An exact line leaves no error.
    QVERIFY(std::abs(num(f.book, 0, 6, 7)) < 1e-6); // MAE
    QVERIFY(std::abs(num(f.book, 0, 7, 7)) < 1e-6); // RMSE
    // The chart sits beside the statistics.
    QCOMPARE(f.book.charts.first().anchorCol, 6);
}

void CalcForecastSheetTest::aSeasonalSeriesIsContinuedExactly()
{
    // y = 10 + 2t + pattern[t % 4], four seasons of history.
    const double pattern[4] = {0, 5, -3, 2};
    QList<double> values;
    for (int t = 0; t < 16; ++t) {
        values.append(10 + 2 * t + pattern[t % 4]);
    }
    Fixture f(line(16, 1, 1), values);
    ForecastSheetOptions o = f.options(16);
    o.forecastEnd = 20;
    o.seasonality = 4; // set manually
    const ForecastSheetResult r = makeForecastSheet(f.book, 0, o);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(f.book.sheetAt(0).cellAt(at(17, 2))->formula, QStringLiteral("FORECAST.ETS(A18,$B$2:$B$17,$A$2:$A$17,4,1,1)"));
    for (int t = 16; t < 20; ++t) {
        const double expected = 10 + 2 * t + pattern[t % 4];
        QVERIFY2(std::abs(num(f.book, 0, t + 1, 2) - expected) < 1e-3, qPrintable(QString::number(t)));
    }
}

void CalcForecastSheetTest::aForecastStartInsideTheHistory()
{
    Fixture f(line(10, 1, 1), line(10, 10, 10));
    ForecastSheetOptions o = f.options(10);
    o.forecastStart = 7; // forecast from t = 7 using t = 1..6
    o.forecastEnd = 12;
    const ForecastSheetResult r = makeForecastSheet(f.book, 0, o);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    // Rows 1..6 (t = 1..6) have no forecast; from t = 7 the formulas read t = 1..6 only.
    QVERIFY(isBlank(f.book.cellValue(0, 6, 2)));
    QCOMPARE(f.book.sheetAt(0).cellAt(at(7, 2))->formula, QStringLiteral("FORECAST.ETS(A8,$B$2:$B$7,$A$2:$A$7,1,1,1)"));
    QCOMPARE(f.book.sheetAt(0).cellAt(at(10, 2))->formula, QStringLiteral("FORECAST.ETS(A11,$B$2:$B$7,$A$2:$A$7,1,1,1)"));
    // The real values stay beside their forecasts, to compare.
    QCOMPARE(num(f.book, 0, 8, 1), 80.0);
    QVERIFY(std::abs(num(f.book, 0, 8, 2) - 80.0) < 1e-6);
    // The history's last point does not "join" now: it is a forecast like the rest.
    QCOMPARE(f.book.sheetAt(0).cellAt(at(10, 2))->formula.startsWith(QStringLiteral("FORECAST.ETS")), true);
    QCOMPARE(num(f.book, 0, 11, 0), 11.0);
    QCOMPARE(num(f.book, 0, 12, 0), 12.0);
    QCOMPARE(r.forecastRows, 6); // t = 7 … 12
}

void CalcForecastSheetTest::withoutTheIntervalAndAColumnChart()
{
    Fixture f(line(6, 1, 1), line(6, 10, 10));
    ForecastSheetOptions o = f.options(6);
    o.forecastEnd = 8;
    o.showInterval = false;
    o.columnChart = true;
    o.dataCompletion = 0;
    o.aggregation = 7;
    const ForecastSheetResult r = makeForecastSheet(f.book, 0, o);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(r.table, (CellRange{at(0, 0), at(8, 2)}));
    QVERIFY(isBlank(f.book.cellValue(0, 0, 3)));
    QCOMPARE(f.book.sheetAt(0).cellAt(at(7, 2))->formula, QStringLiteral("FORECAST.ETS(A8,$B$2:$B$7,$A$2:$A$7,1,0,7)"));
    QCOMPARE(f.book.charts.first().kind, ChartSpec::Kind::Bar);
    QVERIFY(f.book.charts.first().part != nullptr); // A1:C9: Values and Forecast
    QCOMPARE(f.book.charts.first().series.size(), 2);
}

void CalcForecastSheetTest::excelsRefusals()
{
    Fixture f(line(6, 1, 1), line(6, 10, 10));
    const int sheets = f.book.sheetCount();
    ForecastSheetOptions o = f.options(6);
    o.forecastEnd = 3; // not after the last point
    QVERIFY(makeForecastSheet(f.book, 0, o).error.contains(QStringLiteral("after")));
    o.forecastEnd = 9;
    o.confidence = 1.5;
    QVERIFY(!makeForecastSheet(f.book, 0, o).error.isEmpty());
    o.confidence = 0.95;
    o.values = {at(0, 1), at(4, 1)}; // a different length
    QVERIFY(makeForecastSheet(f.book, 0, o).error.contains(QStringLiteral("same number")));
    o = f.options(6);
    o.forecastEnd = 9;
    f.book.setCellInput(0, at(2, 0), QStringLiteral("x")); // text on the timeline
    QVERIFY(makeForecastSheet(f.book, 0, o).error.contains(QStringLiteral("timeline")));
    f.book.setCellValue(0, at(2, 0), Value(3.0));
    f.book.setCellValue(0, at(3, 0), Value(4.3)); // gaps of 1, 1.3 and 0.7: no common step
    QVERIFY(makeForecastSheet(f.book, 0, o).error.contains(QStringLiteral("constant step")));
    f.book.setCellValue(0, at(3, 0), Value(4.0));
    o.forecastStart = 2.0;
    o.forecastEnd = 9;
    o.forecastStart = 100.0; // outside the timeline
    QVERIFY(!makeForecastSheet(f.book, 0, o).error.isEmpty());
    // Nothing was added by any refusal.
    QCOMPARE(f.book.sheetCount(), sheets);
    QVERIFY(f.book.charts.isEmpty());
    // Too few points.
    Fixture g(line(2, 1, 1), line(2, 1, 1));
    ForecastSheetOptions few = g.options(2);
    few.forecastEnd = 5;
    QVERIFY(makeForecastSheet(g.book, 0, few).error.contains(QStringLiteral("three")));
}

void CalcForecastSheetTest::defaultsForTheDialog()
{
    Fixture f(line(12, 1, 1), line(12, 10, 10));
    const ForecastDefaults d = forecastDefaults(f.book, 0, {at(0, 0), at(11, 0)}, {at(0, 1), at(11, 1)});
    QVERIFY2(d.error.isEmpty(), qPrintable(d.error));
    QCOMPARE(d.last, 12.0);
    QCOMPARE(d.step, 1.0);
    QVERIFY(!d.monthly);
    QCOMPARE(d.points, 12);
    QCOMPARE(d.end, 15.0); // a quarter of the history on
    QVERIFY(!d.dates);
    QVERIFY(!forecastDefaults(f.book, 0, {at(0, 0), at(11, 0)}, {at(0, 1), at(9, 1)}).error.isEmpty());
}

QTEST_MAIN(CalcForecastSheetTest)
#include "tst_calc_forecast_sheet.moc"
