// SPDX-License-Identifier: GPL-3.0-or-later
// M104 (D-121): the calculation settings of Formulas ▸ Calculation Options
// and File ▸ Options (calc_settings.h, calc_iterate.cpp). Manual mode — an
// edit calculates the formula it wrote and leaves what reads it stale until
// Calculate Now (F9) or Calculate Sheet (Shift+F9), and going back to
// automatic calculates it; Automatic Except for Data Tables leaves the tables;
// iterative calculation — a self-referencing interest calculation converging
// as Excel's does, the iteration count and Maximum Change as the limits, a
// counter stepping by the iteration count, the circular cells listed, and the
// cycle error while it is off; and precision as displayed.

#include "data_table.h"
#include "workbook.h"

#include <QtTest>

#include <cmath>

using namespace QindaOffice::Calc;

namespace {

CellAddr at(const char *a1)
{
    const QString text = QString::fromLatin1(a1);
    return {text.mid(1).toInt() - 1, text.at(0).unicode() - 'A'};
}

void put(Workbook &wb, const char *a1, const QString &input, qint32 sheet = 0)
{
    QVERIFY(wb.setCellInput(sheet, at(a1), input));
}

double number(const Workbook &wb, const char *a1, qint32 sheet = 0)
{
    return toNumber(wb.cellValue(sheet, at(a1).row, at(a1).col)).value_or(std::nan(""));
}

Workbook twoSheets()
{
    Workbook wb;
    wb.addSheet(QStringLiteral("Sheet1"));
    wb.addSheet(QStringLiteral("Sheet2"));
    return wb;
}

CalcSettings manual()
{
    CalcSettings settings;
    settings.mode = CalcSettings::Mode::Manual;
    return settings;
}

CalcSettings iterative(int count = 100, double delta = 0.001)
{
    CalcSettings settings;
    settings.iterate = true;
    settings.iterateCount = count;
    settings.iterateDelta = delta;
    return settings;
}

} // namespace

class CalcModesTest : public QObject {
    Q_OBJECT

private slots:
    void manualModeLeavesDependentsStaleUntilCalculateNow()
    {
        Workbook wb = twoSheets();
        put(wb, "A1", QStringLiteral("1"));
        put(wb, "B1", QStringLiteral("=A1*2"));
        put(wb, "C1", QStringLiteral("=B1+1"));
        QVERIFY(!wb.needsCalculation());
        wb.setCalcSettings(manual());
        put(wb, "A1", QStringLiteral("5"));
        QCOMPARE(number(wb, "A1"), 5.0);
        QCOMPARE(number(wb, "B1"), 2.0); // stale
        QCOMPARE(number(wb, "C1"), 3.0);
        QVERIFY(wb.needsCalculation());
        // A formula typed now is calculated at once; what reads it waits.
        put(wb, "D1", QStringLiteral("=A1+100"));
        QCOMPARE(number(wb, "D1"), 105.0);
        put(wb, "E1", QStringLiteral("=D1*2"));
        QCOMPARE(number(wb, "E1"), 210.0);
        put(wb, "A1", QStringLiteral("6"));
        QCOMPARE(number(wb, "D1"), 105.0);
        wb.calculateNow();
        QCOMPARE(number(wb, "B1"), 12.0);
        QCOMPARE(number(wb, "C1"), 13.0);
        QCOMPARE(number(wb, "D1"), 106.0);
        QCOMPARE(number(wb, "E1"), 212.0);
        QVERIFY(!wb.needsCalculation());
        QCOMPARE(wb.calcSettings().mode, CalcSettings::Mode::Manual);
    }

    void calculateSheetWorksOutOnlyTheActiveSheet()
    {
        Workbook wb = twoSheets();
        put(wb, "A1", QStringLiteral("1"));
        put(wb, "B1", QStringLiteral("=A1*2"));
        put(wb, "A1", QStringLiteral("=Sheet1!B1+1"), 1);
        wb.setCalcSettings(manual());
        put(wb, "A1", QStringLiteral("10"));
        QCOMPARE(number(wb, "B1"), 2.0);
        wb.calculateSheet(0);
        QCOMPARE(number(wb, "B1"), 20.0);
        QCOMPARE(number(wb, "A1", 1), 3.0); // the other sheet still waits
        QVERIFY(wb.needsCalculation());
        wb.calculateSheet(1);
        QCOMPARE(number(wb, "A1", 1), 21.0);
        QVERIFY(!wb.needsCalculation());
    }

    void goingBackToAutomaticCalculatesWhatIsStale()
    {
        Workbook wb = twoSheets();
        put(wb, "A1", QStringLiteral("1"));
        put(wb, "B1", QStringLiteral("=A1+1"));
        wb.setCalcSettings(manual());
        put(wb, "A1", QStringLiteral("9"));
        QCOMPARE(number(wb, "B1"), 2.0);
        wb.setCalcSettings(CalcSettings{});
        QCOMPARE(number(wb, "B1"), 10.0);
        QVERIFY(!wb.needsCalculation());
        put(wb, "A1", QStringLiteral("1"));
        QCOMPARE(number(wb, "B1"), 2.0); // automatic again
    }

    void automaticExceptTablesLeavesTheTablesForCalculateNow()
    {
        Workbook wb = twoSheets();
        put(wb, "A1", QStringLiteral("2"));
        put(wb, "B3", QStringLiteral("=A1*10"));
        for (int i = 0; i < 3; ++i) {
            QVERIFY(wb.setCellInput(0, {3 + i, 0}, QString::number(i + 1)));
        }
        const std::optional<DataTableSpec> spec = makeDataTable({at("A3"), at("B6")}, CellAddr{}, at("A1"));
        QVERIFY(spec.has_value());
        wb.sheetAt(0).setDataTables({*spec});
        wb.recalcAll();
        QCOMPARE(number(wb, "B4"), 10.0);
        CalcSettings settings;
        settings.mode = CalcSettings::Mode::AutomaticExceptTables;
        wb.setCalcSettings(settings);
        put(wb, "A4", QStringLiteral("7")); // an input value of the table
        QCOMPARE(number(wb, "B3"), 20.0);   // ordinary formulas stay automatic
        QCOMPARE(number(wb, "B4"), 10.0);   // the table waits
        QVERIFY(wb.needsCalculation());
        wb.calculateNow();
        QCOMPARE(number(wb, "B4"), 70.0);
        QVERIFY(!wb.needsCalculation());
    }

    void withIterationOffACycleIsAnErrorAndIsListed()
    {
        Workbook wb = twoSheets();
        put(wb, "A1", QStringLiteral("=A1+1"));
        QCOMPARE(wb.cellValue(0, 0, 0), Value(Err::Circular));
        QCOMPARE(wb.circularReferences().size(), 1);
        QCOMPARE(wb.circularReferences().first(), QList<CellKey>{CellKey(0, 0, 0)});
        // A longer loop, and a cell that only reads it: the loop is listed, the reader is not.
        put(wb, "A1", QStringLiteral("5"));
        QVERIFY(wb.circularReferences().isEmpty());
        QCOMPARE(number(wb, "A1"), 5.0);
        put(wb, "C1", QStringLiteral("=D1+1"));
        put(wb, "D1", QStringLiteral("=E1*2"));
        put(wb, "E1", QStringLiteral("=C1"));
        put(wb, "F1", QStringLiteral("=C1+1"));
        QCOMPARE(wb.cellValue(0, 0, 2), Value(Err::Circular));
        QCOMPARE(wb.cellValue(0, 0, 5), Value(Err::Circular));
        const QList<QList<CellKey>> cycles = wb.circularReferences();
        QCOMPARE(cycles.size(), 1);
        QCOMPARE(cycles.first(), (QList<CellKey>{CellKey(0, 0, 2), CellKey(0, 0, 3), CellKey(0, 0, 4)}));
        // Breaking the loop clears it and the reader recovers.
        put(wb, "E1", QStringLiteral("3"));
        QVERIFY(wb.circularReferences().isEmpty());
        QCOMPARE(number(wb, "C1"), 7.0);
        QCOMPARE(number(wb, "F1"), 8.0);
    }

    void aSelfReferencingInterestCalculationConvergesLikeExcels()
    {
        // Interest on the total that includes the interest: total = principal + rate * total.
        Workbook wb = twoSheets();
        put(wb, "B1", QStringLiteral("1000"));
        put(wb, "B2", QStringLiteral("0.1"));
        wb.setCalcSettings(iterative());
        put(wb, "B3", QStringLiteral("=B4*B2"));
        put(wb, "B4", QStringLiteral("=B1+B3"));
        put(wb, "C1", QStringLiteral("=B4*2"));
        const double total = 1000.0 / 0.9;
        QVERIFY2(qAbs(number(wb, "B4") - total) < 0.002, qPrintable(QString::number(number(wb, "B4"), 'f', 6)));
        QVERIFY2(qAbs(number(wb, "B3") - (total - 1000.0)) < 0.002, qPrintable(QString::number(number(wb, "B3"), 'f', 6)));
        QVERIFY(qAbs(number(wb, "C1") - 2 * number(wb, "B4")) < 1e-9); // a reader sees the settled value
        QCOMPARE(wb.circularReferences().size(), 1);
        QCOMPARE(wb.circularReferences().first().size(), 2);
        // Maximum Change is the limit: a tighter one converges further.
        CalcSettings tight = iterative(100, 1e-10);
        wb.setCalcSettings(tight);
        put(wb, "B1", QStringLiteral("1000")); // an edit calculates the loop again
        QVERIFY(qAbs(number(wb, "B4") - total) < 1e-8);
        // Maximum Iterations is the other: three sweeps stop well short.
        wb.setCalcSettings(iterative(3, 1e-10));
        put(wb, "B1", QStringLiteral("2000"));
        const double after = number(wb, "B4");
        QVERIFY2(qAbs(after - 2000.0 / 0.9) > 0.1, qPrintable(QString::number(after, 'f', 6)));
        QVERIFY(after > 2000.0);
    }

    void aSelfConvergingCellStopsAtMaximumChange()
    {
        Workbook wb = twoSheets();
        wb.setCalcSettings(iterative(100, 0.001));
        put(wb, "A1", QStringLiteral("=A1/2+10")); // fixed point 20, halving the distance each sweep
        QVERIFY2(qAbs(number(wb, "A1") - 20.0) < 0.002, qPrintable(QString::number(number(wb, "A1"), 'f', 6)));
        QVERIFY(number(wb, "A1") < 20.0);
        // With a coarse Maximum Change it stops earlier (10, 15, 17.5, 18.75, 19.375), further from the fixed point.
        wb.setCalcSettings(iterative(100, 1.0));
        put(wb, "B1", QStringLiteral("=B1/2+10"));
        QCOMPARE(number(wb, "B1"), 19.375);
    }

    void aCounterStepsByTheIterationCountEachCalculation()
    {
        Workbook wb = twoSheets();
        wb.setCalcSettings(iterative(100, 0.001));
        put(wb, "A1", QStringLiteral("=A1+1"));
        QCOMPARE(number(wb, "A1"), 100.0);
        put(wb, "C5", QStringLiteral("1")); // any edit calculates the circular cell again
        QCOMPARE(number(wb, "A1"), 200.0);
        wb.setCalcSettings(iterative(1, 0.001));
        put(wb, "C5", QStringLiteral("2"));
        QCOMPARE(number(wb, "A1"), 201.0);
        wb.setCalcSettings(CalcSettings{});
        put(wb, "A1", QStringLiteral("=A1+1")); // retype: iteration is off again
        QCOMPARE(wb.cellValue(0, 0, 0), Value(Err::Circular));
    }

    void precisionAsDisplayedKeepsNumbersAsTheirFormatShowsThem()
    {
        Workbook wb = twoSheets();
        CellStyle twoDecimals;
        twoDecimals.numberFormat = QStringLiteral("0.00");
        CellStyle onePercent;
        onePercent.numberFormat = QStringLiteral("0.0%");
        CellStyle whole;
        whole.numberFormat = QStringLiteral("#,##0");
        const qint32 two = wb.addStyle(twoDecimals);
        const qint32 pct = wb.addStyle(onePercent);
        const qint32 big = wb.addStyle(whole);
        Sheet &sheet = wb.sheetAt(0);
        put(wb, "A1", QStringLiteral("1.005"));
        put(wb, "A2", QStringLiteral("0.12345"));
        put(wb, "A3", QStringLiteral("1234.5"));
        put(wb, "A4", QStringLiteral("2.5"));
        sheet.setStyleIdAt(at("A1"), two);
        sheet.setStyleIdAt(at("A2"), pct);
        sheet.setStyleIdAt(at("A3"), big);
        put(wb, "B1", QStringLiteral("=A1*3"));
        sheet.setStyleIdAt(at("B1"), two);
        put(wb, "B4", QStringLiteral("=A4/3"));
        sheet.setStyleIdAt(at("B4"), two);
        QCOMPARE(number(wb, "B1"), 1.005 * 3); // full precision before
        QCOMPARE(wb.setPrecisionAsDisplayed(true), qsizetype(3)); // A1, A2, A3 changed; A4 is General
        QVERIFY(!wb.calcSettings().fullPrecision);
        QCOMPARE(number(wb, "A1"), 1.01);
        QCOMPARE(number(wb, "A2"), 0.123);
        QCOMPARE(number(wb, "A3"), 1235.0);
        QCOMPARE(number(wb, "B1"), 3.03);  // 1.01 * 3 shown to two decimals
        QCOMPARE(number(wb, "B4"), 0.83);  // 2.5 / 3 = 0.8333…
        // What is typed afterwards is kept the same way, and a formula follows.
        put(wb, "A1", QStringLiteral("2.345"));
        QCOMPARE(number(wb, "A1"), 2.35);
        QCOMPARE(number(wb, "B1"), 7.05);
        // Switching it off restores full precision for new results; rounded values stay rounded.
        QCOMPARE(wb.setPrecisionAsDisplayed(false), qsizetype(0));
        QVERIFY(wb.calcSettings().fullPrecision);
        put(wb, "A1", QStringLiteral("2.345"));
        QCOMPARE(number(wb, "A1"), 2.345);
    }
};

QTEST_APPLESS_MAIN(CalcModesTest)
#include "tst_calc_calcmodes.moc"
