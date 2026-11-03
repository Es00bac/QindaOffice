// SPDX-License-Identifier: GPL-3.0-or-later
// M101 (D-117): the distributions, inverses and significance tests added with
// the milestone. functions_m101.tsv (tst_calc_functions) holds the 587 rows
// LibreOffice 25.2 answers as Microsoft documents; this file holds what that
// oracle cannot: Microsoft's printed examples, BINOM.DIST.RANGE (absent from
// LibreOffice), the rows where LibreOffice departs from Microsoft's help
// (legacy names at arguments Microsoft calls #NUM!, degenerate samples, size
// mismatches), the inverse functions deep in the tails against their own
// distributions, large degrees of freedom against 60-digit references, and
// the dynamic-array behaviour of the new functions in a workbook.

#include "eval.h"
#include "formula_completion.h"
#include "parser.h"
#include "workbook.h"

#include <QCoreApplication>
#include <QtTest>

#include <cmath>
#include <limits>

using namespace QindaOffice::Calc;

class CalcStatsTest : public QObject {
    Q_OBJECT
private slots:
    void microsoftsExamples();
    void binomialRange();
    void legacyNamesKeepMicrosoftsRules();
    void degenerateInputsFollowTheHelp();
    void testsAndSampleStatistics();
    void inversesInTheTailsRoundTrip();
    void largeDegreesOfFreedom();
    void modeMultipleAndPopulationDeviations();
    void spillAndLifting();
    void completionNamesTheArguments();
};

namespace {

Workbook &book()
{
    static Workbook wb;
    if (wb.sheetCount() == 0) {
        wb.addSheet(QStringLiteral("Sheet1"));
        const double a[] = {1, 2, 3, 4, 5};
        for (int i = 0; i < 5; ++i) {
            wb.setCellValue(0, {i, 0}, a[i]);
            wb.setCellValue(0, {i, 1}, a[i] * 10);
        }
        wb.setCellValue(0, {0, 2}, Value(QStringLiteral("text")));
        wb.setCellValue(0, {1, 2}, true);
        wb.setCellValue(0, {2, 2}, 6.0);
    }
    return wb;
}

Value eval(const char *expr)
{
    const ParseResult parsed = parseFormula(QString::fromUtf8(expr));
    EvalContext ctx{&book(), 0, {}, {}};
    return parsed.root ? evalNode(parsed.root, ctx) : Value(Err::Name);
}

double number(const char *expr)
{
    const Value v = eval(expr);
    return isNumber(v) ? std::get<double>(v) : std::numeric_limits<double>::quiet_NaN();
}

// |got - want| <= tolerance * max(1, |want|).
bool near(const char *expr, double want, double tolerance = 1e-6)
{
    const double got = number(expr);
    const bool ok = std::abs(got - want) <= tolerance * std::max(1.0, std::abs(want));
    if (!ok) {
        qWarning("%s: got %.15g, want %.15g", expr, got, want);
    }
    return ok;
}

bool isError(const char *expr, Err err)
{
    const Value v = eval(expr);
    const bool ok = std::holds_alternative<Err>(v) && std::get<Err>(v) == err;
    if (!ok) {
        qWarning("%s: got %s, want %s", expr, qPrintable(toText(v)), qPrintable(errText(err)));
    }
    return ok;
}

} // namespace

// The values Microsoft prints beside each function's example.
void CalcStatsTest::microsoftsExamples()
{
    QVERIFY(near("BETA.DIST(2,8,10,TRUE,1,3)", 0.6854706));
    QVERIFY(near("BETA.DIST(2,8,10,FALSE,1,3)", 1.4837646));
    QVERIFY(near("BETA.INV(0.6854706,8,10,1,3)", 2.0, 1e-6));
    QVERIFY(near("CHISQ.DIST(0.5,1,TRUE)", 0.52049988));
    QVERIFY(near("CHISQ.DIST(0.5,1,FALSE)", 0.43939129));
    QVERIFY(near("CHISQ.DIST.RT(0.5,1)", 0.47950012));
    QVERIFY(near("CHISQ.INV(0.93,1)", 3.283020286));
    QVERIFY(near("CHISQ.INV.RT(0.050001,10)", 18.306973));
    QVERIFY(near("CHISQ.TEST({58,35;11,25;10,23},{45.35,47.65;17.56,18.44;16.09,16.91})", 0.000308192, 1e-7));
    QVERIFY(near("CONFIDENCE.T(0.05,1,50)", 0.284196855));
    QVERIFY(near("F.DIST(15.2069,6,4,TRUE)", 0.99, 1e-6));
    QVERIFY(near("F.DIST(15.2069,6,4,FALSE)", 0.0012238, 1e-7));
    QVERIFY(near("F.DIST.RT(15.2069,6,4)", 0.01, 1e-6));
    QVERIFY(near("F.INV(0.01,6,4)", 0.10930991));
    QVERIFY(near("F.INV.RT(0.01,6,4)", 15.20686486));
    QVERIFY(near("F.TEST({6,7,9,15,21},{20,28,31,38,40})", 0.64831785));
    QVERIFY(near("GAMMA.DIST(10.00001131,9,2,TRUE)", 0.068094));
    QVERIFY(near("GAMMA.DIST(10.00001131,9,2,FALSE)", 0.03263913));
    QVERIFY(near("GAMMA.INV(0.068094,9,2)", 10.00001119));
    QVERIFY(near("GAUSS(2)", 0.47724987));
    QVERIFY(near("PHI(0.75)", 0.301137432));
    QVERIFY(near("HYPGEOM.DIST(1,4,8,20,TRUE)", 0.4654, 1e-4));
    QVERIFY(near("HYPGEOM.DIST(1,4,8,20,FALSE)", 0.3633, 1e-4));
    QVERIFY(near("LOGNORM.DIST(4,3.5,1.2,TRUE)", 0.0390836));
    QVERIFY(near("LOGNORM.DIST(4,3.5,1.2,FALSE)", 0.0176176));
    QVERIFY(near("LOGNORM.INV(0.039084,3.5,1.2)", 4.0000252));
    QVERIFY(near("NEGBINOM.DIST(10,5,0.25,TRUE)", 0.3135141));
    QVERIFY(near("NEGBINOM.DIST(10,5,0.25,FALSE)", 0.0550487));
    QVERIFY(near("T.DIST(60,1,TRUE)", 0.99469533));
    QVERIFY(near("T.DIST(8,3,FALSE)", 0.00073691, 1e-7));
    QVERIFY(near("T.DIST.2T(1.959999998,60)", 0.054645));
    QVERIFY(near("T.DIST.RT(1.959999998,60)", 0.027322, 1e-6));
    QVERIFY(near("T.INV(0.75,2)", 0.8164966));
    QVERIFY(near("T.INV.2T(0.546449,60)", 0.606533));
    QVERIFY(near("T.TEST({3,4,5,8,9,1,2,4,5},{6,19,3,2,14,4,5,17,1},2,1)", 0.196016, 1e-6));
    QVERIFY(near("Z.TEST({3,6,7,8,6,5,4,2,1,9},4)", 0.090574));
    QVERIFY(near("Z.TEST({3,6,7,8,6,5,4,2,1,9},6)", 0.863043));
    QVERIFY(near("WEIBULL.DIST(105,20,100,TRUE)", 0.929581));
    QVERIFY(near("WEIBULL.DIST(105,20,100,FALSE)", 0.035589));
    QVERIFY(near("PROB({0,1,2,3},{0.2,0.3,0.1,0.4},2)", 0.1));
    QVERIFY(near("PROB({0,1,2,3},{0.2,0.3,0.1,0.4},1,3)", 0.8));
    QVERIFY(near("STEYX({2,3,9,1,8,7,5},{6,5,11,7,5,4,4})", 3.305719));
    QVERIFY(near("BINOM.INV(6,0.5,0.75)", 4.0));
}

// BINOM.DIST.RANGE: LibreOffice 25.2 has no such function, so everything is
// worked from Microsoft's help and the identities of the binomial law.
void CalcStatsTest::binomialRange()
{
    QVERIFY(near("BINOM.DIST.RANGE(60,0.75,48)", 0.084, 1e-3));      // Microsoft: 0.084
    QVERIFY(near("BINOM.DIST.RANGE(60,0.75,45,50)", 0.524, 1e-3));   // Microsoft: 0.524
    QVERIFY(near("BINOM.DIST.RANGE(60,0.75,48)", number("BINOM.DIST(48,60,0.75,FALSE)"), 1e-12));
    QVERIFY(near("BINOM.DIST.RANGE(60,0.75,45,50)",
                 number("BINOM.DIST(50,60,0.75,TRUE)") - number("BINOM.DIST(44,60,0.75,TRUE)"), 1e-12));
    QVERIFY(near("BINOM.DIST.RANGE(10,0.5,0,10)", 1.0, 1e-14));
    QVERIFY(near("BINOM.DIST.RANGE(10,0.5,5,5)", 252.0 / 1024.0, 1e-14));
    QVERIFY(near("BINOM.DIST.RANGE(60.9,0.75,48.9)", number("BINOM.DIST.RANGE(60,0.75,48)"), 1e-14)); // truncated
    QVERIFY(near("BINOM.DIST.RANGE(50,0,0,0)", 1.0, 1e-14));
    QVERIFY(near("BINOM.DIST.RANGE(50,1,50)", 1.0, 1e-14));
    // A range too wide to sum (the identity route), and one deep in a tail.
    QVERIFY(near("BINOM.DIST.RANGE(100000000,0.5,49990000,50010000)", 0.9545105, 1e-6));
    QVERIFY(std::abs(number("BINOM.DIST.RANGE(1000,0.5,900,910)") / 6.70171778989675e-162 - 1.0) < 1e-9);
    QVERIFY(isError("BINOM.DIST.RANGE(60,0.75,61)", Err::Num));
    QVERIFY(isError("BINOM.DIST.RANGE(60,0.75,-1)", Err::Num));
    QVERIFY(isError("BINOM.DIST.RANGE(60,1.75,3)", Err::Num));
    QVERIFY(isError("BINOM.DIST.RANGE(-1,0.5,0)", Err::Num));
    QVERIFY(isError("BINOM.DIST.RANGE(60,0.75,50,45)", Err::Num));
    QVERIFY(isError("BINOM.DIST.RANGE(60,0.75,45,61)", Err::Num));
    QVERIFY(isError("BINOM.DIST.RANGE(60,\"x\",3)", Err::Value));
    // The round trip BINOM.INV(BINOM.DIST(k)) answers k (LibreOffice answers k + 1).
    QCOMPARE(eval("BINOM.INV(20,0.5,BINOM.DIST(7,20,0.5,TRUE))"), Value(7.0));
    QCOMPARE(eval("BINOM.INV(20,0.5,BINOM.DIST(12,20,0.5,TRUE))"), Value(12.0));
    QCOMPARE(eval("CRITBINOM(20,0.5,BINOM.DIST(7,20,0.5,TRUE))"), Value(7.0));
    QCOMPARE(eval("BINOM.INV(1000000000,0.001,0.5)"), Value(1000000.0));
}

// The pre-2010 names keep Microsoft's rules for the same arguments: where the
// 2010 function and LibreOffice's legacy one differ, the help decides.
void CalcStatsTest::legacyNamesKeepMicrosoftsRules()
{
    QVERIFY(isError("BETADIST(1.5,2,3)", Err::Num));      // x > B
    QVERIFY(isError("BETADIST(0.4,2,3,1,1)", Err::Num));  // A = B
    QVERIFY(isError("CHIDIST(-1,2)", Err::Num));
    QVERIFY(isError("GAMMADIST(-1,9,2,TRUE)", Err::Num));
    QVERIFY(isError("LOGNORMDIST(-1,3.5,1.2)", Err::Num));
    QVERIFY(isError("LOGNORM.DIST(-1,3.5,1.2,TRUE)", Err::Num));
    QVERIFY(isError("LOGNORM.DIST(0,3.5,1.2,TRUE)", Err::Num)); // x <= 0
    QVERIFY(isError("NEGBINOMDIST(-1,5,0.25)", Err::Num));
    QVERIFY(near("NEGBINOMDIST(0,1,0.25)", 0.25, 1e-14));
    QVERIFY(isError("TDIST(-1,60,2)", Err::Num));
    QVERIFY(isError("TDIST(1,60,3)", Err::Num));
    QVERIFY(near("TDIST(1.959999998,60,1)", number("T.DIST.RT(1.959999998,60)"), 1e-14));
    QVERIFY(near("TDIST(1.959999998,60,2)", number("T.DIST.2T(1.959999998,60)"), 1e-14));
    QVERIFY(near("TINV(0.05,10)", number("T.INV.2T(0.05,10)"), 1e-14)); // TINV is two-tailed
    QVERIFY(near("TINV(0.05,10)", 2.228139, 1e-6));
    QVERIFY(near("CHIDIST(3,4)", number("CHISQ.DIST.RT(3,4)"), 1e-14));
    QVERIFY(near("FDIST(2.5,3,40)", number("F.DIST.RT(2.5,3,40)"), 1e-14));
    QVERIFY(near("BETADIST(0.4,2,3)", number("BETA.DIST(0.4,2,3,TRUE)"), 1e-14));
    QVERIFY(near("LOGINV(0.2,1,0.5)", number("LOGNORM.INV(0.2,1,0.5)"), 1e-14));
    QVERIFY(near("HYPGEOMDIST(1,4,8,20)", number("HYPGEOM.DIST(1,4,8,20,FALSE)"), 1e-14));
    QVERIFY(near("WEIBULL(3,1.5,2,TRUE)", number("WEIBULL.DIST(3,1.5,2,TRUE)"), 1e-14));
    QVERIFY(near("TTEST({3,4,5,8,9},{6,19,3,2,14},2,2)", number("T.TEST({3,4,5,8,9},{6,19,3,2,14},2,2)"), 1e-14));
    QVERIFY(near("ZTEST({3,6,7,8},5)", number("Z.TEST({3,6,7,8},5)"), 1e-14));
    QVERIFY(near("FTEST({1,2,4},{3,9,12})", number("F.TEST({1,2,4},{3,9,12})"), 1e-14));
    QVERIFY(near("CHITEST({1,2,3},{2,2,2})", number("CHISQ.TEST({1,2,3},{2,2,2})"), 1e-14));
    QVERIFY(near("CHIINV(0.05,3)", number("CHISQ.INV.RT(0.05,3)"), 1e-14));
    QVERIFY(near("FINV(0.05,3,10)", number("F.INV.RT(0.05,3,10)"), 1e-14));
    QVERIFY(near("GAMMAINV(0.3,2,2)", number("GAMMA.INV(0.3,2,2)"), 1e-14));
    QVERIFY(near("BETAINV(0.3,2,2)", number("BETA.INV(0.3,2,2)"), 1e-14));
    // A call with the wrong number of arguments is #VALUE!, as for every function.
    QVERIFY(isError("TDIST(1,60)", Err::Value));
    QVERIFY(isError("LOGNORMDIST(1,0,1,TRUE)", Err::Value));
}

// Degenerate arguments: Microsoft's help where it speaks, the mathematical
// answer (or #NUM! when it is not a finite number) where it does not.
void CalcStatsTest::degenerateInputsFollowTheHelp()
{
    QVERIFY(isError("HYPGEOM.DIST(0,1,1,1,FALSE)", Err::Num));  // below max(0, n - N + K)
    QVERIFY(isError("HYPGEOM.DIST(1,4,0,20,FALSE)", Err::Num)); // population_s <= 0
    QVERIFY(isError("BETA.INV(0,2,3)", Err::Num));              // probability <= 0
    QVERIFY(near("BETA.INV(1,2,3)", 1.0, 1e-14));
    QVERIFY(near("BETA.INV(1,2,3,10,20)", 20.0, 1e-14));
    QVERIFY(near("CHISQ.DIST(0,2,FALSE)", 0.5, 1e-14));         // density at 0 is finite for 2 df
    QVERIFY(near("CHISQ.DIST(0,3,FALSE)", 0.0, 1e-14));
    QVERIFY(isError("CHISQ.DIST(0,1,FALSE)", Err::Num));        // infinite
    QVERIFY(isError("F.DIST(0,1,4,FALSE)", Err::Num));
    QVERIFY(near("F.DIST(0,2,4,FALSE)", 1.0, 1e-14));
    QVERIFY(near("F.INV(0,6,4)", 0.0, 1e-14));
    QVERIFY(isError("F.INV(1,6,4)", Err::Num));
    QVERIFY(near("F.INV.RT(1,6,4)", 0.0, 1e-14));
    QVERIFY(isError("F.INV.RT(0,6,4)", Err::Num));
    QVERIFY(isError("GAMMA.DIST(0,0.5,2,FALSE)", Err::Div0));   // x^(alpha-1) at 0
    QVERIFY(near("GAMMA.DIST(0,1,2,FALSE)", 0.5, 1e-14));
    QVERIFY(isError("WEIBULL.DIST(0,0.5,100,FALSE)", Err::Num));
    QVERIFY(near("WEIBULL.DIST(0,1,100,FALSE)", 0.01, 1e-14));
    QVERIFY(isError("BETA.DIST(0,0.5,3,FALSE)", Err::Num));
    QVERIFY(isError("T.INV(1,5)", Err::Num));
    QVERIFY(near("T.INV.2T(1,5)", 0.0, 1e-14));
    QVERIFY(near("T.INV(0.5,5)", 0.0, 1e-14));
    QVERIFY(isError("T.DIST(1,0.9,TRUE)", Err::Num));           // df truncates to 0
    QVERIFY(near("T.DIST(1,1.9,TRUE)", 0.75, 1e-14));           // ... and 1.9 to 1 (Cauchy)
    QVERIFY(isError("CONFIDENCE.T(0.05,1,1)", Err::Div0));
    QVERIFY(isError("CONFIDENCE.T(0.05,1,0)", Err::Num));
    // Arguments that are not numbers.
    QVERIFY(isError("T.DIST(\"a\",5,TRUE)", Err::Value));
    QVERIFY(isError("T.DIST(1,5,\"maybe\")", Err::Value));
    QVERIFY(isError("T.DIST(1/0,5,TRUE)", Err::Div0));          // the first error wins
    QVERIFY(near("T.DIST(\"1.5\",5,TRUE)", number("T.DIST(1.5,5,TRUE)"), 1e-14)); // numeric text
}

void CalcStatsTest::testsAndSampleStatistics()
{
    // CHISQ.TEST: r = c = 1 is not allowed, a different size is #N/A, a zero expected is #DIV/0!.
    QVERIFY(isError("CHISQ.TEST({5},{4})", Err::NA));
    QVERIFY(isError("CHISQ.TEST({1,2,3},{2,2})", Err::NA));
    QVERIFY(isError("CHISQ.TEST({1,2,3,4},{2,2;2,2})", Err::NA));
    QVERIFY(isError("CHISQ.TEST({1,2,3},{2,0,2})", Err::Div0));
    QVERIFY(near("CHISQ.TEST({1,2,3},{2,2,2})", std::exp(-0.5), 1e-12)); // chi-square 1 with 2 df
    // F.TEST: fewer than two points or a zero variance is #DIV/0!.
    QVERIFY(isError("F.TEST({1,2,3},{4,4,4})", Err::Div0));
    QVERIFY(isError("F.TEST({1},{2,3})", Err::Div0));
    QVERIFY(near("F.TEST({1,2,3},{4,5,\"x\"})", number("F.TEST({1,2,3},{4,5})"), 1e-14)); // text is ignored
    // T.TEST: paired samples of different sizes are #N/A; tails and type are checked.
    QVERIFY(isError("T.TEST({3,4,5,8,9,1,2,4,5},{6,19,3,2,14,4,5},2,1)", Err::NA));
    QVERIFY(isError("T.TEST({1,2,3},{1,2,3},2,1)", Err::Div0));       // no spread in the differences
    QVERIFY(isError("T.TEST({1,1,1},{2,2,2},2,2)", Err::Div0));
    QVERIFY(isError("T.TEST({1},{2,3},2,2)", Err::Div0));
    QVERIFY(isError("T.TEST({1,2,3},{4,5,6},3,2)", Err::Num));
    QVERIFY(isError("T.TEST({1,2,3},{4,5,6},2,4)", Err::Num));
    QVERIFY(near("T.TEST({1,2,3},{4,5,6},1,2)", 0.5 * number("T.TEST({1,2,3},{4,5,6},2,2)"), 1e-14));
    // Z.TEST with one point and a given sigma is defined; without one it is #DIV/0!.
    QVERIFY(near("Z.TEST({3},4,1)", 0.841344746068543, 1e-12));
    QVERIFY(isError("Z.TEST({3},4)", Err::Div0));
    QVERIFY(isError("Z.TEST({5,5,5},4)", Err::Div0));
    QVERIFY(isError("Z.TEST({3,6,7},4,0)", Err::Num));
    QVERIFY(isError("Z.TEST(\"x\",4)", Err::Value));
    // PROB: probabilities that do not add up to 1, or lie outside [0, 1], are #NUM!; sizes must agree.
    QVERIFY(isError("PROB({0,1,2,3},{0.2,0.3,0.1,0.5},1,3)", Err::Num));
    QVERIFY(isError("PROB({0,1,2,3},{0.2,0.3,0.1,-0.4},1,3)", Err::Num));
    QVERIFY(isError("PROB({0,1,2,3},{0.2,0.3,0.1},1)", Err::NA));
    QVERIFY(near("PROB({0,1,2,3},{0.2,0.3,0.1,0.4},3,1)", 0.0, 1e-14)); // an empty interval
    QVERIFY(near("PROB({0,1,2,3},{0.5,0.5,0,0},0,3)", 1.0, 1e-14));      // a zero probability is accepted
    // STEYX: fewer than three pairs or a constant x is #DIV/0!, unequal sizes #N/A.
    QVERIFY(isError("STEYX({1,2},{1,2})", Err::Div0));
    QVERIFY(isError("STEYX({1,2,3},{1,1,1})", Err::Div0));
    QVERIFY(isError("STEYX({1,2,3},{1,2})", Err::NA));
    QVERIFY(near("STEYX({1,2,3,4,5},{2,4,6,8,10})", 0.0, 1e-12));
    // Hand-worked: the same data as the regression example in tst_calc_regression.
    QVERIFY(near("STEYX({1,3,2,5,4},{1,2,3,4,5})", std::sqrt(3.6 / 3.0), 1e-12));
}

// Each inverse put back through its own distribution, far out in the tails
// where subtracting from 1 would lose every digit.
void CalcStatsTest::inversesInTheTailsRoundTrip()
{
    QVERIFY(near("T.DIST.2T(T.INV.2T(1E-12,10),10)", 1e-12, 1e-9 * 1e-12));
    QVERIFY(near("T.INV.2T(1E-12,10)", 43.4569045138876, 1e-11));
    QVERIFY(near("CHISQ.DIST.RT(CHISQ.INV.RT(1E-15,3),3)", 1e-15, 1e-9 * 1e-15));
    QVERIFY(near("CHISQ.INV.RT(1E-15,3)", 72.9425178414428, 1e-11));
    QVERIFY(near("F.DIST.RT(F.INV.RT(1E-9,4,9),4,9)", 1e-9, 1e-9 * 1e-9));
    QVERIFY(near("GAMMA.DIST(GAMMA.INV(1E-12,0.3,2),0.3,2,TRUE)", 1e-12, 1e-9 * 1e-12));
    QVERIFY(near("BETA.DIST(BETA.INV(1E-10,0.5,0.5),0.5,0.5,TRUE)", 1e-10, 1e-9 * 1e-10));
    QVERIFY(near("T.DIST(T.INV(1E-8,3),3,TRUE)", 1e-8, 1e-9 * 1e-8));
    QVERIFY(near("CHISQ.DIST(CHISQ.INV(1-1E-9,5),5,TRUE)", 1 - 1e-9, 1e-12));
    QVERIFY(near("CHISQ.INV(1-1E-9,5)", number("CHISQ.INV.RT(1E-9,5)"), 1e-7)); // 1-1E-9 is rounded to 1e-16
    for (const char *expr : {"T.INV(0.9999,2.9)", "F.INV(0.3,7,3)", "GAMMA.INV(0.77,0.2,5)", "BETA.INV(0.11,3,0.4)",
                              "CHISQ.INV(0.42,17)", "LOGNORM.INV(0.9,1,2)"}) {
        QVERIFY2(std::isfinite(number(expr)), expr);
    }
    QVERIFY(near("T.DIST(T.INV(0.9999,2.9),2.9,TRUE)", 0.9999, 1e-12)); // df truncates to 2 both times
}

// Degrees of freedom up to 10^10 are legal in Excel. References computed with
// 60 significant digits (incomplete beta / gamma series in Decimal).
void CalcStatsTest::largeDegreesOfFreedom()
{
    QVERIFY(near("T.DIST.RT(1.96,10000)", 0.0250117601159165, 1e-12));
    QVERIFY(near("T.DIST.RT(1.96,100000)", 0.0249992815971508, 1e-11));
    QVERIFY(near("T.DIST.RT(1.96,1000000)", 0.0249980337926349, 1e-10));
    QVERIFY(near("T.DIST.RT(1.96,10000000000)", 0.0249978951620849, 2e-8));
    QVERIFY(near("CHISQ.DIST.RT(1001500,1000000)", 0.144435485995350, 1e-12));
    QVERIFY(near("CHISQ.DIST.RT(100150,100000)", 0.368159030111846, 1e-12));
    QVERIFY(near("GAMMA.DIST(1000500,1000000,1,TRUE)", 0.691550475771497, 1e-12));
    QVERIFY(near("GAMMA.DIST(100000,100000,1,TRUE)", 0.500420522110365, 1e-11));
    QVERIFY(near("BETA.DIST(0.5,100000,100000,TRUE)", 0.5, 1e-11));
    QVERIFY(near("BINOM.DIST.RANGE(1000000,0.5,0,500000)", number("BINOM.DIST(500000,1000000,0.5,TRUE)"), 1e-9));
    QVERIFY(near("NEGBINOM.DIST(500000,500000,0.5,TRUE)", 0.500398942180666, 1e-11));
    QVERIFY(near("T.INV.2T(0.05,10000000000)", 1.95996398491598, 1e-8));
    QVERIFY(isError("T.DIST(1,10000000001,TRUE)", Err::Num));
    QVERIFY(isError("CHISQ.INV(0.5,10000000000)", Err::Num));
}

void CalcStatsTest::modeMultipleAndPopulationDeviations()
{
    Workbook wb;
    wb.addSheet(QStringLiteral("S"));
    const auto grid = [&wb](const char *expr) {
        const ParseResult parsed = parseFormula(QString::fromUtf8(expr));
        EvalContext ctx{&wb, 0, {}, {}};
        ctx.mode = ArrayMode::Dynamic;
        return evalArg(parsed.root, ctx);
    };
    // MODE.MULT: every most frequent value, in order of first appearance, as a column.
    const auto a = grid("MODE.MULT({1,2,3,3,2,5})");
    const auto *array = std::get_if<ArrayValue>(&a);
    QVERIFY(array != nullptr);
    QCOMPARE(array->rows, 2);
    QCOMPARE(array->cols, 1);
    QCOMPARE(array->cells.at(0), Value(2.0));
    QCOMPARE(array->cells.at(1), Value(3.0));
    const auto b = grid("MODE.MULT(7,3,7,1,7,3,3)");
    QCOMPARE(std::get<ArrayValue>(b).cells, (QVector<Value>{Value(7.0), Value(3.0)}));
    QVERIFY(isError("MODE.MULT({1,2,3})", Err::NA));
    QCOMPARE(std::get<ArrayValue>(grid("MODE.MULT({4,4,9})")).cells, (QVector<Value>{Value(4.0)}));
    // STDEVPA / VARPA / STDEVA / VARA: A1:A5 holds 1..5; C1:C3 holds text, TRUE, 6.
    QVERIFY(near("VARPA(A1:A5)", 2.0, 1e-14));
    QVERIFY(near("STDEVPA(A1:A5)", std::sqrt(2.0), 1e-14));
    QVERIFY(near("VARPA(C1:C3)", (0 + 1 + 36) / 3.0 - std::pow(7.0 / 3.0, 2), 1e-12)); // text 0, TRUE 1
    QVERIFY(near("VARPA(5)", 0.0, 1e-14));
    QVERIFY(near("VARPA(5,6)", 0.25, 1e-14));
    QVERIFY(near("VARPA(TRUE,2)", 0.25, 1e-14));
    QVERIFY(near("VARPA(\"3\",4)", 0.25, 1e-14)); // a typed number-text counts as the number
    QVERIFY(isError("VARPA(\"x\",4)", Err::Value));
    QVERIFY(near("VARA(5,6)", 0.5, 1e-14));
    QVERIFY(near("STDEVA(A1:A5,B1:B5)", number("STDEV.S(A1:B5)"), 1e-12));
    QVERIFY(isError("STDEVA(7)", Err::Div0));
    QVERIFY(isError("VARPA(D1:D2)", Err::Div0)); // blank cells are skipped: nothing left
}

// The new functions are dynamic-array citizens: a function taking one value
// from a range is lifted over it, an array result spills below its anchor.
void CalcStatsTest::spillAndLifting()
{
    Workbook wb;
    wb.addSheet(QStringLiteral("S"));
    for (int i = 0; i < 4; ++i) {
        wb.setCellValue(0, {i, 0}, double(i + 1));
    }
    QVERIFY(wb.setCellInput(0, {0, 2}, QStringLiteral("=T.DIST(A1:A4,10,TRUE)")));
    const char *scalar[] = {"T.DIST(1,10,TRUE)", "T.DIST(2,10,TRUE)", "T.DIST(3,10,TRUE)", "T.DIST(4,10,TRUE)"};
    for (int i = 0; i < 4; ++i) {
        const Value v = wb.cellValue(0, i, 2);
        QVERIFY(isNumber(v));
        QVERIFY2(std::abs(std::get<double>(v) - number(scalar[i])) < 1e-15, qPrintable(toText(v)));
    }
    QVERIFY(std::abs(std::get<double>(wb.cellValue(0, 0, 2)) - 0.8295534) < 1e-6); // Student's t table, 10 df
    // The spill follows its input.
    QVERIFY(wb.setCellInput(0, {3, 0}, QStringLiteral("0")));
    QCOMPARE(wb.cellValue(0, 3, 2), Value(0.5));
    // Lifting across two arguments: BETA.INV over probabilities and shapes.
    QVERIFY(wb.setCellInput(0, {0, 4}, QStringLiteral("=BETA.INV({0.25;0.5;0.75},2,3)")));
    QVERIFY(isNumber(wb.cellValue(0, 2, 4)));
    QVERIFY(isBlank(wb.cellValue(0, 3, 4)));
    // MODE.MULT spills vertically.
    QVERIFY(wb.setCellInput(0, {0, 6}, QStringLiteral("=MODE.MULT({1,2,2,3,3})")));
    QCOMPARE(wb.cellValue(0, 0, 6), Value(2.0));
    QCOMPARE(wb.cellValue(0, 1, 6), Value(3.0));
    QVERIFY(isBlank(wb.cellValue(0, 2, 6)));
}

// The formula bar offers the new functions with Excel's argument names.
void CalcStatsTest::completionNamesTheArguments()
{
    QCOMPARE(functionSignature(QStringLiteral("T.DIST")), QStringLiteral("T.DIST(x, deg_freedom, cumulative)"));
    QCOMPARE(functionSignature(QStringLiteral("BETA.INV")),
             QStringLiteral("BETA.INV(probability, alpha, beta, [A], [B])"));
    QCOMPARE(functionSignature(QStringLiteral("LINEST")),
             QStringLiteral("LINEST(known_ys, [known_xs], [const], [stats])"));
    QCOMPARE(functionSignature(QStringLiteral("FORECAST.ETS")),
             QStringLiteral("FORECAST.ETS(target_date, values, timeline, [seasonality], [data_completion], [aggregation])"));
    QCOMPARE(functionSignature(QStringLiteral("TDIST")), QStringLiteral("TDIST(x, deg_freedom, tails)"));
    Workbook wb;
    wb.addSheet(QStringLiteral("S"));
    const CompletionContext c = formulaCompletions(wb, 0, {0, 0}, QStringLiteral("=FORECAST.ETS"), 13);
    QStringList labels;
    for (const Completion &entry : c.entries) {
        labels.append(entry.label);
    }
    for (const char *name : {"FORECAST.ETS", "FORECAST.ETS.CONFINT", "FORECAST.ETS.SEASONALITY", "FORECAST.ETS.STAT"}) {
        QVERIFY2(labels.contains(QString::fromLatin1(name)), name);
    }
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication app(argc, argv);
    CalcStatsTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_stats.moc"
