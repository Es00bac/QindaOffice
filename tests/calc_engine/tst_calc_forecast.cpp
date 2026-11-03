// SPDX-License-Identifier: GPL-3.0-or-later
// M101 (D-117): FORECAST.ETS, FORECAST.ETS.CONFINT, FORECAST.ETS.SEASONALITY
// and FORECAST.ETS.STAT.
//
// Microsoft documents the arguments, the statistics and the error values of
// these functions but not the optimiser or the starting states, and
// LibreOffice's FORECAST.ETS.ADD is another implementation of the same model
// (its smoothing parameters, aggregation and data completion differ in
// detail; it also answers a target date inside the history, which Microsoft
// calls #NUM!). So every expectation here is either
//  - exact: a series the model fits without error is continued exactly
//    whatever the parameters (the values below were also checked against
//    LibreOffice 25.2: 43, 42, 52 for the seasonal series, 27 and 31 for the
//    line - they agree), or
//  - a property of the documented definitions, computed here from the same
//    statistics the functions return (MAE, RMSE, the interval formula), or
//  - one of Microsoft's documented errors.
// Values on noisy data are not pinned: they differ from Excel's in the
// optimiser's last digits (docs/qindacalc.md, "M101 statistics").

#include "eval.h"
#include "functions/forecast_ets.h"
#include "functions/stats_math.h"
#include "parser.h"
#include "workbook.h"

#include <QCoreApplication>
#include <QtTest>

#include <cmath>

using namespace QindaOffice::Calc;

class CalcForecastTest : public QObject {
    Q_OBJECT
private slots:
    void exactSeriesAreContinuedExactly();
    void seasonalSeriesAreContinuedExactly();
    void seasonDetection();
    void timelines();
    void gapsAndDataCompletion();
    void aggregationOfDuplicates();
    void statisticsFollowTheirDefinitions();
    void confidenceIntervalFormula();
    void documentedErrors();
    void targetsLiftAndSpill();
};

namespace {

Value eval(const QString &expr)
{
    static Workbook wb;
    const ParseResult parsed = parseFormula(expr);
    EvalContext ctx{&wb, 0, {}, {}};
    return parsed.root ? evalNode(parsed.root, ctx) : Value(Err::Name);
}

double number(const QString &expr)
{
    const Value v = eval(expr);
    return isNumber(v) ? std::get<double>(v) : std::numeric_limits<double>::quiet_NaN();
}

bool isError(const QString &expr, Err err)
{
    const Value v = eval(expr);
    const bool ok = std::holds_alternative<Err>(v) && std::get<Err>(v) == err;
    if (!ok) {
        qWarning("%s: got %s", qPrintable(expr), qPrintable(toText(v)));
    }
    return ok;
}

// {a;b;c} for a column array constant.
QString column(const QList<double> &values)
{
    QStringList parts;
    for (const double v : values) {
        parts.append(QString::number(v, 'g', 17));
    }
    return QStringLiteral("{") + parts.join(QLatin1Char(';')) + QStringLiteral("}");
}

QString steps(int from, int to)
{
    QList<double> out;
    for (int t = from; t <= to; ++t) {
        out.append(t);
    }
    return column(out);
}

// y(t) = 10 + 2 t + S[t mod 4], S = {3, -1, -4, 2}, t = 1 .. count.
QList<double> seasonal(int count)
{
    static const double s[] = {3, -1, -4, 2};
    QList<double> out;
    for (int t = 1; t <= count; ++t) {
        out.append(10 + 2 * t + s[t % 4]);
    }
    return out;
}

} // namespace

void CalcForecastTest::exactSeriesAreContinuedExactly()
{
    QList<double> line;
    for (int t = 1; t <= 12; ++t) {
        line.append(2 * t + 1);
    }
    const QString v = column(line);
    const QString t = steps(1, 12);
    for (const char *seasonality : {"", ",0", ",1"}) {
        const auto forecast = [&](double target) {
            return number(QStringLiteral("FORECAST.ETS(%1,%2,%3%4)").arg(target).arg(v, t, QString::fromLatin1(seasonality)));
        };
        QVERIFY(std::abs(forecast(13) - 27.0) < 1e-9);
        QVERIFY(std::abs(forecast(15) - 31.0) < 1e-9);
        QVERIFY(std::abs(forecast(14.5) - 30.0) < 1e-9); // between two steps: linear in between
        QVERIFY(std::abs(forecast(40) - 81.0) < 1e-9);
        QVERIFY(std::abs(forecast(12) - 25.0) < 1e-9);   // the last point itself
    }
    // A falling line and a constant.
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(7,%1,%2)").arg(column({10, 8, 6, 4, 2}), steps(1, 5))) + 2.0) < 1e-9);
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(9,%1,%2)").arg(column({5, 5, 5, 5, 5, 5}), steps(1, 6))) - 5.0) < 1e-9);
    // The intervals of an exact fit are zero, and so are the errors.
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.CONFINT(13,%1,%2)").arg(v, t)), 0.0);
    for (int kind = 1; kind <= 7; ++kind) {
        QCOMPARE(number(QStringLiteral("FORECAST.ETS.STAT(%1,%2,%3)").arg(v, t).arg(kind)), 0.0);
    }
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.STAT(%1,%2,8)").arg(v, t)), 1.0);
}

void CalcForecastTest::seasonalSeriesAreContinuedExactly()
{
    const QString v = column(seasonal(16));
    const QString t = steps(1, 16);
    // y(17) = 10 + 34 + S[1] = 43, y(18) = 42, y(19) = 10 + 38 + S[3] = 50, y(20) = 53.
    for (const char *seasonality : {"", ",1", ",4"}) {
        const auto forecast = [&](double target) {
            return number(QStringLiteral("FORECAST.ETS(%1,%2,%3%4)").arg(target).arg(v, t, QString::fromLatin1(seasonality)));
        };
        QVERIFY(std::abs(forecast(17) - 43.0) < 1e-9);
        QVERIFY(std::abs(forecast(18) - 42.0) < 1e-9);
        QVERIFY(std::abs(forecast(19) - 50.0) < 1e-9);
        QVERIFY(std::abs(forecast(20) - 53.0) < 1e-9);
        QVERIFY(std::abs(forecast(20.5) - 52.0) < 1e-9);
        QVERIFY(std::abs(forecast(16) - 45.0) < 1e-9);
    }
    // Declared as having no season, the model cannot follow the pattern.
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(18,%1,%2,0)").arg(v, t)) - 42.0) > 0.5);
    // A year of months, twice, with a trend: y = 100 + 2 t + 10 sin(2 pi t / 12) rounded to nothing,
    // here an explicit pattern: 24 values, period 12.
    QList<double> months;
    for (int m = 1; m <= 36; ++m) {
        months.append(50 + 3 * m + ((m % 12) - 5.5) * ((m % 12) % 2 == 0 ? 2.0 : -1.0));
    }
    const QString mv = column(months);
    const QString mt = steps(1, 36);
    const auto expected = [](int m) { return 50 + 3 * m + ((m % 12) - 5.5) * ((m % 12) % 2 == 0 ? 2.0 : -1.0); };
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(37,%1,%2,12)").arg(mv, mt)) - expected(37)) < 1e-8);
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(48,%1,%2)").arg(mv, mt)) - expected(48)) < 1e-8);
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.SEASONALITY(%1,%2)").arg(mv, mt)), 12.0);
    // Fewer than two seasons cannot start a seasonal fit.
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(17,%1,%2,12)").arg(v, t), Err::Num));
}

void CalcForecastTest::seasonDetection()
{
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.SEASONALITY(%1,%2)").arg(column(seasonal(16)), steps(1, 16))), 4.0);
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.SEASONALITY(%1,%2)").arg(column(seasonal(40)), steps(1, 40))), 4.0);
    // No season: a line, a constant, a short series, a smooth curve.
    QList<double> line;
    for (int t = 1; t <= 20; ++t) {
        line.append(3 * t - 4);
    }
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.SEASONALITY(%1,%2)").arg(column(line), steps(1, 20))), 1.0);
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.SEASONALITY(%1,%2)").arg(column({5, 5, 5, 5, 5, 5, 5, 5}), steps(1, 8))), 1.0);
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.SEASONALITY(%1,%2)").arg(column({1, 5, 2}), steps(1, 3))), 1.0);
    QList<double> curve;
    for (int t = 1; t <= 24; ++t) {
        curve.append(0.3 * t * t);
    }
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.SEASONALITY(%1,%2)").arg(column(curve), steps(1, 24))), 1.0);
    // A season of two (up, down), and a weekly pattern on top of a trend.
    QList<double> sawtooth;
    for (int t = 1; t <= 20; ++t) {
        sawtooth.append(t + (t % 2 == 0 ? 4 : -4));
    }
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.SEASONALITY(%1,%2)").arg(column(sawtooth), steps(1, 20))), 2.0);
    QList<double> weekly;
    for (int t = 1; t <= 42; ++t) {
        weekly.append(100 + t + ((t % 7) == 0 ? 20 : ((t % 7) == 6 ? 12 : (t % 7))));
    }
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.SEASONALITY(%1,%2)").arg(column(weekly), steps(1, 42))), 7.0);
}

void CalcForecastTest::timelines()
{
    const QString v = column(seasonal(16));
    // The timeline need not be sorted.
    QList<double> shuffledValues = seasonal(16);
    QList<double> shuffledTimes;
    for (int t = 1; t <= 16; ++t) {
        shuffledTimes.append(t);
    }
    for (int i = 0; i < 8; ++i) {
        shuffledValues.swapItemsAt(i, 15 - i);
        shuffledTimes.swapItemsAt(i, 15 - i);
    }
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(17,%1,%2)").arg(column(shuffledValues), column(shuffledTimes))) - 43.0) < 1e-9);
    // Any constant step: every 7th day (a weekly series) and half-steps.
    QList<double> weekly;
    QList<double> half;
    for (int t = 0; t < 16; ++t) {
        weekly.append(45000 + 7 * t);
        half.append(0.5 * (t + 1));
    }
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(%1,%2,%3)").arg(45000 + 7 * 16).arg(v, column(weekly))) - 43.0) < 1e-9);
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(8.5,%1,%2)").arg(v, column(half))) - 43.0) < 1e-9);
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.STAT(%1,%2,8)").arg(v, column(weekly))), 7.0);
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.STAT(%1,%2,8)").arg(v, column(half))), 0.5);
    // Monthly dates (first of the month): days apart differ, months do not.
    const QString monthDates = QStringLiteral("{43831;43862;43891;43922;43952;43983}"); // 2020-01-01 ... 2020-06-01
    const QString monthValues = column({3, 5, 7, 9, 11, 13});
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(44013,%1,%2,0)").arg(monthValues, monthDates)) - 15.0) < 1e-9); // 2020-07-01
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(44136,%1,%2,0)").arg(monthValues, monthDates)) - 23.0) < 1e-9); // 2020-11-01
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.STAT(%1,%2,8)").arg(monthValues, monthDates)), 1.0);
    // Month ends, quarters and years.
    const QString monthEnds = QStringLiteral("{43861;43890;43921;43951;43982;44012}"); // 2020-01-31 ... 2020-06-30
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(44043,%1,%2,0)").arg(monthValues, monthEnds)) - 15.0) < 1e-9);  // 2020-07-31
    const QString quarters = QStringLiteral("{43831;43922;44013;44105;44197;44287}"); // 2020-01-01, 04-01, 07-01, 10-01, 2021-01-01, 04-01
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(44378,%1,%2,0)").arg(monthValues, quarters)) - 15.0) < 1e-9);  // 2021-07-01
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.STAT(%1,%2,8)").arg(monthValues, quarters)), 3.0);
    const QString years = QStringLiteral("{43831;44197;44562;44927;45292;45658}"); // 2020-01-01 ... 2025-01-01
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(46023,%1,%2,0)").arg(monthValues, years)) - 15.0) < 1e-9);    // 2026-01-01
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.STAT(%1,%2,8)").arg(monthValues, years)), 12.0);
    // No constant step: a gap of 3 where the step is 2.
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(20,%1,{2;4;6;9;11})").arg(column({1, 2, 3, 4, 5})), Err::Num));
    QVERIFY(isError(QStringLiteral("FORECAST.ETS.SEASONALITY(%1,{1;2;3;4.2;5;6;7;8})").arg(column({1, 2, 3, 4, 5, 6, 7, 8})), Err::Num));
}

// Missing points: gaps in the timeline and blank values are filled by
// interpolation (data_completion 1, the default) or by zeros (0).
void CalcForecastTest::gapsAndDataCompletion()
{
    // y = 2 t + 1 with t = 5 missing from the timeline.
    const QString gapValues = column({3, 5, 7, 9, 13, 15, 17, 19});
    const QString gapTimes = column({1, 2, 3, 4, 6, 7, 8, 9});
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(10,%1,%2,0)").arg(gapValues, gapTimes)) - 21.0) < 1e-9);
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(10,%1,%2,0,1)").arg(gapValues, gapTimes)) - 21.0) < 1e-9);
    // Completed by zeros it is the series with a 0 at t = 5, whatever that does to the forecast.
    const QString zeroFilled = column({3, 5, 7, 9, 0, 13, 15, 17, 19});
    const double withZero = number(QStringLiteral("FORECAST.ETS(10,%1,%2,0)").arg(zeroFilled, steps(1, 9)));
    QVERIFY(std::abs(number(QStringLiteral("FORECAST.ETS(10,%1,%2,0,0)").arg(gapValues, gapTimes)) - withZero) < 1e-9);
    QVERIFY(std::abs(withZero - 21.0) > 0.1);
    // A blank value is a missing point too, the same as a gap in the timeline.
    Workbook wb;
    wb.addSheet(QStringLiteral("S"));
    const double ys[] = {3, 5, 7, 9, 0, 13, 15, 17, 19};
    for (int i = 0; i < 9; ++i) {
        wb.setCellValue(0, {i, 0}, double(i + 1));
        if (i != 4) {
            wb.setCellValue(0, {i, 1}, ys[i]);
        }
    }
    EvalContext ctx{&wb, 0, {}, {}};
    const auto run = [&wb, &ctx](const char *text) { return evalNode(parseFormula(QString::fromLatin1(text)).root, ctx); };
    QVERIFY(std::abs(std::get<double>(run("FORECAST.ETS(10,B1:B9,A1:A9,0)")) - 21.0) < 1e-9);
    QVERIFY(std::abs(std::get<double>(run("FORECAST.ETS(10,B1:B9,A1:A9,0,0)")) - withZero) < 1e-9);
    // Text in the values is #VALUE!, an unusable data_completion #NUM!.
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(10,{3;5;\"x\";9;11;13},%1,0)").arg(steps(1, 6)), Err::Value));
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(10,%1,%2,0,2)").arg(gapValues, gapTimes), Err::Num));
}

// Several values at one time stamp are aggregated: 1 AVERAGE, 2 COUNT, 3 COUNTA,
// 4 MAX, 5 MEDIAN, 6 MIN, 7 SUM. Each case is built so that the aggregate is
// a straight line and the forecast continues it exactly.
void CalcForecastTest::aggregationOfDuplicates()
{
    const auto forecast = [](const QList<double> &values, const QList<double> &times, double target, int aggregation) {
        return number(QStringLiteral("FORECAST.ETS(%1,%2,%3,0,1,%4)").arg(target).arg(column(values), column(times)).arg(aggregation));
    };
    // t = 2 holds two values; the others one. The line is 3, 5, 7, 9, 11.
    QVERIFY(std::abs(forecast({3, 4, 6, 7, 9, 11}, {1, 2, 2, 3, 4, 5}, 6, 1) - 13.0) < 1e-9); // AVERAGE of 4, 6
    QVERIFY(std::abs(forecast({3, 2, 3, 7, 9, 11}, {1, 2, 2, 3, 4, 5}, 6, 7) - 13.0) < 1e-9); // SUM of 2, 3
    QVERIFY(std::abs(forecast({3, 5, 1, 7, 9, 11}, {1, 2, 2, 3, 4, 5}, 6, 4) - 13.0) < 1e-9); // MAX of 5, 1
    QVERIFY(std::abs(forecast({3, 5, 9, 7, 9, 11}, {1, 2, 2, 3, 4, 5}, 6, 6) - 13.0) < 1e-9); // MIN of 5, 9
    QVERIFY(std::abs(forecast({3, 5, 1, 9, 7, 9, 11}, {1, 2, 2, 2, 3, 4, 5}, 6, 5) - 13.0) < 1e-9); // MEDIAN of 5, 1, 9
    // COUNT and COUNTA: 1, 2, 3, 4 values at t = 1 .. 4 count as the series 1, 2, 3, 4.
    const QList<double> counted{9, 9, 9, 9, 9, 9, 9, 9, 9, 9};
    const QList<double> times{1, 2, 2, 3, 3, 3, 4, 4, 4, 4};
    QVERIFY(std::abs(forecast(counted, times, 5, 2) - 5.0) < 1e-9);
    QVERIFY(std::abs(forecast(counted, times, 5, 3) - 5.0) < 1e-9);
    // The default is AVERAGE; a value outside 1 .. 7 is #NUM!.
    QCOMPARE(forecast({3, 4, 6, 7, 9, 11}, {1, 2, 2, 3, 4, 5}, 6, 1), number(QStringLiteral("FORECAST.ETS(6,%1,%2,0)").arg(column({3, 4, 6, 7, 9, 11}), column({1, 2, 2, 3, 4, 5}))));
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(6,%1,%2,0,1,8)").arg(column({3, 4, 6, 7, 9, 11}), column({1, 2, 2, 3, 4, 5})), Err::Num));
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(6,%1,%2,0,1,0)").arg(column({3, 4, 6, 7, 9, 11}), column({1, 2, 2, 3, 4, 5})), Err::Num));
}

// The statistics are defined on the one-step forecasts of the series: MAE and
// RMSE of the errors, SMAPE their mean symmetric percentage, MASE the MAE over
// the mean error of repeating the value a step (or a season) back.
void CalcForecastTest::statisticsFollowTheirDefinitions()
{
    const QList<double> values{12, 15, 11, 18, 14, 19, 16, 22, 17, 24, 21, 26, 20, 27, 25, 31};
    QVector<double> y(values.begin(), values.end());
    const Stats::EtsModel model = Stats::fitEtsModel(y, 0);
    QCOMPARE(model.fitted.size(), y.size());
    double absolute = 0.0;
    double squares = 0.0;
    double symmetric = 0.0;
    double naive = 0.0;
    for (qsizetype t = 0; t < y.size(); ++t) {
        const double error = y.at(t) - model.fitted.at(t);
        absolute += std::abs(error);
        squares += error * error;
        symmetric += 2.0 * std::abs(error) / (std::abs(y.at(t)) + std::abs(model.fitted.at(t)));
        naive += t > 0 ? std::abs(y.at(t) - y.at(t - 1)) : 0.0;
    }
    const double n = double(y.size());
    QVERIFY(std::abs(model.mae - absolute / n) < 1e-12);
    QVERIFY(std::abs(model.rmse - std::sqrt(squares / n)) < 1e-12);
    QVERIFY(std::abs(model.smape - symmetric / n) < 1e-12);
    QVERIFY(std::abs(model.mase - (absolute / n) / (naive / (n - 1.0))) < 1e-12);
    QVERIFY(model.alpha >= 0.0 && model.alpha <= 1.0 && model.beta >= 0.0 && model.beta <= 1.0);
    // The functions return the same numbers, in Microsoft's order.
    const QString v = column(values);
    const QString t = steps(1, 16);
    const double stats[] = {model.alpha, model.beta, model.gamma, model.mase, model.smape, model.mae, model.rmse, 1.0};
    for (int kind = 1; kind <= 8; ++kind) {
        QVERIFY2(std::abs(number(QStringLiteral("FORECAST.ETS.STAT(%1,%2,%3,0)").arg(v, t).arg(kind)) - stats[kind - 1]) < 1e-12,
                 qPrintable(QString::number(kind)));
    }
    // The fit is no worse than a straight line and than repeating the previous value.
    double lineSquares = 0.0;
    double sumT = 0.0;
    double sumY = 0.0;
    double sumTT = 0.0;
    double sumTY = 0.0;
    for (qsizetype i = 0; i < y.size(); ++i) {
        sumT += double(i);
        sumY += y.at(i);
        sumTT += double(i * i);
        sumTY += double(i) * y.at(i);
    }
    const double slope = (n * sumTY - sumT * sumY) / (n * sumTT - sumT * sumT);
    const double intercept = (sumY - slope * sumT) / n;
    for (qsizetype i = 0; i < y.size(); ++i) {
        lineSquares += std::pow(y.at(i) - (intercept + slope * double(i)), 2);
    }
    QVERIFY(model.rmse <= std::sqrt(lineSquares / n) + 1e-9);
    // Invalid statistic types, and the seasonal statistics on a seasonal series.
    QVERIFY(isError(QStringLiteral("FORECAST.ETS.STAT(%1,%2,0)").arg(v, t), Err::Num));
    QVERIFY(isError(QStringLiteral("FORECAST.ETS.STAT(%1,%2,9)").arg(v, t), Err::Num));
    QVERIFY(isError(QStringLiteral("FORECAST.ETS.STAT(%1,%2,1.5)").arg(v, t), Err::Num));
    const QList<double> twentyFour = seasonal(24);
    const Stats::EtsModel seasonalModel = Stats::fitEtsModel(QVector<double>(twentyFour.begin(), twentyFour.end()), 4);
    QCOMPARE(seasonalModel.period, 4);
    QVERIFY(seasonalModel.rmse < 1e-9);
    QVERIFY(seasonalModel.mase < 1e-9);
}

// The interval half-width is z * RMSE * sqrt(1 + sum of c_j^2) for the steps
// j before the target, with c_j = alpha + j alpha beta (+ (1 - alpha) gamma at a
// whole season) - the one-step standard deviation, growing as the level and
// the trend are updated.
void CalcForecastTest::confidenceIntervalFormula()
{
    const QList<double> values{0, 1.2, 0.5, 2.8, 4.4, 3.9, 6.1, 5.2, 8.0, 9.5, 8.7, 11.2, 12.9, 12.1, 14.8};
    const QString v = column(values);
    const QString t = steps(1, 15);
    const auto statistic = [&](int kind) { return number(QStringLiteral("FORECAST.ETS.STAT(%1,%2,%3,0)").arg(v, t).arg(kind)); };
    const double alpha = statistic(1);
    const double beta = statistic(2);
    const double rmse = statistic(7);
    QVERIFY(rmse > 0.0);
    for (int ahead = 1; ahead <= 6; ++ahead) {
        double factor = 1.0;
        for (int j = 1; j < ahead; ++j) {
            const double c = alpha + j * alpha * beta;
            factor += c * c;
        }
        const double z = StatsMath::normalQuantile(0.975);
        const double got = number(QStringLiteral("FORECAST.ETS.CONFINT(%1,%2,%3,0.95,0)").arg(15 + ahead).arg(v, t));
        QVERIFY2(std::abs(got - z * rmse * std::sqrt(factor)) < 1e-9 * got + 1e-12, qPrintable(QString::number(ahead)));
    }
    // The default level is 95 %; a lower level gives a narrower interval; 0 and 1 are #NUM!.
    QCOMPARE(number(QStringLiteral("FORECAST.ETS.CONFINT(16,%1,%2,0.95,0)").arg(v, t)), number(QStringLiteral("FORECAST.ETS.CONFINT(16,%1,%2,,0)").arg(v, t)));
    const double wide = number(QStringLiteral("FORECAST.ETS.CONFINT(16,%1,%2,0.99,0)").arg(v, t));
    const double narrow = number(QStringLiteral("FORECAST.ETS.CONFINT(16,%1,%2,0.80,0)").arg(v, t));
    QVERIFY(narrow < number(QStringLiteral("FORECAST.ETS.CONFINT(16,%1,%2,0.95,0)").arg(v, t)));
    QVERIFY(number(QStringLiteral("FORECAST.ETS.CONFINT(16,%1,%2,0.95,0)").arg(v, t)) < wide);
    QVERIFY(std::abs(wide / narrow - StatsMath::normalQuantile(0.995) / StatsMath::normalQuantile(0.9)) < 1e-9);
    QVERIFY(isError(QStringLiteral("FORECAST.ETS.CONFINT(16,%1,%2,0)").arg(v, t), Err::Num));
    QVERIFY(isError(QStringLiteral("FORECAST.ETS.CONFINT(16,%1,%2,1)").arg(v, t), Err::Num));
    QVERIFY(isError(QStringLiteral("FORECAST.ETS.CONFINT(16,%1,%2,1.5)").arg(v, t), Err::Num));
    // The interval needs a target after the end, like the forecast.
    QVERIFY(isError(QStringLiteral("FORECAST.ETS.CONFINT(14,%1,%2)").arg(v, t), Err::Num));
}

// Microsoft's list of errors.
void CalcForecastTest::documentedErrors()
{
    const QString v = column({3, 5, 7, 9, 11, 13, 15, 17});
    const QString t = steps(1, 8);
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(10,%1,%2)").arg(v, steps(1, 7)), Err::NA));          // sizes differ
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(4,%1,%2)").arg(v, t), Err::Num));                    // before the end of the timeline
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(\"later\",%1,%2)").arg(v, t), Err::Value));          // not a number
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(10,%1,{1;2;3;4;\"x\";6;7;8})").arg(v), Err::Value)); // the timeline holds text
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(10,%1,%2,2.5)").arg(v, t), Err::Num));               // seasonality: a whole number
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(10,%1,%2,-1)").arg(v, t), Err::Num));
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(10,%1,%2,8761)").arg(v, t), Err::Num));              // more than 8760
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(10,%1,%2,0,5)").arg(v, t), Err::Num));               // data_completion: 0 or 1
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(10,{3;5},{1;2})"), Err::Value));                    // too few points
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(10,%1,%2,6)").arg(v, t), Err::Num));                 // fewer than two seasons of 6
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(1/0,%1,%2)").arg(v, t), Err::Div0));                 // an error argument is the answer
    QVERIFY(isError(QStringLiteral("FORECAST.ETS.SEASONALITY(%1,%2)").arg(v, steps(1, 7)), Err::NA));
    QVERIFY(isError(QStringLiteral("FORECAST.ETS.SEASONALITY(%1,%2,3)").arg(v, t), Err::Num));
    QVERIFY(isError(QStringLiteral("FORECAST.ETS.STAT(%1,%2,1,2.5)").arg(v, t), Err::Num));
    // Argument counts.
    QVERIFY(isError(QStringLiteral("FORECAST.ETS(10,%1)").arg(v), Err::Value));
    QVERIFY(isError(QStringLiteral("FORECAST.ETS.SEASONALITY(%1)").arg(v), Err::Value));
}

// A range of target dates lifts the call: one forecast per date, spilled.
void CalcForecastTest::targetsLiftAndSpill()
{
    Workbook wb;
    wb.addSheet(QStringLiteral("S"));
    for (int i = 0; i < 12; ++i) {
        wb.setCellValue(0, {i, 0}, double(i + 1));
        wb.setCellValue(0, {i, 1}, double(2 * (i + 1) + 1));
    }
    for (int i = 0; i < 3; ++i) {
        wb.setCellValue(0, {i, 3}, double(13 + i));
    }
    QVERIFY(wb.setCellInput(0, {0, 4}, QStringLiteral("=FORECAST.ETS(D1:D3,B1:B12,A1:A12,0)")));
    QVERIFY(std::abs(std::get<double>(wb.cellValue(0, 0, 4)) - 27.0) < 1e-9);
    QVERIFY(std::abs(std::get<double>(wb.cellValue(0, 1, 4)) - 29.0) < 1e-9);
    QVERIFY(std::abs(std::get<double>(wb.cellValue(0, 2, 4)) - 31.0) < 1e-9);
    QVERIFY(isBlank(wb.cellValue(0, 3, 4)));
    // The forecasts follow the data: change the last value and the line bends.
    QVERIFY(wb.setCellInput(0, {11, 1}, QStringLiteral("40")));
    QVERIFY(std::get<double>(wb.cellValue(0, 0, 4)) > 27.5);
    QVERIFY(wb.setCellInput(0, {0, 6}, QStringLiteral("=FORECAST.ETS.SEASONALITY(B1:B12,A1:A12)")));
    QCOMPARE(wb.cellValue(0, 0, 6), Value(1.0));
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication app(argc, argv);
    CalcForecastTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_forecast.moc"
