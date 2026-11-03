// SPDX-License-Identifier: GPL-3.0-or-later
// M102 (D-118) through the real QindaCalc window at 1280 and 520 px:
// LAMBDA, a named LAMBDA, MAP, GROUPBY and TEXTSPLIT typed into the formula
// bar answer and spill in the grid, #CALC! for an uncalled LAMBDA, undo and
// redo, the formula bar's completion of LAMBDA and of a defined name holding
// one, and Save carrying the workbook's file name into CELL("filename") —
// then Open reads the saved Excel-spelled file back to the same formulas.
// QQO_GRAB_DIR saves the windows.

#include "calc_test_support.h"

#include "support/quick_dump.h"

#include "sheet.h"

using namespace CalcTest;
using namespace QindaOffice::Calc;

class CalcLambdaUiTest : public QObject {
    Q_OBJECT

    static void type(Scene &scene, int row, int col, const QString &text)
    {
        scene.grid->setCursorCell(row, col);
        scene.host.commitFormulaBar(text);
    }
    static void keys(Scene &scene, const QString &text)
    {
        for (const QChar c : text) {
            QTest::keyClick(scene.window, c.toLatin1());
        }
    }
    static QVariantList shown(QQuickItem *field) { return field->property("suggestions").toList(); }
    static QStringList labelsOf(QQuickItem *field)
    {
        QStringList out;
        for (const QVariant &v : shown(field)) {
            out.append(v.toMap().value(QStringLiteral("label")).toString());
        }
        return out;
    }
    static Value cell(Scene &scene, int row, int col) { return scene.doc->workbook()->cellValue(0, row, col); }

private slots:
    void typedFormulasSpillSaveAndReopen_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("1280") << 1280;
        QTest::newRow("520") << 520;
    }
    void typedFormulasSpillSaveAndReopen()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        for (int r = 0; r < 3; ++r) {
            type(scene, r, 0, QString::number(r + 1));                                  // A: 1, 2, 3
            type(scene, r, 1, r == 1 ? QStringLiteral("y") : QStringLiteral("x"));        // B: x, y, x
            type(scene, r, 2, QString::number((r + 1) * 10));                            // C: 10, 20, 30
        }
        // A named LAMBDA with an optional parameter.
        DefinedName scale;
        scale.name = QStringLiteral("SCALE");
        scale.formula = QStringLiteral("LAMBDA(x,[k],x*IF(ISOMITTED(k),2,k))");
        scene.doc->workbook()->setDefinedNames({scale});
        scene.doc->workbook()->reindexAll();

        type(scene, 0, 3, QStringLiteral("=MAP(A1:A3,LAMBDA(x,x*10))"));               // D1:D3 spills
        type(scene, 0, 5, QStringLiteral("=LAMBDA(x,x)"));                              // F1: not a value
        type(scene, 1, 5, QStringLiteral("=SCALE(21)"));
        type(scene, 2, 5, QStringLiteral("=SCALE(21,3)"));
        type(scene, 0, 7, QStringLiteral("=GROUPBY(B1:B3,C1:C3,SUM)"));                 // H1:I3
        type(scene, 0, 9, QStringLiteral("=TEXTSPLIT(\"a,b;c\",\",\",\";\")"));           // J1:K2
        QCOMPARE(cell(scene, 0, 3), Value(10.0));
        QCOMPARE(cell(scene, 1, 3), Value(20.0));
        QCOMPARE(cell(scene, 2, 3), Value(30.0));
        QCOMPARE(cell(scene, 0, 5), Value(Err::Calc));
        QCOMPARE(cell(scene, 1, 5), Value(42.0));
        QCOMPARE(cell(scene, 2, 5), Value(63.0));
        QCOMPARE(cell(scene, 0, 7), Value(QStringLiteral("x")));
        QCOMPARE(cell(scene, 0, 8), Value(40.0));
        QCOMPARE(cell(scene, 1, 8), Value(20.0));
        QCOMPARE(cell(scene, 2, 7), Value(QStringLiteral("Total")));
        QCOMPARE(cell(scene, 0, 10), Value(QStringLiteral("b")));
        QCOMPARE(cell(scene, 1, 9), Value(QStringLiteral("c")));
        QCOMPARE(cell(scene, 1, 10), Value(Err::NA));
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_m102_lambda_%1").arg(width));

        // Undo takes the last entry back, redo returns it.
        scene.doc->undoStack()->undo();
        QVERIFY(isBlank(cell(scene, 0, 9)));
        scene.doc->undoStack()->redo();
        QCOMPARE(cell(scene, 0, 9), Value(QStringLiteral("a")));

        // Save names the file: CELL("filename") reads it back.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("lambda.xlsx"));
        QString error;
        QVERIFY2(scene.doc->save(path, &error), qPrintable(error));
        type(scene, 5, 0, QStringLiteral("=CELL(\"filename\",A1)"));
        QCOMPARE(cell(scene, 5, 0), Value(QFileInfo(path).absolutePath() + QStringLiteral("/[lambda.xlsx]Sheet1")));
        type(scene, 6, 0, QStringLiteral("=INFO(\"directory\")"));
        QCOMPARE(cell(scene, 6, 0), Value(QFileInfo(path).absolutePath() + QLatin1Char('/')));
        // ... and so does the workbook an undo brings back.
        scene.doc->undoStack()->undo();
        scene.doc->undoStack()->redo();
        type(scene, 7, 0, QStringLiteral("=CELL(\"filename\",A1)"));
        QCOMPARE(toText(cell(scene, 7, 0)), QFileInfo(path).absolutePath() + QStringLiteral("/[lambda.xlsx]Sheet1"));

        // Open reads the saved file: the same formulas, the name, the values.
        QVERIFY2(scene.doc->save(path, &error), qPrintable(error));
        Scene reopened(QSize(width, 760));
        QVERIFY2(reopened.ready(), qPrintable(reopened.error));
        QVERIFY2(reopened.doc->load(path, &error), qPrintable(error));
        const Workbook *book = reopened.doc->workbook();
        QCOMPARE(book->cellFormula(0, 0, 3), QStringLiteral("MAP(A1:A3,LAMBDA(x,x*10))"));
        QCOMPARE(book->cellFormula(0, 1, 5), QStringLiteral("SCALE(21)"));
        QCOMPARE(book->definedNames().size(), 1);
        QCOMPARE(book->definedNames().first().formula, QStringLiteral("LAMBDA(x,[k],x*IF(ISOMITTED(k),2,k))"));
        QCOMPARE(cell(reopened, 2, 3), Value(30.0));
        QCOMPARE(cell(reopened, 2, 5), Value(63.0));
        QCOMPARE(cell(reopened, 0, 5), Value(Err::Calc));
        QCOMPARE(cell(reopened, 2, 7), Value(QStringLiteral("Total")));
    }

    void completionOffersLambdaNames()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        DefinedName scale;
        scale.name = QStringLiteral("SCALEBY");
        scale.formula = QStringLiteral("LAMBDA(x,[k],x*k)");
        scene.doc->workbook()->setDefinedNames({scale});
        scene.grid->setCursorCell(5, 0);
        QQuickItem *field = scene.item(QStringLiteral("formulaField"));
        QVERIFY(field != nullptr);
        field->forceActiveFocus();
        QTRY_VERIFY(field->hasActiveFocus());
        keys(scene, QStringLiteral("=LAMB"));
        QTRY_VERIFY(labelsOf(field).contains(QStringLiteral("LAMBDA")));
        QVariantMap lambda;
        for (const QVariant &v : shown(field)) {
            if (v.toMap().value(QStringLiteral("label")) == QStringLiteral("LAMBDA")) lambda = v.toMap();
        }
        QCOMPARE(lambda.value(QStringLiteral("detail")).toString(), QStringLiteral("LAMBDA([parameter1, parameter2, …,] calculation)"));
        QTest::keyClick(scene.window, Qt::Key_Return);
        QTRY_COMPARE(field->property("text").toString(), QStringLiteral("=LAMBDA("));
        keys(scene, QStringLiteral("x,x)(1)"));
        QTest::keyClick(scene.window, Qt::Key_Escape);
        // A defined name holding a LAMBDA is offered with its parameters.
        field->forceActiveFocus();
        field->setProperty("text", QString());
        keys(scene, QStringLiteral("=SCALEB"));
        QTRY_VERIFY(labelsOf(field).contains(QStringLiteral("SCALEBY")));
        QVariantMap named;
        for (const QVariant &v : shown(field)) {
            if (v.toMap().value(QStringLiteral("label")) == QStringLiteral("SCALEBY")) named = v.toMap();
        }
        QCOMPARE(named.value(QStringLiteral("detail")).toString(), QStringLiteral("SCALEBY(x, [k])"));
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_m102_completion_1280"));
        QTest::keyClick(scene.window, Qt::Key_Return);
        QTRY_COMPARE(field->property("text").toString(), QStringLiteral("=SCALEBY("));
    }
};

CALC_TEST_MAIN(CalcLambdaUiTest)
#include "tst_calc_lambda_ui.moc"
