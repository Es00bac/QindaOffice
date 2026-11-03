// SPDX-License-Identifier: GPL-3.0-or-later
// M104 (D-121) through the real QindaCalc window: Error Checking's dialog (Help,
// the fix of each rule, Ignore Error, Previous / Next, Show Calculation Steps, Edit
// in Formula Bar, Options), Evaluate Formula's stepping with Step In and Step Out,
// and the Watch Window following recalculation.
// QQO_GRAB_DIR saves the dialogs and the tab at 1280 and 520.

#include "calc_formulas_support.h"

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::M104;
using QindaOffice::Calc::CellAddr;
using QindaOffice::Calc::CellRange;
using QindaOffice::Calc::Err;
using QindaOffice::Calc::Value;

class CalcFormulasErrorsUiTest : public QObject {
    Q_OBJECT

private slots:
    void init() { forgetRecents(); }

    void errorCheckingStepsFixesAndIgnores()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("=1/0"));   // A1: divide by zero
        type(scene, 2, 0, QStringLiteral("'42"));    // A3: number stored as text
        scene.grid->setCursorCell(0, 0);
        const int steps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcErrorChecking);
        QVERIFY(dialogOpened(scene, "errorCheckingDialog"));
        QCOMPARE(prop(scene, "errorCheckCell", "title"), QStringLiteral("Error in cell A1"));
        QCOMPARE(text(scene, "errorCheckFormula"), QStringLiteral("=1/0"));
        QCOMPARE(prop(scene, "errorCheckMessage", "title"), QStringLiteral("Divide by Zero Error"));
        QVERIFY(prop(scene, "errorCheckMessage", "text").contains(QStringLiteral("dividing by zero")));
        QVERIFY(!scene.item(QStringLiteral("errorCheckHelp"))->isVisible());
        click(scene, "errorCheckHelpButton");
        QTRY_VERIFY(scene.item(QStringLiteral("errorCheckHelp"))->isVisible());
        QVERIFY(prop(scene, "errorCheckHelp", "text").contains(QStringLiteral("divided by zero")));
        grab(scene, QStringLiteral("M104-error-checking-1280"));
        // Next goes to the number stored as text, selecting its cell; its fix is Convert to Number.
        click(scene, "errorCheckNext");
        QCOMPARE(prop(scene, "errorCheckCell", "title"), QStringLiteral("Error in cell A3"));
        QCOMPARE(scene.grid->cursorRow(), 2);
        QCOMPARE(prop(scene, "errorCheckMessage", "title"), QStringLiteral("Number Stored as Text"));
        QVERIFY(scene.item(QStringLiteral("errorCheckFix_convert")) != nullptr);
        QVERIFY(!scene.item(QStringLiteral("errorCheckHelp"))->isVisible()); // help is per error
        click(scene, "errorCheckFix_convert");
        QCOMPARE(cell(scene, 0, 2, 0), Value(42.0));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        // That was the last error after it; Previous goes back to the divide by zero, and Ignore Error silences it.
        QTRY_VERIFY(scene.item(QStringLiteral("errorCheckComplete"))->isVisible());
        click(scene, "errorCheckPrevious");
        QCOMPARE(prop(scene, "errorCheckCell", "title"), QStringLiteral("Error in cell A1"));
        click(scene, "errorCheckIgnore");
        QTRY_VERIFY(scene.item(QStringLiteral("errorCheckComplete"))->isVisible());
        QCOMPARE(scene.doc->undoStack()->count(), steps + 2);
        QCOMPARE(scene.doc->workbook()->sheetAt(0).ignoredErrors().size(), 1);
        QVERIFY(scene.doc->workbook()->sheetAt(0).isErrorIgnored({0, 0}, QindaOffice::Calc::ErrorRule::EvalError));
        QVERIFY(QindaOffice::Calc::checkSheet(*scene.doc->workbook(), 0, scene.host.formulas()->errorOptions()).isEmpty());
        scene.doc->undoStack()->undo(); // Ignore Error is one undo step too
        QVERIFY(scene.doc->workbook()->sheetAt(0).ignoredErrors().isEmpty());
        QVERIFY(answer(scene, "errorCheckingDialog", true));
        // Show Calculation Steps opens Evaluate Formula on the cell.
        scene.grid->setCursorCell(0, 0);
        trigger(scene, ActionId::kCalcErrorChecking);
        QVERIFY(dialogOpened(scene, "errorCheckingDialog"));
        click(scene, "errorCheckSteps");
        QVERIFY(dialogOpened(scene, "evaluateFormulaDialog"));
        QCOMPARE(prop(scene, "evaluateReference", "value"), QStringLiteral("Sheet1!$A$1"));
        QVERIFY(answer(scene, "evaluateFormulaDialog", true));
        // Edit in Formula Bar moves the focus there.
        trigger(scene, ActionId::kCalcErrorChecking);
        QVERIFY(dialogOpened(scene, "errorCheckingDialog"));
        click(scene, "errorCheckEdit");
        QTRY_VERIFY(scene.item(QStringLiteral("formulaField"))->hasActiveFocus());
        // Options… opens the rules.
        trigger(scene, ActionId::kCalcErrorChecking);
        QVERIFY(dialogOpened(scene, "errorCheckingDialog"));
        click(scene, "errorCheckOptions");
        QVERIFY(dialogOpened(scene, "formulaOptionsDialog"));
        QVERIFY(answer(scene, "formulaOptionsDialog", false));
        QVERIFY(answer(scene, "errorCheckingDialog", true));
    }

    void everyFixOfErrorCheckingIsOneUndoStep()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        // An inconsistent formula: the cell between two that agree, and Copy Formula from Above.
        for (int r = 0; r < 3; ++r) {
            type(scene, r, 0, QString::number(r + 1));
        }
        type(scene, 0, 1, QStringLiteral("=A1*2"));
        type(scene, 1, 1, QStringLiteral("=A2+100"));
        type(scene, 2, 1, QStringLiteral("=A3*2"));
        scene.grid->setCursorCell(1, 1);
        QCOMPARE(scene.host.formulas()->errorsAtCursor().size(), 1);
        trigger(scene, ActionId::kCalcErrorChecking);
        QVERIFY(dialogOpened(scene, "errorCheckingDialog"));
        QCOMPARE(prop(scene, "errorCheckMessage", "title"), QStringLiteral("Inconsistent Formula"));
        QVERIFY(scene.item(QStringLiteral("errorCheckFix_copyAbove")) != nullptr);
        QVERIFY(scene.item(QStringLiteral("errorCheckFix_copyBelow")) != nullptr);
        const int steps = scene.doc->undoStack()->count();
        click(scene, "errorCheckFix_copyAbove");
        QCOMPARE(scene.doc->inputTextAt({1, 1}), QStringLiteral("=A2*2"));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        QVERIFY(scene.item(QStringLiteral("errorCheckComplete"))->isVisible());
        QVERIFY(answer(scene, "errorCheckingDialog", true));
        // Formula Omits Adjacent Cells: Update Formula to Include Cells.
        type(scene, 5, 0, QStringLiteral("10"));
        type(scene, 6, 0, QStringLiteral("20"));
        type(scene, 7, 0, QStringLiteral("30"));
        type(scene, 8, 0, QStringLiteral("=SUM(A6:A7)"));
        scene.grid->setCursorCell(8, 0);
        QVERIFY(scene.host.formulas()->errorsAtCursor().size() >= 1);
        trigger(scene, ActionId::kCalcErrorChecking);
        QVERIFY(dialogOpened(scene, "errorCheckingDialog"));
        QCOMPARE(prop(scene, "errorCheckCell", "title"), QStringLiteral("Error in cell A9"));
        click(scene, "errorCheckFix_include");
        QVERIFY(scene.doc->inputTextAt({8, 0}).contains(QStringLiteral("A6:A8")));
        QVERIFY(answer(scene, "errorCheckingDialog", true));
        // Unlocked Cell Containing Formula: Lock Cell.
        QindaOffice::Apps::QindaCalc::StylePatch unlock;
        unlock.locked = false;
        scene.doc->restyleRange({{0, 1}, {0, 1}}, unlock, QStringLiteral("Unlock"));
        scene.grid->setCursorCell(0, 1);
        trigger(scene, ActionId::kCalcErrorChecking);
        QVERIFY(dialogOpened(scene, "errorCheckingDialog"));
        QCOMPARE(prop(scene, "errorCheckMessage", "title"), QStringLiteral("Unlocked Cell Containing Formula"));
        click(scene, "errorCheckFix_lock");
        QVERIFY(scene.doc->workbook()->style(scene.doc->workbook()->sheetAt(0).styleIdAt({0, 1}))->locked);
        QVERIFY(answer(scene, "errorCheckingDialog", true));
    }

    void evaluateFormulaStepsThroughTheDialog()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fill(scene);
        type(scene, 0, 3, QStringLiteral("=IF(A1>0,SUM(A1:A3)*2,0)"));
        scene.grid->setCursorCell(0, 3);
        trigger(scene, ActionId::kCalcEvaluateFormula);
        QVERIFY(dialogOpened(scene, "evaluateFormulaDialog"));
        QCOMPARE(prop(scene, "evaluateReference", "value"), QStringLiteral("Sheet1!$D$1"));
        const auto shown = [&] { return prop(scene, "evaluateText", "text"); };
        QCOMPARE(shown(), QStringLiteral("=IF(<u>A1</u>&gt;0,SUM(A1:A3)*2,0)")); // the first part to evaluate is underlined
        grab(scene, QStringLiteral("M104-evaluate-formula-1280"));
        click(scene, "evaluateStep");
        QCOMPARE(shown(), QStringLiteral("=IF(<u>1&gt;0</u>,SUM(A1:A3)*2,0)"));
        click(scene, "evaluateStep");
        QCOMPARE(shown(), QStringLiteral("=IF(TRUE,SUM(<u>A1:A3</u>)*2,0)")); // IF works out only the branch it returns
        // To the end: the last step is the cell's value, and the dialog says so.
        int steps = 2;
        while (scene.item(QStringLiteral("evaluateStep"))->property("available").toBool() && steps < 20) {
            click(scene, "evaluateStep");
            ++steps;
        }
        QVERIFY(steps >= 5);
        QVERIFY(!scene.item(QStringLiteral("evaluateStep"))->property("available").toBool());
        QVERIFY2(prop(scene, "evaluateHint", "text").contains(QStringLiteral("12")), qPrintable(prop(scene, "evaluateHint", "text")));
        QCOMPARE(cell(scene, 0, 0, 3), Value(12.0));
        click(scene, "evaluateRestart");
        QCOMPARE(shown(), QStringLiteral("=IF(<u>A1</u>&gt;0,SUM(A1:A3)*2,0)"));
        QVERIFY(scene.item(QStringLiteral("evaluateStep"))->property("available").toBool());
        QVERIFY(answer(scene, "evaluateFormulaDialog", true));
        // Step In and Step Out through a reference to a formula.
        type(scene, 0, 4, QStringLiteral("=D1+1"));
        scene.grid->setCursorCell(0, 4);
        trigger(scene, ActionId::kCalcEvaluateFormula);
        QVERIFY(dialogOpened(scene, "evaluateFormulaDialog"));
        QCOMPARE(prop(scene, "evaluateReference", "value"), QStringLiteral("Sheet1!$E$1"));
        QVERIFY(scene.item(QStringLiteral("evaluateStepIn"))->property("available").toBool());
        QVERIFY(!scene.item(QStringLiteral("evaluateStepOut"))->property("available").toBool());
        click(scene, "evaluateStepIn");
        QCOMPARE(prop(scene, "evaluateReference", "value"), QStringLiteral("Sheet1!$D$1"));
        QCOMPARE(shown(), QStringLiteral("=IF(<u>A1</u>&gt;0,SUM(A1:A3)*2,0)"));
        QVERIFY(scene.item(QStringLiteral("evaluateStepOut"))->property("available").toBool());
        click(scene, "evaluateStepOut");
        QCOMPARE(prop(scene, "evaluateReference", "value"), QStringLiteral("Sheet1!$E$1"));
        QVERIFY2(shown().contains(QStringLiteral("12")), qPrintable(shown()));
        QVERIFY(answer(scene, "evaluateFormulaDialog", true));
        // A cell with no formula: Evaluate Formula is unavailable.
        scene.grid->setCursorCell(0, 0);
        QVERIFY(!scene.host.actions()->entry(QStringLiteral("calcEvaluateFormulaAction"))->isEnabled());
        scene.grid->setCursorCell(0, 3);
        QVERIFY(scene.host.actions()->entry(QStringLiteral("calcEvaluateFormulaAction"))->isEnabled());
    }

    void theWatchWindowFollowsRecalculation()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fill(scene);
        type(scene, 0, 3, QStringLiteral("=SUM(A1:A5)"));
        QVERIFY(scene.host.formulas()->addWatch(QStringLiteral("=$D$1")).isEmpty());
        QVERIFY(scene.host.formulas()->addWatch(QStringLiteral("B2:B3")).isEmpty()); // every cell of a range
        QCOMPARE(scene.host.formulas()->watches().size(), 3);
        trigger(scene, ActionId::kCalcWatchWindow);
        QTRY_VERIFY(namedWindow(QStringLiteral("watchWindow")) != nullptr);
        QWindow *watchWindow = namedWindow(QStringLiteral("watchWindow"));
        QTRY_VERIFY(watchWindow->isVisible());
        QTest::qWait(300);
        const QVariantMap first = scene.host.formulas()->watches().first().toMap();
        QCOMPARE(first.value(QStringLiteral("sheet")).toString(), QStringLiteral("Sheet1"));
        QCOMPARE(first.value(QStringLiteral("cell")).toString(), QStringLiteral("$D$1"));
        QCOMPARE(first.value(QStringLiteral("value")).toString(), QStringLiteral("15"));
        QCOMPARE(first.value(QStringLiteral("formula")).toString(), QStringLiteral("=SUM(A1:A5)"));
        QVERIFY(!first.value(QStringLiteral("book")).toString().isEmpty());
        QCOMPARE(scene.host.formulas()->watches().at(1).toMap().value(QStringLiteral("formula")).toString(), QString());
        QindaOffice::Test::saveGrab(qobject_cast<QQuickWindow *>(watchWindow), QStringLiteral("M104-watch-window-1280"));
        // A watch on a named cell shows the name.
        QVERIFY(scene.host.formulas()->saveName(QString(), -2, {{QStringLiteral("name"), QStringLiteral("Total")}, {QStringLiteral("scope"), -1},
                                                                  {QStringLiteral("refersTo"), QStringLiteral("=Sheet1!$D$1")}}).isEmpty());
        QCOMPARE(scene.host.formulas()->watches().first().toMap().value(QStringLiteral("name")).toString(), QStringLiteral("Total"));
        // The values follow every recalculation.
        type(scene, 0, 0, QStringLiteral("100"));
        QCOMPARE(scene.host.formulas()->watches().first().toMap().value(QStringLiteral("value")).toString(), QStringLiteral("114"));
        // The watches persist with the document: recovery (and the file's <cellWatches>, in the calc_io tests).
        QCOMPARE(scene.doc->workbook()->sheetAt(0).watches().size(), 3);
        SpreadsheetDocument restored;
        QString error;
        QVERIFY2(restored.loadRecovery(scene.doc->recoverySnapshot(), &error), qPrintable(error));
        QVERIFY(restored.workbook()->sheetAt(0).watches() == scene.doc->workbook()->sheetAt(0).watches());
        // Delete Watch removes the selected row, one undo step.
        const int steps = scene.doc->undoStack()->count();
        scene.host.formulas()->deleteWatch(1);
        QCOMPARE(scene.host.formulas()->watches().size(), 2);
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        scene.doc->undoStack()->undo();
        QCOMPARE(scene.host.formulas()->watches().size(), 3);
        // A reference that is not one is refused; a repeat adds nothing.
        QVERIFY(!scene.host.formulas()->addWatch(QStringLiteral("=nonsense(")).isEmpty());
        QVERIFY(!scene.host.formulas()->addWatch(QStringLiteral("$D$1")).isEmpty());
        QCOMPARE(scene.host.formulas()->watches().size(), 3);
        // The window's own buttons: Add Watch opens the dialog and adds the cell; the window is hidden, not closed, on close.
        QQuickItem *add = QindaOffice::Test::findNamed(qobject_cast<QQuickWindow *>(watchWindow)->contentItem(), QStringLiteral("watchAdd"));
        QVERIFY(add != nullptr);
        QMetaObject::invokeMethod(add, "clicked");
        QVERIFY(dialogOpened(scene, "addWatchDialog"));
        QVERIFY(setText(scene, "addWatchRef", QStringLiteral("=Sheet1!$A$1")));
        QVERIFY(answer(scene, "addWatchDialog", true));
        QCOMPARE(scene.host.formulas()->watches().size(), 4);
        watchWindow->close();
        QTRY_VERIFY(!watchWindow->isVisible());
        trigger(scene, ActionId::kCalcWatchWindow);
        QTRY_VERIFY(watchWindow->isVisible());
    }
};

CALC_TEST_MAIN(CalcFormulasErrorsUiTest)
#include "tst_calc_formulas_errors_ui.moc"
