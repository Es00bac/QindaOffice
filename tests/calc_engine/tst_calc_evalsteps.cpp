// SPDX-License-Identifier: GPL-3.0-or-later
// M104 (D-121): Evaluate Formula's engine (eval_steps.h). The gate is the
// equality it stands on — a formula worked out part by part ends on exactly
// the value the cell has, for a corpus that spans operators, functions,
// lazy IF / IFS / IFERROR / CHOOSE / SWITCH, LET, LAMBDA and named LAMBDAs,
// dynamic arrays, legacy implicit intersection, reference operators and
// errors — and then what the dialog shows: the part underlined at each step,
// worked-out parts replaced by their values, the unchosen branch of an IF
// left as written, Step In / Step Out and Restart.

#include "eval_steps.h"
#include "workbook.h"

#include <QtTest>

using namespace QindaOffice::Calc;

namespace {

constexpr qint32 kRow = 20; // scratch cells below the data

// Data: A1:A5 = 1..5, B1 = "x", B2 = "y", C1 = TRUE, D1 = 0; B3 = A1*2 (a
// formula to step into); names Rate (0.1) and Dbl (LAMBDA(x,x*2)).
Workbook book()
{
    Workbook b;
    b.addSheet(QStringLiteral("Sheet1"));
    for (qint32 r = 0; r < 5; ++r) {
        b.setCellValue(0, {r, 0}, double(r + 1));
    }
    b.setCellValue(0, {0, 1}, QStringLiteral("x"));
    b.setCellValue(0, {1, 1}, QStringLiteral("y"));
    b.setCellValue(0, {0, 2}, true);
    b.setCellValue(0, {0, 3}, 0.0);
    b.setCellInput(0, {2, 1}, QStringLiteral("=A1*2"));
    DefinedName rate;
    rate.name = QStringLiteral("Rate");
    rate.sheet = -1;
    rate.formula = QStringLiteral("0.1");
    DefinedName dbl;
    dbl.name = QStringLiteral("Dbl");
    dbl.sheet = -1;
    dbl.formula = QStringLiteral("LAMBDA(x,x*2)");
    b.setDefinedNames({rate, dbl});
    b.reindexAll();
    return b;
}

QString fmt(const Value &value)
{
    return evaluationText(value);
}

} // namespace

class CalcEvalStepsTest : public QObject {
    Q_OBJECT

private slots:
    void aWorkedOutFormulaEndsOnTheCellsValue()
    {
        const QStringList corpus{
            QStringLiteral("=1+2*3"),
            QStringLiteral("=-A1^2"),
            QStringLiteral("=5%"),
            QStringLiteral("=(A1+A2)*(A3-A4)"),
            QStringLiteral("=\"a\"&\"b\"&A1"),
            QStringLiteral("=A1=1"),
            QStringLiteral("=SUM(A1:A5)"),
            QStringLiteral("=SUM(A1:A5)/COUNT(A1:A5)"),
            QStringLiteral("=SUM(A1,A2,A3)"),
            QStringLiteral("=SUMPRODUCT(A1:A5,A1:A5)"),
            QStringLiteral("=ROW(A3)+COLUMN(B2)"),
            QStringLiteral("=INDEX(A1:A5,3)"),
            QStringLiteral("=VLOOKUP(3,A1:A5,1,FALSE)"),
            QStringLiteral("=TEXT(A1,\"0.00\")&B1"),
            QStringLiteral("=IF(A1>0,A2+1,A3+1)"),
            QStringLiteral("=IF(A1>5,\"big\",\"small\")&\"!\""),
            QStringLiteral("=IFERROR(1/D1,\"zero\")"),
            QStringLiteral("=IFERROR(A1,\"zero\")"),
            QStringLiteral("=IFNA(NA(),A2)"),
            QStringLiteral("=IFS(A1>3,\"a\",A1>0,\"b\")"),
            QStringLiteral("=CHOOSE(2,A1,A2,A3)"),
            QStringLiteral("=SWITCH(A1,1,\"one\",2,\"two\",\"other\")"),
            QStringLiteral("=A1/D1"),
            QStringLiteral("=NOSUCHFN(A1)+1"),
            QStringLiteral("=SUM(NOSUCHNAME,1)"),
            QStringLiteral("=LET(x,A1+1,y,x*2,x+y)"),
            QStringLiteral("=LET(x,A1:A3,SUM(x)*2)"),
            QStringLiteral("=LAMBDA(x,y,x+y)(A1,A2)"),
            QStringLiteral("=Dbl(A3)"),
            QStringLiteral("=Dbl(Dbl(A2))+1"),
            QStringLiteral("=MAP(A1:A3,LAMBDA(v,v*10))"),
            QStringLiteral("=SORT(A1:A5,,-1)"),
            QStringLiteral("=A1:A3*2"),
            QStringLiteral("=SEQUENCE(3)+A1"),
            QStringLiteral("=SUM((A1:A2,A4:A5))"),
            QStringLiteral("=SUM(A1:C3 B2:D4)"),
            QStringLiteral("=Rate*100"),
            QStringLiteral("=B3+1"),
            QStringLiteral("=IF(A1:A3>1,\"y\",\"n\")"),
            QStringLiteral("=ISNUMBER(A1)*2"),
            QStringLiteral("=LEN(B1)+LEN(\"abc\")"),
        };
        Workbook b = book();
        for (const QString &formula : corpus) {
            b.setCellInput(0, {kRow, 0}, formula);
            const Cell *cell = b.sheetAt(0).cellAt({kRow, 0});
            QVERIFY2(cell != nullptr && cell->ast, qPrintable(formula));
            const Value want = cell->value;
            auto steps = EvalSteps::forCell(b, 0, {kRow, 0});
            QVERIFY2(steps != nullptr, qPrintable(formula));
            int count = 0;
            while (steps->evaluate()) {
                ++count;
                QVERIFY2(count < 200, qPrintable(formula));
                const EvalSteps::View now = steps->view();
                QVERIFY2(now.text.startsWith(QLatin1Char('=')), qPrintable(formula));
                if (!now.finished) {
                    QVERIFY2(now.underlineStart >= 1 && now.underlineStart + now.underlineLength <= now.text.size(),
                             qPrintable(formula + QStringLiteral(" -> ") + now.text));
                    QVERIFY2(now.underlineLength > 0, qPrintable(formula));
                }
            }
            const EvalSteps::View end = steps->view();
            QVERIFY2(end.finished, qPrintable(formula));
            const Value got = steps->result();
            QVERIFY2(got == want || (isNumber(got) && isNumber(want) && qAbs(std::get<double>(got) - std::get<double>(want)) < 1e-12),
                     qPrintable(QStringLiteral("%1: stepped to %2, the cell has %3").arg(formula, fmt(got), fmt(want))));
            QCOMPARE(steps->stepsTaken(), count);
        }
    }

    void legacyFormulasIntersectAsTheCellDoes()
    {
        // A formula Excel stored without the dynamic-array mark: A1:A5*2 in row 3
        // takes A3 (implicit intersection), whatever way it is stepped.
        Workbook b = book();
        const Value dynamicValue = [&] {
            b.setCellInput(0, {2, 6}, QStringLiteral("=A1:A5*2"));
            return b.cellValue(0, 2, 6);
        }();
        QCOMPARE(dynamicValue, Value(2.0)); // a dynamic formula spills, its anchor is the first element
        ParseResult parsed = parseFormula(QStringLiteral("A1:A5*2"));
        b.installFormula(0, {2, 7}, parsed.root, QStringLiteral("A1:A5*2"), false);
        QCOMPARE(b.cellValue(0, 2, 7), Value(6.0));
        auto steps = EvalSteps::forCell(b, 0, {2, 7});
        QVERIFY(steps != nullptr);
        QCOMPARE(steps->runToEnd(), Value(6.0));
        QVERIFY(steps->view().finished);
    }

    void thePartToEvaluateNextIsUnderlinedAndWorkedOutPartsBecomeValues()
    {
        Workbook b = book();
        b.setCellInput(0, {kRow, 0}, QStringLiteral("=1+2*3"));
        auto steps = EvalSteps::forCell(b, 0, {kRow, 0});
        EvalSteps::View view = steps->view();
        QCOMPARE(view.text, QStringLiteral("=1+2*3"));
        QCOMPARE(view.text.mid(view.underlineStart, view.underlineLength), QStringLiteral("2*3"));
        QVERIFY(!view.finished);
        QVERIFY(steps->evaluate());
        view = steps->view();
        QCOMPARE(view.text, QStringLiteral("=1+6"));
        QCOMPARE(view.text.mid(view.underlineStart, view.underlineLength), QStringLiteral("1+6"));
        QVERIFY(steps->evaluate());
        view = steps->view();
        QCOMPARE(view.text, QStringLiteral("=7"));
        QVERIFY(view.finished);
        QCOMPARE(view.result, QStringLiteral("7"));
        QVERIFY(!steps->evaluate());

        // A reference is one step and a range reads as an array.
        b.setCellInput(0, {kRow, 1}, QStringLiteral("=SUM(A1:A5)+B2"));
        steps = EvalSteps::forCell(b, 0, {kRow, 1});
        view = steps->view();
        QCOMPARE(view.text.mid(view.underlineStart, view.underlineLength), QStringLiteral("A1:A5"));
        QVERIFY(steps->evaluate());
        QCOMPARE(steps->view().text, QStringLiteral("=SUM({1;2;3;4;5})+B2"));
        QVERIFY(steps->evaluate()); // the SUM
        QCOMPARE(steps->view().text, QStringLiteral("=15+B2"));
        view = steps->view();
        QCOMPARE(view.text.mid(view.underlineStart, view.underlineLength), QStringLiteral("B2"));
        QVERIFY(steps->evaluate());
        QCOMPARE(steps->view().text, QStringLiteral("=15+\"y\""));
        QVERIFY(steps->evaluate());
        QCOMPARE(steps->view().text, QStringLiteral("=#VALUE!"));
        QVERIFY(steps->view().finished);
        steps->restart();
        QCOMPARE(steps->view().text, QStringLiteral("=SUM(A1:A5)+B2"));
        QCOMPARE(steps->stepsTaken(), 0);
    }

    void ifWorksOutOnlyTheBranchItReturns()
    {
        Workbook b = book();
        b.setCellInput(0, {kRow, 0}, QStringLiteral("=IF(A1>0,A2+1,A3+1)"));
        auto steps = EvalSteps::forCell(b, 0, {kRow, 0});
        QStringList seen;
        seen << steps->view().text;
        while (steps->evaluate()) {
            seen << steps->view().text;
        }
        QCOMPARE(seen, (QStringList{QStringLiteral("=IF(A1>0,A2+1,A3+1)"), QStringLiteral("=IF(1>0,A2+1,A3+1)"),
                                    QStringLiteral("=IF(TRUE,A2+1,A3+1)"), QStringLiteral("=IF(TRUE,2+1,A3+1)"),
                                    QStringLiteral("=IF(TRUE,3,A3+1)"), QStringLiteral("=3")}));
        // The other branch when the condition is false; CHOOSE and SWITCH likewise.
        b.setCellInput(0, {kRow, 1}, QStringLiteral("=CHOOSE(2,A1+10,A2+20,A3+30)"));
        steps = EvalSteps::forCell(b, 0, {kRow, 1});
        QCOMPARE(steps->runToEnd(), Value(22.0));
        QCOMPARE(steps->stepsTaken(), 3); // the index is a constant; only A2, +20, CHOOSE
        // An error in the condition is the result, nothing else is looked at.
        b.setCellInput(0, {kRow, 2}, QStringLiteral("=IF(1/D1>0,A1,A2)"));
        steps = EvalSteps::forCell(b, 0, {kRow, 2});
        QCOMPARE(steps->runToEnd(), Value(Err::Div0));
    }

    void letBindsItsNamesAndLambdaIsOnePart()
    {
        Workbook b = book();
        b.setCellInput(0, {kRow, 0}, QStringLiteral("=LET(x,A1+1,y,x*2,x+y)"));
        auto steps = EvalSteps::forCell(b, 0, {kRow, 0});
        QStringList seen{steps->view().text};
        while (steps->evaluate()) {
            seen << steps->view().text;
        }
        QCOMPARE(seen.first(), QStringLiteral("=LET(x,A1+1,y,x*2,x+y)"));
        QCOMPARE(seen.last(), QStringLiteral("=6"));
        QVERIFY(seen.contains(QStringLiteral("=LET(x,2,y,x*2,x+y)")));
        QVERIFY(seen.contains(QStringLiteral("=LET(x,2,y,4,x+y)")));
        QCOMPARE(steps->result(), Value(6.0));
        // A LAMBDA application is its arguments, then one step.
        b.setCellInput(0, {kRow, 1}, QStringLiteral("=LAMBDA(a,b,a*b)(A2,A3)"));
        steps = EvalSteps::forCell(b, 0, {kRow, 1});
        seen = QStringList{steps->view().text};
        while (steps->evaluate()) {
            seen << steps->view().text;
        }
        QCOMPARE(seen, (QStringList{QStringLiteral("=LAMBDA(a,b,a*b)(A2,A3)"), QStringLiteral("=LAMBDA(a,b,a*b)(2,A3)"),
                                    QStringLiteral("=LAMBDA(a,b,a*b)(2,3)"), QStringLiteral("=6")}));
    }

    void stepInEntersAFormulaAndStepOutReturnsItsValue()
    {
        Workbook b = book();
        b.setCellInput(0, {kRow, 0}, QStringLiteral("=B3+A5"));
        auto steps = EvalSteps::forCell(b, 0, {kRow, 0});
        EvalSteps::View view = steps->view();
        QCOMPARE(view.text.mid(view.underlineStart, view.underlineLength), QStringLiteral("B3"));
        QVERIFY(view.canStepIn);
        QVERIFY(!view.canStepOut);
        QVERIFY(steps->stepIn());
        view = steps->view();
        QCOMPARE(view.text, QStringLiteral("=A1*2"));
        QCOMPARE(view.where, QStringLiteral("Sheet1!$B$3")); // Excel's Reference box names the sheet
        QCOMPARE(view.depth, 1);
        QVERIFY(view.canStepOut);
        QVERIFY(steps->evaluate());
        QVERIFY(steps->evaluate());
        QVERIFY(steps->view().finished);
        QVERIFY(steps->stepOut());
        view = steps->view();
        QCOMPARE(view.depth, 0);
        QCOMPARE(view.text, QStringLiteral("=2+A5"));
        QCOMPARE(steps->runToEnd(), Value(7.0));
        // A reference to a constant has nothing to step into; the cell itself is never entered twice.
        steps->restart();
        QVERIFY(steps->stepIn());
        QVERIFY(steps->stepOut()); // Step Out finishes what is left, then returns
        QCOMPARE(steps->view().text, QStringLiteral("=2+A5"));
        b.setCellInput(0, {kRow, 1}, QStringLiteral("=A1+1"));
        auto plain = EvalSteps::forCell(b, 0, {kRow, 1});
        QVERIFY(!plain->view().canStepIn);
        QVERIFY(!plain->stepIn());
        QVERIFY(EvalSteps::forCell(b, 0, {0, 0}) == nullptr); // A1 holds no formula
    }

    void valuesAreShownTheWayExcelShowsThem()
    {
        QCOMPARE(evaluationText(Value(0.5)), QStringLiteral("0.5"));
        QCOMPARE(evaluationText(Value(QStringLiteral("a\"b"))), QStringLiteral("\"a\"\"b\""));
        QCOMPARE(evaluationText(Value(true)), QStringLiteral("TRUE"));
        QCOMPARE(evaluationText(Value(Err::NA)), QStringLiteral("#N/A"));
        Workbook b = book();
        b.setCellInput(0, {kRow, 0}, QStringLiteral("=A1:B2"));
        auto steps = EvalSteps::forCell(b, 0, {kRow, 0});
        QVERIFY(steps->evaluate());
        QCOMPARE(steps->view().text, QStringLiteral("={1,\"x\";2,\"y\"}"));
    }
};

QTEST_APPLESS_MAIN(CalcEvalStepsTest)
#include "tst_calc_evalsteps.moc"
