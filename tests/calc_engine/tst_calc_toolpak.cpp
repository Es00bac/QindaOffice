// SPDX-License-Identifier: GPL-3.0-or-later
// M108 (D-125): the Analysis ToolPak. Each tool is checked against a result
// worked by hand or published, and against the worksheet function that
// computes the same quantity (those are LibreOffice-oracle tested, M101):
//  - Anova: hand-worked sums of squares (three groups of six: SSB 84, SSW 68;
//    a 3x3 table: SSR 14, SSC 38, SSE 10; a 2x2x2 design: SSA 8, SSB 50,
//    SSAB 2, SSE 8); F critical from the F tables (3.6823 for 2 and 15 df).
//  - Correlation: Anscombe's quartet I, r = 0.8164205 (Anscombe 1973).
//  - Student's sleep data (R's `sleep`): paired t = -4.0621, df 9, p =
//    0.002833; pooled t = -1.8608, df 18, p = 0.07919; Welch t = -1.8608,
//    df 17.776, p = 0.07939; F = 0.79834, two-sided p = 0.7427.
//  - Regression: the Wikipedia women's height and mass example (slope
//    61.272, intercept -39.062); R² 0.98920 and the standard errors 1.77592
//    and 2.93800 worked from Sxx, Sxy and Syy.
//  - Fourier: the DFT of 1, 2, 3, 4 is 10, -2+2i, -2, -2-2i.
// and the layout of every table, label for label.
// Part one: Anova, Correlation, Covariance, Descriptive Statistics, smoothing
// and moving averages. tst_calc_toolpak_tables.cpp has the tests, regression,
// histogram, rank, sampling, random numbers and Fourier analysis.

#include "toolpak_test_support.h"

using namespace ToolPakTest;

class CalcToolPakTest : public QObject {
    Q_OBJECT
private slots:
    void anovaSingleFactor();
    void anovaTwoFactorWithoutReplication();
    void anovaTwoFactorWithReplication();
    void correlationAndCovariance();
    void descriptiveStatistics();
    void exponentialSmoothingAndMovingAverage();
};

void CalcToolPakTest::anovaSingleFactor()
{
    // Groups A = 6 8 4 5 3 4, B = 8 12 9 11 6 8, C = 13 9 11 8 7 12: means 5, 9, 10; grand mean 8.
    Data d({list({6, 8, 4, 5, 3, 4}), list({8, 12, 9, 11, 6, 8}), list({13, 9, 11, 8, 7, 12})});
    Params p;
    p.input = {at(0, 0), at(5, 2)};
    const Output out = run(Tool::AnovaSingleFactor, d.book, 0, p);
    QVERIFY2(out.error.isEmpty(), qPrintable(out.error));
    QCOMPARE(label(out, 0, 0), QStringLiteral("Anova: Single Factor"));
    QCOMPARE(label(out, 2, 0), QStringLiteral("SUMMARY"));
    QCOMPARE(label(out, 3, 0), QStringLiteral("Groups"));
    QCOMPARE(label(out, 3, 4), QStringLiteral("Variance"));
    QCOMPARE(label(out, 4, 0), QStringLiteral("Column 1"));
    QCOMPARE(cell(out, 4, 1), 6.0);
    QCOMPARE(cell(out, 4, 2), 30.0);
    QCOMPARE(cell(out, 4, 3), 5.0);
    QVERIFY(near(cell(out, 4, 4), 3.2)); // 16 / 5
    QCOMPARE(cell(out, 5, 3), 9.0);
    QCOMPARE(cell(out, 6, 3), 10.0);
    QCOMPARE(label(out, 8, 0), QStringLiteral("ANOVA"));
    QCOMPARE(label(out, 9, 0), QStringLiteral("Source of Variation"));
    QCOMPARE(label(out, 9, 6), QStringLiteral("F crit"));
    QCOMPARE(label(out, 10, 0), QStringLiteral("Between Groups"));
    QCOMPARE(cell(out, 10, 1), 84.0);
    QCOMPARE(cell(out, 10, 2), 2.0);
    QCOMPARE(cell(out, 10, 3), 42.0);
    QVERIFY(near(cell(out, 10, 4), 42.0 / (68.0 / 15.0)));
    QVERIFY(near(cell(out, 10, 5), d.formula(QStringLiteral("F.DIST.RT(%1,2,15)").arg(42.0 / (68.0 / 15.0), 0, 'g', 17)), 1e-8));
    QVERIFY(near(cell(out, 10, 6), 3.68232, 1e-5)); // F(0.05; 2, 15), the F table
    QCOMPARE(label(out, 11, 0), QStringLiteral("Within Groups"));
    QCOMPARE(cell(out, 11, 1), 68.0);
    QCOMPARE(cell(out, 11, 2), 15.0);
    QVERIFY(out.grid.at(12).isEmpty());
    QCOMPARE(label(out, 13, 0), QStringLiteral("Total"));
    QCOMPARE(cell(out, 13, 1), 152.0);
    QCOMPARE(cell(out, 13, 2), 17.0);
    // By rows, with labels in the first column, and alpha 0.01.
    Data rows({list({0, 0}), list({6, 8}), list({4, 5}), list({3, 4}), list({1, 2})});
    rows.book.setCellInput(0, at(0, 0), QStringLiteral("'North"));
    rows.book.setCellInput(0, at(1, 0), QStringLiteral("'South"));
    Params q;
    q.input = {at(0, 0), at(1, 4)};
    q.byRows = true;
    q.labels = true;
    q.alpha = 0.01;
    const Output byRows = run(Tool::AnovaSingleFactor, rows.book, 0, q);
    QVERIFY2(byRows.error.isEmpty(), qPrintable(byRows.error));
    QCOMPARE(label(byRows, 4, 0), QStringLiteral("North"));
    QCOMPARE(label(byRows, 5, 0), QStringLiteral("South"));
    QCOMPARE(cell(byRows, 4, 1), 4.0);
}

void CalcToolPakTest::anovaTwoFactorWithoutReplication()
{
    Data d({list({6, 7, 8}), list({8, 9, 13}), list({10, 14, 12})});
    Params p;
    p.input = {at(0, 0), at(2, 2)};
    const Output out = run(Tool::AnovaTwoFactorWithoutReplication, d.book, 0, p);
    QVERIFY2(out.error.isEmpty(), qPrintable(out.error));
    QCOMPARE(label(out, 0, 0), QStringLiteral("Anova: Two-Factor Without Replication"));
    QCOMPARE(label(out, 2, 0), QStringLiteral("SUMMARY"));
    QCOMPARE(label(out, 3, 0), QStringLiteral("Row 1"));
    QCOMPARE(cell(out, 3, 2), 24.0);
    QCOMPARE(cell(out, 3, 3), 8.0);
    QCOMPARE(label(out, 7, 0), QStringLiteral("Column 1"));
    QCOMPARE(cell(out, 7, 2), 21.0);
    QCOMPARE(cell(out, 9, 3), 12.0);
    QCOMPARE(label(out, 12, 0), QStringLiteral("ANOVA"));
    QCOMPARE(label(out, 14, 0), QStringLiteral("Rows"));
    QVERIFY(near(cell(out, 14, 1), 14.0));
    QCOMPARE(cell(out, 14, 2), 2.0);
    QVERIFY(near(cell(out, 14, 4), 2.8));
    QVERIFY(near(cell(out, 14, 5), d.formula(QStringLiteral("F.DIST.RT(2.8,2,4)")), 1e-8));
    QCOMPARE(label(out, 15, 0), QStringLiteral("Columns"));
    QVERIFY(near(cell(out, 15, 1), 38.0));
    QVERIFY(near(cell(out, 15, 4), 7.6));
    QCOMPARE(label(out, 16, 0), QStringLiteral("Error"));
    QVERIFY(near(cell(out, 16, 1), 10.0));
    QCOMPARE(cell(out, 16, 2), 4.0);
    QVERIFY(near(cell(out, 16, 3), 2.5));
    QCOMPARE(label(out, 18, 0), QStringLiteral("Total"));
    QVERIFY(near(cell(out, 18, 1), 62.0));
    QCOMPARE(cell(out, 18, 2), 8.0);
    // F crit: F(0.05; 2, 4) = 6.9443.
    QVERIFY(near(cell(out, 14, 6), 6.94427, 1e-5));
}

void CalcToolPakTest::anovaTwoFactorWithReplication()
{
    // Labels: column names above, sample names beside each sample's first row (2 rows per sample).
    Data d({QVariantList{QVariant(), QStringLiteral("S1"), QVariant(), QStringLiteral("S2"), QVariant()},
            QVariantList{QStringLiteral("A"), 1.0, 3.0, 2.0, 4.0}, QVariantList{QStringLiteral("B"), 5.0, 7.0, 8.0, 10.0}});
    Params p;
    p.input = {at(0, 0), at(4, 2)};
    p.rowsPerSample = 2;
    const Output out = run(Tool::AnovaTwoFactorWithReplication, d.book, 0, p);
    QVERIFY2(out.error.isEmpty(), qPrintable(out.error));
    QCOMPARE(label(out, 0, 0), QStringLiteral("Anova: Two-Factor With Replication"));
    QCOMPARE(label(out, 2, 0), QStringLiteral("SUMMARY"));
    QCOMPARE(label(out, 2, 1), QStringLiteral("A"));
    QCOMPARE(label(out, 2, 3), QStringLiteral("Total"));
    QCOMPARE(label(out, 3, 0), QStringLiteral("S1"));
    QCOMPARE(label(out, 4, 0), QStringLiteral("Count"));
    QCOMPARE(cell(out, 4, 1), 2.0);
    QCOMPARE(cell(out, 4, 3), 4.0);
    QCOMPARE(cell(out, 5, 3), 16.0); // Sum: 1+3+5+7
    QCOMPARE(cell(out, 6, 1), 2.0);  // Average of {1, 3}
    QCOMPARE(cell(out, 7, 1), 2.0);  // Variance of {1, 3}
    QVERIFY(out.grid.at(8).isEmpty());
    QCOMPARE(label(out, 9, 0), QStringLiteral("S2"));
    QCOMPARE(label(out, 15, 0), QStringLiteral("Total"));
    QCOMPARE(cell(out, 16, 1), 4.0); // Total block: Count per column
    QCOMPARE(cell(out, 18, 2), 7.5);
    QCOMPARE(label(out, 21, 0), QStringLiteral("ANOVA"));
    QCOMPARE(label(out, 23, 0), QStringLiteral("Sample"));
    QVERIFY(near(cell(out, 23, 1), 8.0));
    QCOMPARE(cell(out, 23, 2), 1.0);
    QVERIFY(near(cell(out, 23, 4), 4.0));
    QCOMPARE(label(out, 24, 0), QStringLiteral("Columns"));
    QVERIFY(near(cell(out, 24, 1), 50.0));
    QVERIFY(near(cell(out, 24, 4), 25.0));
    QCOMPARE(label(out, 25, 0), QStringLiteral("Interaction"));
    QVERIFY(near(cell(out, 25, 1), 2.0));
    QVERIFY(near(cell(out, 25, 4), 1.0));
    QCOMPARE(label(out, 26, 0), QStringLiteral("Within"));
    QVERIFY(near(cell(out, 26, 1), 8.0));
    QCOMPARE(cell(out, 26, 2), 4.0);
    QCOMPARE(label(out, 28, 0), QStringLiteral("Total"));
    QVERIFY(near(cell(out, 28, 1), 68.0));
    QCOMPARE(cell(out, 28, 2), 7.0);
    QVERIFY(near(cell(out, 25, 6), 7.70865, 1e-5)); // F(0.05; 1, 4)
    // An unbalanced design is refused, as is a replication count that does not divide the rows.
    p.rowsPerSample = 3;
    QVERIFY(!run(Tool::AnovaTwoFactorWithReplication, d.book, 0, p).error.isEmpty());
    p.rowsPerSample = 1;
    QVERIFY(!run(Tool::AnovaTwoFactorWithReplication, d.book, 0, p).error.isEmpty());
}

void CalcToolPakTest::correlationAndCovariance()
{
    // Anscombe's quartet, set I.
    Data d({list({10, 8, 13, 9, 11, 14, 6, 4, 12, 7, 5}), list({8.04, 6.95, 7.58, 8.81, 8.33, 9.96, 7.24, 4.26, 10.84, 4.82, 5.68})});
    Params p;
    p.input = {at(0, 0), at(10, 1)};
    const Output c = run(Tool::Correlation, d.book, 0, p);
    QVERIFY2(c.error.isEmpty(), qPrintable(c.error));
    QCOMPARE(label(c, 0, 1), QStringLiteral("Column 1"));
    QCOMPARE(label(c, 0, 2), QStringLiteral("Column 2"));
    QCOMPARE(label(c, 1, 0), QStringLiteral("Column 1"));
    QCOMPARE(cell(c, 1, 1), 1.0);
    QCOMPARE(c.grid.at(1).size(), 2); // the upper triangle is empty
    QVERIFY(near(cell(c, 2, 1), 0.8164205, 1e-6));
    QVERIFY(near(cell(c, 2, 1), d.formula(QStringLiteral("CORREL(A1:A11,B1:B11)"))));
    QCOMPARE(cell(c, 2, 2), 1.0);
    // Covariance is the population covariance (COVARIANCE.P); the diagonal the population variance.
    const Output v = run(Tool::Covariance, d.book, 0, p);
    QVERIFY(near(cell(v, 1, 1), 10.0));
    QVERIFY(near(cell(v, 2, 1), d.formula(QStringLiteral("COVARIANCE.P(A1:A11,B1:B11)"))));
    QVERIFY(near(cell(v, 2, 2), d.formula(QStringLiteral("VAR.P(B1:B11)"))));
    // Labels name the variables; unequal lengths are refused.
    Data labelled({QVariantList{QStringLiteral("x"), 1.0, 2.0, 3.0}, QVariantList{QStringLiteral("y"), 2.0, 4.0, 7.0}});
    Params q;
    q.input = {at(0, 0), at(3, 1)};
    q.labels = true;
    QCOMPARE(label(run(Tool::Correlation, labelled.book, 0, q), 0, 1), QStringLiteral("x"));
    Data uneven({list({1, 2, 3}), list({1, 2})});
    Params r;
    r.input = {at(0, 0), at(2, 1)};
    QVERIFY(!run(Tool::Correlation, uneven.book, 0, r).error.isEmpty());
}

void CalcToolPakTest::descriptiveStatistics()
{
    Data d({list({2, 4, 4, 4, 5, 5, 7, 9})});
    Params p;
    p.input = col(0, 0, 7);
    p.confidenceLevel = true;
    p.kthLargest = true;
    p.kLargest = 2;
    p.kthSmallest = true;
    p.kSmallest = 3;
    const Output out = run(Tool::DescriptiveStatistics, d.book, 0, p);
    QVERIFY2(out.error.isEmpty(), qPrintable(out.error));
    QCOMPARE(label(out, 0, 0), QStringLiteral("Column 1"));
    const QStringList names{QStringLiteral("Mean"), QStringLiteral("Standard Error"), QStringLiteral("Median"), QStringLiteral("Mode"),
                            QStringLiteral("Standard Deviation"), QStringLiteral("Sample Variance"), QStringLiteral("Kurtosis"),
                            QStringLiteral("Skewness"), QStringLiteral("Range"), QStringLiteral("Minimum"), QStringLiteral("Maximum"),
                            QStringLiteral("Sum"), QStringLiteral("Count"), QStringLiteral("Largest(2)"), QStringLiteral("Smallest(3)"),
                            QStringLiteral("Confidence Level(95.0%)")};
    for (int i = 0; i < names.size(); ++i) {
        QCOMPARE(label(out, 2 + i, 0), names.at(i));
    }
    QCOMPARE(cell(out, 2, 1), 5.0);
    QVERIFY(near(cell(out, 3, 1), std::sqrt(32.0 / 7.0) / std::sqrt(8.0)));
    QCOMPARE(cell(out, 4, 1), 4.5);
    QCOMPARE(cell(out, 5, 1), 4.0);
    QVERIFY(near(cell(out, 6, 1), std::sqrt(32.0 / 7.0)));
    QVERIFY(near(cell(out, 7, 1), 32.0 / 7.0));
    QVERIFY(near(cell(out, 8, 1), d.formula(QStringLiteral("KURT(A1:A8)"))));
    QVERIFY(near(cell(out, 9, 1), d.formula(QStringLiteral("SKEW(A1:A8)"))));
    QCOMPARE(cell(out, 10, 1), 7.0);
    QCOMPARE(cell(out, 11, 1), 2.0);
    QCOMPARE(cell(out, 12, 1), 9.0);
    QCOMPARE(cell(out, 13, 1), 40.0);
    QCOMPARE(cell(out, 14, 1), 8.0);
    QCOMPARE(cell(out, 15, 1), 7.0);
    QCOMPARE(cell(out, 16, 1), 4.0);
    QVERIFY(near(cell(out, 17, 1), d.formula(QStringLiteral("CONFIDENCE.T(0.05,STDEV.S(A1:A8),8)")), 1e-7));
    // No repeated value: Mode is #N/A. Two columns sit side by side, label column repeated.
    Data two({list({1, 2, 3}), list({4, 6, 8})});
    Params q;
    q.input = {at(0, 0), at(2, 1)};
    const Output side = run(Tool::DescriptiveStatistics, two.book, 0, q);
    QVERIFY(isErr(side.grid.at(5).at(1)));
    QCOMPARE(label(side, 0, 2), QStringLiteral("Column 2"));
    QCOMPARE(cell(side, 2, 3), 6.0);
}

void CalcToolPakTest::exponentialSmoothingAndMovingAverage()
{
    Data d({list({10, 12, 14, 13, 15})});
    Params p;
    p.input = col(0, 0, 4);
    p.damping = 0.3;
    p.standardErrors = true;
    const Output s = run(Tool::ExponentialSmoothing, d.book, 0, p);
    QVERIFY2(s.error.isEmpty(), qPrintable(s.error));
    QCOMPARE(s.grid.size(), 5);
    QVERIFY(isErr(s.grid.at(0).at(0)));
    QCOMPARE(cell(s, 1, 0), 10.0);
    QVERIFY(near(cell(s, 2, 0), 11.4));
    QVERIFY(near(cell(s, 3, 0), 13.22));
    QVERIFY(near(cell(s, 4, 0), 13.066));
    QVERIFY(isErr(s.grid.at(2).at(1)));
    QVERIFY(near(cell(s, 3, 1), std::sqrt((4.0 + 2.6 * 2.6 + 0.22 * 0.22) / 3.0)));
    p.damping = 1.0;
    QVERIFY(!run(Tool::ExponentialSmoothing, d.book, 0, p).error.isEmpty());

    Data m({list({1, 2, 3, 4, 5, 6, 7})});
    Params q;
    q.input = col(0, 0, 6);
    q.interval = 3;
    q.standardErrors = true;
    const Output a = run(Tool::MovingAverage, m.book, 0, q);
    QVERIFY2(a.error.isEmpty(), qPrintable(a.error));
    QVERIFY(isErr(a.grid.at(0).at(0)));
    QVERIFY(isErr(a.grid.at(1).at(0)));
    QCOMPARE(cell(a, 2, 0), 2.0);
    QCOMPARE(cell(a, 6, 0), 6.0);
    QVERIFY(isErr(a.grid.at(3).at(1)));
    QVERIFY(near(cell(a, 4, 1), 1.0)); // three values, each 1 above its average
    q.interval = 8;
    QVERIFY(!run(Tool::MovingAverage, m.book, 0, q).error.isEmpty());
}

QTEST_MAIN(CalcToolPakTest)
#include "tst_calc_toolpak.moc"
