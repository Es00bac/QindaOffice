// SPDX-License-Identifier: GPL-3.0-or-later
// M101 (D-117): LINEST, LOGEST, TREND and GROWTH. Expectations are Microsoft's
// printed example (the 11-building assessed-value regression; its 25 numbers
// are checked against the digits Microsoft prints), values worked by hand for
// a five-point regression, exact-arithmetic references (Python Fractions) for
// the rest, and Excel's rules for collinear columns, shapes and errors.
// LibreOffice 25.2 returns #VALUE! for collinear columns, so those rows
// follow Microsoft's help instead (docs/qindacalc.md, "M101 statistics").

#include "eval.h"
#include "parser.h"
#include "workbook.h"

#include <QCoreApplication>
#include <QtTest>

#include <cmath>

using namespace QindaOffice::Calc;

class CalcRegressionTest : public QObject {
    Q_OBJECT
private slots:
    void linestReproducesMicrosoftsExample();
    void simpleRegressionByHand();
    void noInterceptUsesUncenteredSums();
    void collinearColumnsAreDropped();
    void logestAndGrowth();
    void shapesOfTheResults();
    void errorsAndRefusals();
    void spilledInTheSheet();
    void legacyFormulaShowsTheFirstElement();
};

namespace {

Workbook &book()
{
    static Workbook wb;
    if (wb.sheetCount() == 0) {
        wb.addSheet(QStringLiteral("Sheet1"));
        wb.setCellValue(0, {0, 0}, 1.0);
        wb.setCellValue(0, {1, 0}, Value(QStringLiteral("text")));
        wb.setCellValue(0, {2, 0}, 3.0);
        wb.setCellValue(0, {0, 1}, 1.0);
        wb.setCellValue(0, {1, 1}, 2.0);
        wb.setCellValue(0, {2, 1}, 3.0);
    }
    return wb;
}

ArrayValue grid(const char *expr)
{
    const ParseResult parsed = parseFormula(QString::fromUtf8(expr));
    EvalContext ctx{&book(), 0, {}, {}};
    ctx.mode = ArrayMode::Dynamic;
    const Arg result = parsed.root ? evalArg(parsed.root, ctx) : Arg(Value(Err::Name));
    if (const auto *array = std::get_if<ArrayValue>(&result)) {
        return *array;
    }
    ArrayValue single;
    single.rows = 1;
    single.cols = 1;
    single.cells = {std::get<Value>(result)};
    return single;
}

double at(const ArrayValue &a, int row, int col)
{
    const Value &v = a.cells.at(row * a.cols + col);
    return isNumber(v) ? std::get<double>(v) : std::numeric_limits<double>::quiet_NaN();
}

bool isNA(const ArrayValue &a, int row, int col)
{
    const Value &v = a.cells.at(row * a.cols + col);
    return std::holds_alternative<Err>(v) && std::get<Err>(v) == Err::NA;
}

bool isErrorValue(const char *expr, Err err)
{
    const ArrayValue a = grid(expr);
    const bool ok = a.cells.size() == 1 && std::holds_alternative<Err>(a.cells.first())
        && std::get<Err>(a.cells.first()) == err;
    if (!ok) {
        qWarning("%s: got %s", expr, qPrintable(a.cells.isEmpty() ? QString() : toText(a.cells.first())));
    }
    return ok;
}

// |got - want| <= relative * max(|want|, 1e-300), 0 meaning exactly 0 within 1e-12.
bool same(double got, double want, double relative = 1e-9)
{
    return want == 0.0 ? std::abs(got) < 1e-12 : std::abs(got - want) <= relative * std::abs(want);
}

} // namespace

// Microsoft's LINEST example: assessed value against floor area, offices,
// entrances and age of eleven buildings. The help prints every number below.
void CalcRegressionTest::linestReproducesMicrosoftsExample()
{
    const ArrayValue r = grid(
        "LINEST({142000;144000;151000;150000;139000;169000;126000;142900;163000;169000;149000},"
        "{2310,2,2,20;2333,2,2,12;2356,3,1.5,33;2379,3,2,43;2402,2,3,53;2425,4,2,23;2448,2,1.5,99;"
        "2471,2,2,34;2494,3,3,23;2517,4,4,55;2540,2,3,22},TRUE,TRUE)");
    QCOMPARE(r.rows, 5);
    QCOMPARE(r.cols, 5);
    const double row1[] = {-234.2371645, 2553.21066, 12529.76817, 27.64138737, 52317.83051};
    const double row2[] = {13.26801148, 530.6691519, 400.0668382, 5.429374042, 12237.3616};
    for (int c = 0; c < 5; ++c) {
        QVERIFY2(same(at(r, 0, c), row1[c], 1e-9), qPrintable(QString::number(at(r, 0, c), 'g', 12)));
        QVERIFY2(same(at(r, 1, c), row2[c], 1e-9), qPrintable(QString::number(at(r, 1, c), 'g', 12)));
    }
    QVERIFY(same(at(r, 2, 0), 0.996747993, 1e-9));
    QVERIFY(same(at(r, 2, 1), 970.5784629, 1e-9));
    QVERIFY(same(at(r, 3, 0), 459.7536742, 1e-9));
    QCOMPARE(at(r, 3, 1), 6.0);
    QVERIFY(same(at(r, 4, 0), 1732393319.0, 1e-9));
    QVERIFY(same(at(r, 4, 1), 5652135.316, 1e-9));
    for (int c = 2; c < 5; ++c) {
        for (int row = 2; row < 5; ++row) {
            QVERIFY(isNA(r, row, c)); // the cells with no value are #N/A
        }
    }
    // The other example in the help: {1,9,5,7} on {0,4,2,3} gives slope 2, intercept 1.
    const ArrayValue s = grid("LINEST({1,9,5,7},{0,4,2,3})");
    QCOMPARE(s.rows, 1);
    QCOMPARE(s.cols, 2);
    QVERIFY(same(at(s, 0, 0), 2.0) && same(at(s, 0, 1), 1.0));
}

// y = 1, 3, 2, 5, 4 on x = 1 .. 5: slope 8/10, intercept 3 - 0.8 * 3, and every
// statistic from sums of squares worked by hand.
void CalcRegressionTest::simpleRegressionByHand()
{
    const ArrayValue r = grid("LINEST({1;3;2;5;4},{1;2;3;4;5},TRUE,TRUE)");
    QVERIFY(same(at(r, 0, 0), 0.8) && same(at(r, 0, 1), 0.6));
    QVERIFY(same(at(r, 1, 0), std::sqrt(3.6 / 3.0 / 10.0))); // se_y / sqrt(Sxx)
    QVERIFY(same(at(r, 1, 1), std::sqrt(3.6 / 3.0 * (1.0 / 5.0 + 9.0 / 10.0))));
    QVERIFY(same(at(r, 2, 0), 6.4 / 10.0));                   // r2 = SSreg / SStotal
    QVERIFY(same(at(r, 2, 1), std::sqrt(1.2)));               // se_y = sqrt(SSresid / df)
    QVERIFY(same(at(r, 3, 0), 6.4 / 1.2));                    // F = (SSreg / 1) / (SSresid / 3)
    QCOMPARE(at(r, 3, 1), 3.0);
    QVERIFY(same(at(r, 4, 0), 6.4) && same(at(r, 4, 1), 3.6));
    // Fewer rows than coefficients leave no degrees of freedom: standard errors, se_y and F are #NUM!.
    const ArrayValue exact = grid("LINEST({1;2},{1;2},TRUE,TRUE)");
    QVERIFY(same(at(exact, 0, 0), 1.0) && same(at(exact, 0, 1), 0.0));
    QCOMPARE(at(exact, 3, 1), 0.0);
    QVERIFY(std::isnan(at(exact, 1, 0)) && std::isnan(at(exact, 3, 0)));
    // A y that does not vary: slope 0, r2 = 1.
    const ArrayValue flat = grid("LINEST({3;3;3;3},{1;2;3;4},TRUE,TRUE)");
    QVERIFY(same(at(flat, 0, 0), 0.0) && same(at(flat, 0, 1), 3.0) && same(at(flat, 2, 0), 1.0));
    // x left out is {1, 2, 3, ...}.
    const ArrayValue implicit = grid("LINEST({3;5;4;8})");
    QVERIFY(same(at(implicit, 0, 0), 1.4) && same(at(implicit, 0, 1), 1.5));
    // Two variables, y in a row: x holds one row per variable.
    const ArrayValue two = grid("LINEST({1,3,2,5,4},{1,2,3,4,5;5,3,1,2,4},TRUE,TRUE)");
    QCOMPARE(two.cols, 3);
    QVERIFY(same(at(two, 0, 0), -0.06593406593406593) && same(at(two, 0, 1), 0.7802197802197802));
    QVERIFY(same(at(two, 0, 2), 0.857142857142857));
    QCOMPARE(at(two, 3, 1), 2.0);
}

// With const FALSE the line goes through the origin: b is 0 with no standard
// error, and r2 and F compare against the sum of y squared, not about the mean.
void CalcRegressionTest::noInterceptUsesUncenteredSums()
{
    const ArrayValue r = grid("LINEST({1;3;2;5;4},{1;2;3;4;5},FALSE,TRUE)");
    const double slope = 53.0 / 55.0;                // Sum xy / Sum x^2
    const double residual = 55.0 - 53.0 * 53.0 / 55.0;
    QVERIFY(same(at(r, 0, 0), slope));
    QCOMPARE(at(r, 0, 1), 0.0);
    QVERIFY(same(at(r, 1, 0), std::sqrt(residual / 4.0 / 55.0)));
    QVERIFY(isNA(r, 1, 1));
    QVERIFY(same(at(r, 2, 0), (55.0 - residual) / 55.0));
    QVERIFY(same(at(r, 3, 0), (55.0 - residual) / (residual / 4.0)));
    QCOMPARE(at(r, 3, 1), 4.0);
    QVERIFY(same(at(r, 4, 0), 55.0 - residual) && same(at(r, 4, 1), residual));
    // const given as 0 is the same as FALSE; omitted (or blank) is TRUE.
    QVERIFY(same(at(grid("LINEST({1;3;2;5;4},{1;2;3;4;5},0)"), 0, 1), 0.0));
    QVERIFY(same(at(grid("LINEST({1;3;2;5;4},{1;2;3;4;5},,TRUE)"), 0, 1), 0.6));
}

// Microsoft: a redundant X column gets a 0 coefficient and a 0 standard error,
// and the residual degrees of freedom count the columns that stayed. The later
// of two dependent columns is the one dropped; a constant column is dropped in
// favour of the intercept.
void CalcRegressionTest::collinearColumnsAreDropped()
{
    // x2 = 2 * x1: output [m2, m1, b] = [0, 0.8, 0.6], the one-variable regression above.
    const ArrayValue r = grid("LINEST({1;3;2;5;4},{1,2;2,4;3,6;4,8;5,10},TRUE,TRUE)");
    QVERIFY(same(at(r, 0, 0), 0.0) && same(at(r, 0, 1), 0.8) && same(at(r, 0, 2), 0.6));
    QVERIFY(same(at(r, 1, 0), 0.0) && same(at(r, 1, 1), std::sqrt(0.12)) && same(at(r, 1, 2), std::sqrt(1.32)));
    QVERIFY(same(at(r, 2, 0), 0.64) && same(at(r, 2, 1), std::sqrt(1.2)));
    QCOMPARE(at(r, 3, 1), 3.0); // n - 1 retained - 1 intercept
    // x1 = 2 * x2: x2 is the later column, so it is the one dropped.
    const ArrayValue swapped = grid("LINEST({1;3;2;5;4},{2,1;4,2;6,3;8,4;10,5},TRUE,TRUE)");
    QVERIFY(same(at(swapped, 0, 0), 0.0) && same(at(swapped, 0, 1), 0.4) && same(at(swapped, 0, 2), 0.6));
    QVERIFY(same(at(swapped, 1, 0), 0.0));
    // A constant x column duplicates the intercept: slope 0, intercept the mean of y.
    const ArrayValue constant = grid("LINEST({3;5;4;8},{2;2;2;2},TRUE,TRUE)");
    QVERIFY(same(at(constant, 0, 0), 0.0) && same(at(constant, 0, 1), 5.0));
    QVERIFY(same(at(constant, 1, 0), 0.0) && same(at(constant, 1, 1), std::sqrt(14.0 / 3.0 / 4.0)));
    QVERIFY(same(at(constant, 2, 0), 0.0)); // r2 of a model with only the mean
    QCOMPARE(at(constant, 3, 1), 3.0);
    QVERIFY(same(at(constant, 4, 1), 14.0));
    // Without an intercept the constant column is a real regressor.
    QVERIFY(same(at(grid("LINEST({3;5;4;8},{2;2;2;2},FALSE)"), 0, 0), 2.5)); // Sum xy / Sum x^2 = 40 / 16
    // Predictions use the retained columns only; the dropped one contributes nothing.
    QVERIFY(same(at(grid("TREND({1;3;2;5;4},{1,2;2,4;3,6;4,8;5,10},{6,12})"), 0, 0), 5.4));
    // A column of zeros is dropped too.
    const ArrayValue zeros = grid("LINEST({1;3;2;5;4},{1,0;2,0;3,0;4,0;5,0},TRUE,TRUE)");
    QVERIFY(same(at(zeros, 0, 0), 0.0) && same(at(zeros, 0, 1), 0.8) && same(at(zeros, 1, 0), 0.0));
}

void CalcRegressionTest::logestAndGrowth()
{
    // Microsoft's LOGEST example (months 11 to 16): m = 1.46327562811618, b = 495.304770158729,
    // exact-arithmetic references of the regression of ln y on x.
    const ArrayValue l = grid("LOGEST({33100;47300;69000;102000;150000;220000},{11;12;13;14;15;16},TRUE,TRUE)");
    QVERIFY(same(at(l, 0, 0), 1.46327562811618) && same(at(l, 0, 1), 495.304770158729));
    // The statistics are those of the fit of ln y.
    QVERIFY(same(at(l, 1, 0), 0.002633402891425114) && same(at(l, 1, 1), 0.035834282435718345));
    QVERIFY(same(at(l, 2, 0), 0.9998086197758176) && same(at(l, 2, 1), 0.011016314665073235));
    QVERIFY(same(at(l, 3, 0), 20896.801099419466) && at(l, 3, 1) == 4.0);
    QVERIFY(same(at(l, 4, 0), 2.5360188299385644) && same(at(l, 4, 1), 0.00048543675519963054));
    // GROWTH: Microsoft's example predicts months 17 and 18.
    const ArrayValue g = grid("GROWTH({33100;47300;69000;102000;150000;220000},{11;12;13;14;15;16},{17;18})");
    QCOMPARE(g.rows, 2);
    QCOMPARE(g.cols, 1);
    QVERIFY(same(at(g, 0, 0), 320196.7184, 1e-9) && same(at(g, 1, 0), 468536.0542, 1e-9));
    // Exact doubling: y = 2^x.
    const ArrayValue exact = grid("LOGEST({2;4;8;16},{1;2;3;4})");
    QVERIFY(same(at(exact, 0, 0), 2.0) && same(at(exact, 0, 1), 1.0));
    QVERIFY(same(at(grid("GROWTH({2;4;8;16},{1;2;3;4},{5;6})"), 1, 0), 64.0));
    // No intercept: b is 1 (ln b = 0) and has no standard error.
    const ArrayValue none = grid("LOGEST({2;4;8;17},{1;2;3;4},FALSE,TRUE)");
    QVERIFY(same(at(none, 0, 1), 1.0));
    QVERIFY(isNA(none, 1, 1));
    // A collinear column comes out as m = 1 (ln m = 0), standard error 0.
    const ArrayValue dropped = grid("LOGEST({2;3;7;12;30},{1,2;2,4;3,6;4,8;5,10},TRUE,TRUE)");
    QVERIFY(same(at(dropped, 0, 0), 1.0) && same(at(dropped, 1, 0), 0.0));
    // y must be positive.
    QVERIFY(isErrorValue("LOGEST({2;4;0;16},{1;2;3;4})", Err::Num));
    QVERIFY(isErrorValue("GROWTH({2;4;-1;16},{1;2;3;4},{5;6})", Err::Num));
}

void CalcRegressionTest::shapesOfTheResults()
{
    // TREND: one value per new_x, shaped like new_x for one variable ...
    ArrayValue t = grid("TREND({1;9;5;7},{0;4;2;3},{5;6})");
    QCOMPARE(t.rows, 2);
    QCOMPARE(t.cols, 1);
    QVERIFY(same(at(t, 0, 0), 11.0) && same(at(t, 1, 0), 13.0));
    t = grid("TREND({1;9;5;7},{0;4;2;3},{5,6})");
    QCOMPARE(t.rows, 1);
    QCOMPARE(t.cols, 2);
    t = grid("TREND({1,9,5,7},{0,4,2,3},{5,6})");
    QCOMPARE(t.rows, 1);
    QCOMPARE(t.cols, 2);
    QVERIFY(same(at(grid("TREND({1;9;5;7},{0;4;2;3},7)"), 0, 0), 15.0));
    // ... new_x left out gives the fitted values, in y's shape; both left out, a line through y.
    t = grid("TREND({1;9;5;7},{0;4;2;3})");
    QCOMPARE(t.rows, 4);
    QVERIFY(same(at(t, 0, 0), 1.0) && same(at(t, 1, 0), 9.0) && same(at(t, 3, 0), 7.0));
    t = grid("TREND({1;9;5;7})");
    QVERIFY(same(at(t, 0, 0), 3.4) && same(at(t, 3, 0), 7.6));
    t = grid("TREND({1,9,5,7})");
    QCOMPARE(t.rows, 1);
    QCOMPARE(t.cols, 4);
    // const FALSE: the line through the origin.
    QVERIFY(same(at(grid("TREND({1;9;5;7},{0;4;2;3},{5;6},FALSE)"), 0, 0), 11.551724137931034));
    // Several variables: a column of points when y is a column ...
    t = grid("TREND({1;3;2;5;4;7},{1,5;2,3;3,1;4,2;5,4;6,6},{6,2;7,1})");
    QCOMPARE(t.rows, 2);
    QCOMPARE(t.cols, 1);
    // ... a row of points when y is a row.
    const ArrayValue u = grid("TREND({1,3,2,5,4},{1,2,3,4,5;5,3,1,2,4},{6,7;2,1})");
    QCOMPARE(u.rows, 1);
    QCOMPARE(u.cols, 2);
    QVERIFY(same(at(u, 0, 0), at(grid("TREND({1;3;2;5;4},{1,5;2,3;3,1;4,2;5,4},{6,2})"), 0, 0)));
    // A y block of both kinds takes an x block of its size and one variable.
    const ArrayValue flat = grid("LINEST({1,2,3;4,5,7},{1,2,3;4,5,6},TRUE,FALSE)");
    QCOMPARE(flat.cols, 2);
    QVERIFY(std::isfinite(at(flat, 0, 0)));
    t = grid("TREND({1,2,3;4,5,7},{1,2,3;4,5,6},{7,8;9,10})");
    QCOMPARE(t.rows, 2);
    QCOMPARE(t.cols, 2);
    // Row-major order is the order the 2-D block is read in.
    QVERIFY(same(at(grid("LINEST({1,2;3,4},{1,2;3,4})"), 0, 0), 1.0));
}

void CalcRegressionTest::errorsAndRefusals()
{
    QVERIFY(isErrorValue("LINEST({1;2;3},{1;2;3;4})", Err::Ref));          // row counts differ
    QVERIFY(isErrorValue("LINEST({1,2,3},{1;2;3})", Err::Ref));            // a row of y needs a row of x
    QVERIFY(isErrorValue("LINEST({1;2;3;4},{1,2,3,4})", Err::Ref));        // ... and a column a column
    QVERIFY(isErrorValue("TREND({1;2;3},{1;2;3;4})", Err::Ref));
    QVERIFY(isErrorValue("TREND({1,2;3,4},{1,2,3;4,5,6})", Err::Ref));
    QVERIFY(isErrorValue("TREND({1;3;2;5;4},{1,5;2,3;3,1;4,2;5,4},{6;7})", Err::Ref)); // two variables, one column
    QVERIFY(isErrorValue("LINEST(A1:A3,B1:B3)", Err::Value));              // A2 holds text
    QVERIFY(isErrorValue("LINEST(B1:B3,A1:A3)", Err::Value));
    QVERIFY(isErrorValue("LINEST({1;2;3},{1;TRUE;3})", Err::Value));       // a logical is not a number
    QVERIFY(isErrorValue("TREND({1;2;3},{1;2;3},\"x\")", Err::Value));
    QVERIFY(isErrorValue("LINEST({1;2;3},{1;2;3},TRUE,\"maybe\")", Err::Value));
    QVERIFY(isErrorValue("LINEST({1;2;3},{1;2;3}*(1/0))", Err::Div0));     // an error element is the answer
    QVERIFY(isErrorValue("LINEST(1/0,{1;2;3})", Err::Div0));
    // A single point (or a single cell of y) still gives an answer: the intercept column takes it.
    const ArrayValue one = grid("LINEST(5,3)");
    QVERIFY(same(at(one, 0, 1), 5.0) && same(at(one, 0, 0), 0.0));
}

// An array result spills below and to the right of its formula like FILTER and
// SORT do, follows its inputs, and feeds other cells.
void CalcRegressionTest::spilledInTheSheet()
{
    Workbook wb;
    wb.addSheet(QStringLiteral("Data"));
    const double y[] = {2, 4, 5, 4, 5};
    for (int i = 0; i < 7; ++i) {
        wb.setCellValue(0, {i, 0}, double(i + 1));
        if (i < 5) {
            wb.setCellValue(0, {i, 1}, y[i]);
        }
    }
    QVERIFY(wb.setCellInput(0, {0, 3}, QStringLiteral("=LINEST(B1:B5,A1:A5,TRUE,TRUE)")));
    QVERIFY(same(std::get<double>(wb.cellValue(0, 0, 3)), 0.6));   // slope
    QVERIFY(same(std::get<double>(wb.cellValue(0, 0, 4)), 2.2));   // intercept
    QVERIFY(same(std::get<double>(wb.cellValue(0, 2, 3)), 0.6));   // r2 = SSreg 3.6 / SStotal 6
    QVERIFY(same(std::get<double>(wb.cellValue(0, 2, 4)), std::sqrt(2.4 / 3.0))); // se_y
    QCOMPARE(wb.cellValue(0, 3, 4), Value(3.0));                   // df
    QVERIFY(isBlank(wb.cellValue(0, 2, 5)));                       // outside the 5 x 2 block
    QVERIFY(wb.setCellInput(0, {0, 6}, QStringLiteral("=TREND(B1:B5,A1:A5,A1:A7)")));
    QVERIFY(same(std::get<double>(wb.cellValue(0, 5, 6)), 0.6 * 6.0 + 2.2));
    QVERIFY(same(std::get<double>(wb.cellValue(0, 6, 6)), 0.6 * 7.0 + 2.2));
    QVERIFY(wb.setCellInput(0, {0, 8}, QStringLiteral("=GROWTH(B1:B5,A1:A5,6)")));
    QVERIFY(isNumber(wb.cellValue(0, 0, 8)));
    QVERIFY(isBlank(wb.cellValue(0, 1, 8)));                         // one value: no spill
    QVERIFY(wb.setCellInput(0, {0, 9}, QStringLiteral("=INDEX(LINEST(B1:B5,A1:A5),1,1)*10")));
    QVERIFY(same(std::get<double>(wb.cellValue(0, 0, 9)), 6.0));
    // A cell in the way makes it #SPILL!, as for every dynamic array.
    QVERIFY(wb.setCellInput(0, {0, 11}, QStringLiteral("in the way")));
    QVERIFY(wb.setCellInput(0, {0, 10}, QStringLiteral("=LINEST(B1:B5,A1:A5)")));
    QCOMPARE(wb.cellValue(0, 0, 10), Value(Err::Spill));
    // Editing an input recalculates the whole block.
    QVERIFY(wb.setCellInput(0, {4, 1}, QStringLiteral("9")));
    QVERIFY(same(std::get<double>(wb.cellValue(0, 0, 3)), 1.4));   // slope of 2, 4, 5, 4, 9
    QVERIFY(same(std::get<double>(wb.cellValue(0, 0, 9)), 14.0));
}

// A formula that Excel stored without the dynamic-array mark shows one value:
// the first element, as Excel before 365 showed it.
void CalcRegressionTest::legacyFormulaShowsTheFirstElement()
{
    const auto legacy = [](const char *expr) {
        const ParseResult parsed = parseFormula(QString::fromUtf8(expr));
        EvalContext ctx{&book(), 0, {}, {}};
        return evalNode(parsed.root, ctx);
    };
    QCOMPARE(legacy("LINEST({1,9,5,7},{0,4,2,3})"), Value(2.0));
    QCOMPARE(legacy("TREND({1;9;5;7},{0;4;2;3},{5;6})"), Value(11.0));
    QCOMPARE(legacy("SUM(TREND({1;9;5;7},{0;4;2;3},{5;6}))"), Value(24.0));
    // ... and its array parameters are still worked out as arrays.
    QCOMPARE(legacy("INDEX(TREND({1;9;5;7},{0;4;2;3},{5;6}),2,1)"), Value(13.0));
    QVERIFY(same(std::get<double>(legacy("SUM(LINEST({1;9;5;7},{0;4;2;3}^1))")), 3.0));
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication app(argc, argv);
    CalcRegressionTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_regression.moc"
