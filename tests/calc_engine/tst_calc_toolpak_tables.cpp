// SPDX-License-Identifier: GPL-3.0-or-later
// M108 (D-125): the Analysis ToolPak, part two - the F-Test and the three
// t-Tests on Student's sleep data, the z-Test, Regression on the women's height
// and mass example, Histogram with Pareto, Rank and Percentile, Sampling and
// Random Number Generation (seeds repeat, means come out), Fourier Analysis,
// the refusals and the writer. Sources are cited at tst_calc_toolpak.cpp.

#include "toolpak_test_support.h"

using namespace ToolPakTest;

class CalcToolPakTablesTest : public QObject {
    Q_OBJECT
private slots:
    void fTestAndTTestsOnTheSleepData();
    void zTest();
    void regression();
    void histogramAndPareto();
    void rankAndPercentile();
    void samplingAndRandomNumbers();
    void fourierAnalysis();
    void refusalsAndTheWriter();
};

void CalcToolPakTablesTest::fTestAndTTestsOnTheSleepData()
{
    Data d(kSleep);
    Params p;
    p.input = col(0, 0, 9);
    p.input2 = col(1, 0, 9);
    // F-Test: F = var1 / var2 = 0.79834 (R: var.test), one-tail p half the two-sided 0.7427.
    const Output f = run(Tool::FTest, d.book, 0, p);
    QVERIFY2(f.error.isEmpty(), qPrintable(f.error));
    QCOMPARE(label(f, 0, 0), QStringLiteral("F-Test Two-Sample for Variances"));
    QCOMPARE(label(f, 2, 1), QStringLiteral("Variable 1"));
    QCOMPARE(label(f, 3, 0), QStringLiteral("Mean"));
    QVERIFY(near(cell(f, 3, 1), 0.75));
    QVERIFY(near(cell(f, 3, 2), 2.33));
    QCOMPARE(label(f, 7, 0), QStringLiteral("F"));
    QVERIFY(near(cell(f, 7, 1), 0.79834, 1e-4));
    QCOMPARE(label(f, 8, 0), QStringLiteral("P(F<=f) one-tail"));
    QVERIFY(near(cell(f, 8, 1), 0.7427 / 2.0, 1e-3));
    QVERIFY(near(cell(f, 8, 1), d.formula(QStringLiteral("F.TEST(A1:A10,B1:B10)")) / 2.0, 1e-9));
    QCOMPARE(label(f, 9, 0), QStringLiteral("F Critical one-tail"));
    QVERIFY(near(cell(f, 9, 1), 1.0 / 3.178893, 1e-5)); // F < 1: the lower critical value, 1 / F(0.05; 9, 9)
    QCOMPARE(cell(f, 6, 1), 9.0);

    // Paired.
    const Output paired = run(Tool::TTestPaired, d.book, 0, p);
    QVERIFY2(paired.error.isEmpty(), qPrintable(paired.error));
    QCOMPARE(label(paired, 0, 0), QStringLiteral("t-Test: Paired Two Sample for Means"));
    QCOMPARE(label(paired, 6, 0), QStringLiteral("Pearson Correlation"));
    QVERIFY(near(cell(paired, 6, 1), d.formula(QStringLiteral("CORREL(A1:A10,B1:B10)"))));
    QCOMPARE(label(paired, 8, 0), QStringLiteral("df"));
    QCOMPARE(cell(paired, 8, 1), 9.0);
    QVERIFY(near(cell(paired, 9, 1), -4.0621, 1e-4)); // t Stat
    QCOMPARE(label(paired, 10, 0), QStringLiteral("P(T<=t) one-tail"));
    QVERIFY(near(cell(paired, 12, 1), 0.002833, 1e-3)); // two-tail
    QVERIFY(near(cell(paired, 12, 1), d.formula(QStringLiteral("T.TEST(A1:A10,B1:B10,2,1)")), 1e-9));
    QVERIFY(near(cell(paired, 13, 1), 2.262157, 1e-5)); // t Critical two-tail, 9 df
    QVERIFY(near(cell(paired, 11, 1), 1.833113, 1e-5)); // t Critical one-tail

    // Equal variances: pooled.
    const Output equal = run(Tool::TTestEqualVariances, d.book, 0, p);
    QVERIFY2(equal.error.isEmpty(), qPrintable(equal.error));
    QCOMPARE(label(equal, 6, 0), QStringLiteral("Pooled Variance"));
    QCOMPARE(cell(equal, 8, 1), 18.0);
    QVERIFY(near(cell(equal, 9, 1), -1.8608, 1e-4));
    QVERIFY(near(cell(equal, 12, 1), 0.07919, 1e-3));
    QVERIFY(near(cell(equal, 12, 1), d.formula(QStringLiteral("T.TEST(A1:A10,B1:B10,2,2)")), 1e-9));
    QVERIFY(near(cell(equal, 13, 1), 2.100922, 1e-5));

    // Unequal variances (Welch): the table shows df 18 (17.776 rounded) and the p of 17.776 df.
    const Output welch = run(Tool::TTestUnequalVariances, d.book, 0, p);
    QVERIFY2(welch.error.isEmpty(), qPrintable(welch.error));
    QCOMPARE(label(welch, 6, 0), QStringLiteral("Hypothesized Mean Difference"));
    QCOMPARE(cell(welch, 7, 1), 18.0);
    QVERIFY(near(cell(welch, 8, 1), -1.8608, 1e-4));
    QVERIFY(near(cell(welch, 11, 1), 0.07939, 1e-3));
    QVERIFY(near(cell(welch, 11, 1), d.formula(QStringLiteral("T.TEST(A1:A10,B1:B10,2,3)")), 1e-9));
    // Paired needs equal counts.
    Params q = p;
    q.input2 = col(1, 0, 7);
    QVERIFY(!run(Tool::TTestPaired, d.book, 0, q).error.isEmpty());
    // Labels name the variables.
    Data named({QVariantList{QStringLiteral("drug"), 1.0, 2.0, 3.0, 4.0}, QVariantList{QStringLiteral("placebo"), 2.0, 2.5, 3.0, 5.0}});
    Params r;
    r.input = col(0, 0, 4);
    r.input2 = col(1, 0, 4);
    r.labels = true;
    QCOMPARE(label(run(Tool::TTestEqualVariances, named.book, 0, r), 2, 2), QStringLiteral("placebo"));
}

void CalcToolPakTablesTest::zTest()
{
    Data d({list({10, 12, 11, 13}), list({9, 10, 8, 11})});
    Params p;
    p.input = col(0, 0, 3);
    p.input2 = col(1, 0, 3);
    p.variance1 = 4;
    p.variance2 = 5;
    const Output z = run(Tool::ZTest, d.book, 0, p);
    QVERIFY2(z.error.isEmpty(), qPrintable(z.error));
    QCOMPARE(label(z, 0, 0), QStringLiteral("z-Test: Two Sample for Means"));
    QCOMPARE(label(z, 4, 0), QStringLiteral("Known Variance"));
    QCOMPARE(cell(z, 4, 1), 4.0);
    QCOMPARE(label(z, 7, 0), QStringLiteral("z"));
    QVERIFY(near(cell(z, 7, 1), 2.0 / 1.5, 1e-12)); // (11.5 - 9.5) / sqrt(4/4 + 5/4)
    QVERIFY(near(cell(z, 8, 1), 0.091211, 1e-5));
    QVERIFY(near(cell(z, 8, 1), 1.0 - d.formula(QStringLiteral("NORM.S.DIST(2/1.5,TRUE)")), 1e-9));
    QVERIFY(near(cell(z, 9, 1), 1.644854, 1e-6));
    QVERIFY(near(cell(z, 10, 1), 0.182422, 1e-5));
    QVERIFY(near(cell(z, 11, 1), 1.959964, 1e-6));
    p.variance2 = 0;
    QVERIFY(!run(Tool::ZTest, d.book, 0, p).error.isEmpty());
}

void CalcToolPakTablesTest::regression()
{
    const QList<double> height{1.47, 1.50, 1.52, 1.55, 1.57, 1.60, 1.63, 1.65, 1.68, 1.70, 1.73, 1.75, 1.78, 1.80, 1.83};
    const QList<double> mass{52.21, 53.12, 54.48, 55.84, 57.20, 58.57, 59.93, 61.29, 63.11, 64.47, 66.28, 68.10, 69.92, 72.19, 74.46};
    QVariantList x{QStringLiteral("Height")};
    QVariantList y{QStringLiteral("Mass")};
    for (int i = 0; i < height.size(); ++i) {
        x.append(height.at(i));
        y.append(mass.at(i));
    }
    Data d({y, x});
    Params p;
    p.input = col(0, 0, 15);
    p.input2 = col(1, 0, 15);
    p.labels = true;
    p.residuals = true;
    p.standardizedResiduals = true;
    p.regressionConfidence = 90.0;
    const Output out = run(Tool::Regression, d.book, 0, p);
    QVERIFY2(out.error.isEmpty(), qPrintable(out.error));
    QCOMPARE(label(out, 0, 0), QStringLiteral("SUMMARY OUTPUT"));
    QCOMPARE(label(out, 2, 0), QStringLiteral("Regression Statistics"));
    QCOMPARE(label(out, 3, 0), QStringLiteral("Multiple R"));
    QVERIFY(near(cell(out, 3, 1), 0.99458379, 1e-7));                  // r, worked from Sxx, Sxy and Syy
    QVERIFY(near(cell(out, 4, 1), 0.98919692, 1e-7));                  // R Square
    QVERIFY(near(cell(out, 3, 1) * cell(out, 3, 1), cell(out, 4, 1))); // Multiple R squared
    QCOMPARE(label(out, 5, 0), QStringLiteral("Adjusted R Square"));
    QVERIFY(near(cell(out, 5, 1), 1.0 - (1.0 - cell(out, 4, 1)) * 14.0 / 13.0));
    QCOMPARE(label(out, 6, 0), QStringLiteral("Standard Error"));
    QVERIFY(near(cell(out, 6, 1), std::sqrt(7.490558403882801 / 13.0), 1e-9)); // sqrt(SSE / (n - 2))
    QCOMPARE(label(out, 7, 0), QStringLiteral("Observations"));
    QCOMPARE(cell(out, 7, 1), 15.0);
    QCOMPARE(label(out, 9, 0), QStringLiteral("ANOVA"));
    QCOMPARE(label(out, 10, 5), QStringLiteral("Significance F"));
    QCOMPARE(label(out, 11, 0), QStringLiteral("Regression"));
    QCOMPARE(cell(out, 11, 1), 1.0);
    QCOMPARE(label(out, 12, 0), QStringLiteral("Residual"));
    QCOMPARE(cell(out, 12, 1), 13.0);
    QCOMPARE(label(out, 13, 0), QStringLiteral("Total"));
    QCOMPARE(cell(out, 13, 1), 14.0);
    // The coefficient table: Wikipedia's 61.272 and -39.062 (Simple linear regression); the standard
    // errors are worked from s² = SSE / 13 over Sxx = 0.18276…: slope 1.77592, intercept 2.93800.
    QCOMPARE(label(out, 15, 1), QStringLiteral("Coefficients"));
    QCOMPARE(label(out, 15, 5), QStringLiteral("Lower 95%"));
    QCOMPARE(label(out, 15, 7), QStringLiteral("Lower 90.0%"));
    QCOMPARE(label(out, 16, 0), QStringLiteral("Intercept"));
    QVERIFY(near(cell(out, 16, 1), -39.062, 1e-4));
    QVERIFY(near(cell(out, 16, 2), 2.938001, 1e-6));
    QCOMPARE(label(out, 17, 0), QStringLiteral("Height"));
    QVERIFY(near(cell(out, 17, 1), 61.272, 1e-4));
    QVERIFY(near(cell(out, 17, 2), 1.775923, 1e-6));
    // …and the same as LINEST gives.
    QVERIFY(near(cell(out, 17, 1), d.formula(QStringLiteral("INDEX(LINEST(A2:A16,B2:B16,TRUE,TRUE),1,1)"))));
    QVERIFY(near(cell(out, 17, 2), d.formula(QStringLiteral("INDEX(LINEST(A2:A16,B2:B16,TRUE,TRUE),2,1)"))));
    QVERIFY(near(cell(out, 17, 3), cell(out, 17, 1) / cell(out, 17, 2)));  // t Stat
    QVERIFY(near(cell(out, 17, 4), d.formula(QStringLiteral("T.DIST.2T(%1,13)").arg(std::abs(cell(out, 17, 3)), 0, 'g', 17)), 1e-9));
    QVERIFY(near(cell(out, 17, 5), cell(out, 17, 1) - 2.160369 * cell(out, 17, 2), 1e-5)); // 95%: t(0.025; 13) = 2.160369
    QVERIFY(near(cell(out, 17, 7), cell(out, 17, 1) - 1.770933 * cell(out, 17, 2), 1e-5)); // 90%: t(0.05; 13)
    // Residual output: observation, predicted, residual, standard residual.
    QCOMPARE(label(out, 20, 0), QStringLiteral("RESIDUAL OUTPUT"));
    QCOMPARE(label(out, 22, 1), QStringLiteral("Predicted Mass"));
    QCOMPARE(label(out, 22, 3), QStringLiteral("Standard Residuals"));
    QCOMPARE(cell(out, 23, 0), 1.0);
    const double predicted = cell(out, 23, 1);
    QVERIFY(near(predicted, -39.062 + 61.272 * 1.47, 1e-3));
    QVERIFY(near(cell(out, 23, 2), 52.21 - predicted));
    const double sse = cell(out, 12, 2);
    QVERIFY(near(cell(out, 23, 3), cell(out, 23, 2) / std::sqrt(sse / 14.0)));
    QCOMPARE(out.grid.size(), 23 + 15);

    // Without labels the variables are "X Variable 1"; through the origin the intercept is 0.
    Data plain({list({2, 4, 6, 8, 11}), list({1, 2, 3, 4, 5})});
    Params q;
    q.input = col(0, 0, 4);
    q.input2 = col(1, 0, 4);
    q.constantIsZero = true;
    const Output origin = run(Tool::Regression, plain.book, 0, q);
    QVERIFY2(origin.error.isEmpty(), qPrintable(origin.error));
    QCOMPARE(label(origin, 16, 0), QStringLiteral("Intercept"));
    QCOMPARE(cell(origin, 16, 1), 0.0);
    QVERIFY(isErr(origin.grid.at(16).at(2)));
    QCOMPARE(label(origin, 17, 0), QStringLiteral("X Variable 1"));
    QCOMPARE(cell(origin, 12, 1), 4.0); // residual df: n - k
    QCOMPARE(cell(origin, 13, 1), 5.0); // total df: n
    // Collinear X columns and mismatched rows are refused.
    Data collinear({list({1, 2, 3, 5}), list({1, 2, 3, 4}), list({2, 4, 6, 8})});
    Params c;
    c.input = col(0, 0, 3);
    c.input2 = {at(0, 1), at(3, 2)};
    QVERIFY(run(Tool::Regression, collinear.book, 0, c).error.contains(QStringLiteral("collinear")));
    c.input2 = col(1, 0, 2);
    QVERIFY(!run(Tool::Regression, collinear.book, 0, c).error.isEmpty());
}

void CalcToolPakTablesTest::histogramAndPareto()
{
    Data d({list({1, 2, 3, 4, 5, 6, 7, 8, 9, 10}), list({2, 4, 6, 8})});
    Params p;
    p.input = col(0, 0, 9);
    p.bins = col(1, 0, 3);
    p.cumulativePercentage = true;
    const Output h = run(Tool::Histogram, d.book, 0, p);
    QVERIFY2(h.error.isEmpty(), qPrintable(h.error));
    QCOMPARE(label(h, 0, 0), QStringLiteral("Bin"));
    QCOMPARE(label(h, 0, 1), QStringLiteral("Frequency"));
    QCOMPARE(label(h, 0, 2), QStringLiteral("Cumulative %"));
    QCOMPARE(cell(h, 1, 0), 2.0);
    QCOMPARE(cell(h, 1, 1), 2.0); // 1 and 2
    QCOMPARE(cell(h, 2, 1), 2.0); // 3 and 4: a value on a bin's edge belongs to that bin
    QCOMPARE(cell(h, 4, 1), 2.0);
    QCOMPARE(label(h, 5, 0), QStringLiteral("More"));
    QCOMPARE(cell(h, 5, 1), 2.0);
    QVERIFY(near(cell(h, 2, 2), 0.4));
    QVERIFY(near(cell(h, 5, 2), 1.0));
    QCOMPARE(h.formats.value({1, 2}), QStringLiteral("0.00%"));
    // Pareto: the same table, sorted by frequency (ties in bin order), to the right.
    Data e({list({1, 1, 1, 2, 2, 3, 5, 5, 5, 5}), list({1, 2, 3, 4, 5})});
    Params q;
    q.input = col(0, 0, 9);
    q.bins = col(1, 0, 4);
    q.pareto = true;
    q.cumulativePercentage = true;
    const Output pareto = run(Tool::Histogram, e.book, 0, q);
    QVERIFY2(pareto.error.isEmpty(), qPrintable(pareto.error));
    QCOMPARE(cell(pareto, 1, 1), 3.0); // bin 1
    QCOMPARE(cell(pareto, 1, 4), 5.0); // sorted: bin 5 first (4 values), at column 4 (3 + a blank)
    QCOMPARE(cell(pareto, 1, 5), 4.0);
    QVERIFY(near(cell(pareto, 1, 6), 0.4));
    QCOMPARE(cell(pareto, 2, 4), 1.0); // then bin 1 (3), bin 2 (2)
    QCOMPARE(cell(pareto, 3, 4), 2.0);
    QCOMPARE(label(pareto, 0, 4), QStringLiteral("Bin"));
    // Automatic bins: about sqrt(n), from the smallest value to the largest; bins out of order are refused.
    Params r;
    r.input = col(0, 0, 9);
    const Output automatic = run(Tool::Histogram, d.book, 0, r);
    QCOMPARE(cell(automatic, 1, 0), 1.0);
    QCOMPARE(cell(automatic, 2, 0), 5.5);
    QCOMPARE(cell(automatic, 3, 0), 10.0);
    QCOMPARE(cell(automatic, 1, 1), 1.0);
    QCOMPARE(cell(automatic, 2, 1), 4.0);
    QCOMPARE(cell(automatic, 3, 1), 5.0);
    QCOMPARE(cell(automatic, 4, 1), 0.0);
    Data bad({list({1, 2, 3}), list({3, 1})});
    Params s;
    s.input = col(0, 0, 2);
    s.bins = col(1, 0, 1);
    QVERIFY(!run(Tool::Histogram, bad.book, 0, s).error.isEmpty());
}

void CalcToolPakTablesTest::rankAndPercentile()
{
    Data d({list({3, 1, 4, 1, 5})});
    Params p;
    p.input = col(0, 0, 4);
    const Output out = run(Tool::RankAndPercentile, d.book, 0, p);
    QVERIFY2(out.error.isEmpty(), qPrintable(out.error));
    QCOMPARE(label(out, 0, 0), QStringLiteral("Point"));
    QCOMPARE(label(out, 0, 1), QStringLiteral("Column 1"));
    QCOMPARE(label(out, 0, 2), QStringLiteral("Rank"));
    QCOMPARE(label(out, 0, 3), QStringLiteral("Percent"));
    // By rank, the largest first; equal values share a rank and keep their order.
    const QList<QList<double>> expected{{5, 5, 1, 1.0}, {3, 4, 2, 0.75}, {1, 3, 3, 0.5}, {2, 1, 4, 0.0}, {4, 1, 4, 0.0}};
    for (int i = 0; i < expected.size(); ++i) {
        for (int j = 0; j < 4; ++j) {
            QVERIFY2(near(cell(out, i + 1, j), expected.at(i).at(j)), qPrintable(QStringLiteral("%1,%2").arg(i).arg(j)));
        }
    }
    QCOMPARE(out.formats.value({1, 3}), QStringLiteral("0.00%"));
    QVERIFY(near(cell(out, 2, 3), d.formula(QStringLiteral("PERCENTRANK.INC(A1:A5,4,15)")), 1e-9));
}

void CalcToolPakTablesTest::samplingAndRandomNumbers()
{
    Data d({list({1, 2, 3, 4, 5, 6, 7, 8, 9, 10})});
    Params p;
    p.input = col(0, 0, 9);
    p.periodic = true;
    p.period = 3;
    Output out = run(Tool::Sampling, d.book, 0, p);
    QCOMPARE(out.grid.size(), 3);
    QCOMPARE(cell(out, 0, 0), 3.0);
    QCOMPARE(cell(out, 2, 0), 9.0);
    p.periodic = false;
    p.sampleSize = 6;
    p.seed = 7;
    const Output a = run(Tool::Sampling, d.book, 0, p);
    const Output b = run(Tool::Sampling, d.book, 0, p);
    QCOMPARE(a.grid.size(), 6);
    QVERIFY(a.grid == b.grid); // the same seed, the same sample
    for (const QList<Value> &row : a.grid) {
        const double v = toNumber(row.first()).value_or(-1);
        QVERIFY(v >= 1 && v <= 10 && v == std::floor(v));
    }

    // Random Number Generation.
    Params r;
    r.variables = 3;
    r.numbers = 20000;
    r.seed = 42;
    r.distribution = QStringLiteral("Uniform");
    r.parameter1 = 5;
    r.parameter2 = 7;
    Output u = run(Tool::RandomNumberGeneration, d.book, 0, r);
    QVERIFY2(u.error.isEmpty(), qPrintable(u.error));
    QCOMPARE(u.grid.size(), 20000);
    QCOMPARE(u.grid.first().size(), 3);
    double total = 0;
    for (const QList<Value> &row : u.grid) {
        const double v = toNumber(row.first()).value_or(-1);
        QVERIFY(v >= 5 && v <= 7);
        total += v;
    }
    QVERIFY(std::abs(total / 20000.0 - 6.0) < 0.02);
    QVERIFY(run(Tool::RandomNumberGeneration, d.book, 0, r).grid == u.grid); // repeatable
    r.seed = 43;
    QVERIFY(run(Tool::RandomNumberGeneration, d.book, 0, r).grid != u.grid);
    const auto meanOf = [&](const QString &kind, double p1, double p2) {
        Params q;
        q.variables = 1;
        q.numbers = 20000;
        q.seed = 11;
        q.distribution = kind;
        q.parameter1 = p1;
        q.parameter2 = p2;
        const Output o = run(Tool::RandomNumberGeneration, d.book, 0, q);
        double sum = 0;
        for (const QList<Value> &row : o.grid) {
            sum += toNumber(row.first()).value_or(0);
        }
        return o.error.isEmpty() ? sum / 20000.0 : -1e9;
    };
    QVERIFY(std::abs(meanOf(QStringLiteral("Normal"), 100, 15) - 100.0) < 0.5);
    QVERIFY(std::abs(meanOf(QStringLiteral("Bernoulli"), 0.3, 0) - 0.3) < 0.02);
    QVERIFY(std::abs(meanOf(QStringLiteral("Binomial"), 0.25, 8) - 2.0) < 0.05);
    QVERIFY(std::abs(meanOf(QStringLiteral("Poisson"), 4, 0) - 4.0) < 0.1);
    // Patterned: 1 to 3 by 1, each twice, the sequence twice.
    Params pat;
    pat.numbers = 12;
    pat.distribution = QStringLiteral("Patterned");
    pat.parameter1 = 1;
    pat.parameter2 = 3;
    pat.step = 1;
    pat.repeatNumber = 2;
    pat.repeatSequence = 2;
    const Output pattern = run(Tool::RandomNumberGeneration, d.book, 0, pat);
    QVERIFY2(pattern.error.isEmpty(), qPrintable(pattern.error));
    const QList<double> wanted{1, 1, 2, 2, 3, 3, 1, 1, 2, 2, 3, 3};
    for (int i = 0; i < wanted.size(); ++i) {
        QCOMPARE(cell(pattern, i, 0), wanted.at(i));
    }
    // Discrete: only the listed values, in about their proportions.
    Data discrete({list({10, 20, 30}), list({0.5, 0.25, 0.25})});
    Params dis;
    dis.numbers = 8000;
    dis.seed = 3;
    dis.distribution = QStringLiteral("Discrete");
    dis.discrete = {at(0, 0), at(2, 1)};
    const Output drawn = run(Tool::RandomNumberGeneration, discrete.book, 0, dis);
    QVERIFY2(drawn.error.isEmpty(), qPrintable(drawn.error));
    int tens = 0;
    for (const QList<Value> &row : drawn.grid) {
        const double v = toNumber(row.first()).value_or(-1);
        QVERIFY(v == 10 || v == 20 || v == 30);
        tens += v == 10 ? 1 : 0;
    }
    QVERIFY(std::abs(tens / 8000.0 - 0.5) < 0.03);
    discrete.book.setCellValue(0, at(2, 1), Value(0.5)); // adds up to 1.25
    QVERIFY(!run(Tool::RandomNumberGeneration, discrete.book, 0, dis).error.isEmpty());
    r.distribution = QStringLiteral("Binomial");
    r.parameter1 = 1.5;
    QVERIFY(!run(Tool::RandomNumberGeneration, d.book, 0, r).error.isEmpty());
}

void CalcToolPakTablesTest::fourierAnalysis()
{
    Data d({list({1, 2, 3, 4})});
    Params p;
    p.input = col(0, 0, 3);
    const Output f = run(Tool::FourierAnalysis, d.book, 0, p);
    QVERIFY2(f.error.isEmpty(), qPrintable(f.error));
    QCOMPARE(f.grid.size(), 4);
    QCOMPARE(label(f, 0, 0), QStringLiteral("10"));
    QCOMPARE(label(f, 1, 0), QStringLiteral("-2+2i"));
    QCOMPARE(label(f, 2, 0), QStringLiteral("-2"));
    QCOMPARE(label(f, 3, 0), QStringLiteral("-2-2i"));
    // The inverse of those texts is the data.
    Workbook back;
    back.addSheet(QStringLiteral("S"));
    for (int i = 0; i < 4; ++i) {
        back.setCellValue(0, at(i, 0), f.grid.at(i).first());
    }
    p.inverse = true;
    const Output inverse = run(Tool::FourierAnalysis, back, 0, p);
    QVERIFY2(inverse.error.isEmpty(), qPrintable(inverse.error));
    for (int i = 0; i < 4; ++i) {
        QCOMPARE(label(inverse, i, 0), QString::number(i + 1));
    }
    // Eight points: the transform of a cosine has two spikes.
    Data cosine({list({1, 0, -1, 0, 1, 0, -1, 0})});
    Params q;
    q.input = col(0, 0, 7);
    const Output c = run(Tool::FourierAnalysis, cosine.book, 0, q);
    QCOMPARE(label(c, 0, 0), QStringLiteral("0"));
    QCOMPARE(label(c, 2, 0), QStringLiteral("4"));
    QCOMPARE(label(c, 6, 0), QStringLiteral("4"));
    // A length that is not a power of two is refused.
    Data three({list({1, 2, 3})});
    Params r;
    r.input = col(0, 0, 2);
    QVERIFY(run(Tool::FourierAnalysis, three.book, 0, r).error.contains(QStringLiteral("power of 2")));
}

void CalcToolPakTablesTest::refusalsAndTheWriter()
{
    Data d({QVariantList{1.0, QStringLiteral("x"), 3.0}});
    Params p;
    p.input = col(0, 0, 2);
    QVERIFY(run(Tool::DescriptiveStatistics, d.book, 0, p).error.contains(QStringLiteral("non-numeric")));
    p.input = CellRange{};
    QVERIFY(!run(Tool::DescriptiveStatistics, d.book, 0, p).error.isEmpty());
    QCOMPARE(int(kToolCount), 19);
    QCOMPARE(toolName(Tool::TTestUnequalVariances), QStringLiteral("t-Test: Two-Sample Assuming Unequal Variances"));

    // The writer: static values, blanks left alone, formats applied.
    Data e({list({3, 1, 4, 1, 5})});
    Params q;
    q.input = col(0, 0, 4);
    const Output ranks = run(Tool::RankAndPercentile, e.book, 0, q);
    const CellRange written = writeToolOutput(e.book, 0, at(0, 5), ranks);
    QCOMPARE(written, (CellRange{at(0, 5), at(5, 8)}));
    QCOMPARE(toText(e.book.cellValue(0, 0, 5)), QStringLiteral("Point"));
    QCOMPARE(toNumber(e.book.cellValue(0, 1, 7)).value_or(-1), 1.0); // rank of the largest
    QCOMPARE(e.book.style(e.book.sheetAt(0).styleIdAt(at(1, 8)))->numberFormat, QStringLiteral("0.00%"));
    QVERIFY(e.book.sheetAt(0).cellAt(at(1, 6))->ast == nullptr); // a value, not a formula
}

QTEST_MAIN(CalcToolPakTablesTest)
#include "tst_calc_toolpak_tables.moc"
