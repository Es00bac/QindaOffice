// SPDX-License-Identifier: GPL-3.0-or-later
// M104 (D-121) through the real QindaCalc window: Calculation. Manual mode with
// "Calculate" in the status bar, F9 and Shift+F9, Formula Options (iteration,
// precision as displayed, the error rules, Reset Ignored Errors), the circular
// reference warning and its menu, and the recovery payload carrying all of it.
// QQO_GRAB_DIR saves the dialogs and the tab at 1280 and 520.

#include "calc_formulas_support.h"

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::M104;
using QindaOffice::Calc::CellAddr;
using QindaOffice::Calc::CellRange;
using QindaOffice::Calc::Err;
using QindaOffice::Calc::Value;

class CalcFormulasCalcUiTest : public QObject {
    Q_OBJECT

private slots:
    void init() { forgetRecents(); }

    void manualModeShowsCalculateAndF9WorksItOut()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("1"));
        type(scene, 0, 1, QStringLiteral("=A1*2"));
        const int steps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcCalcManual);
        QCOMPARE(scene.doc->workbook()->calcSettings().mode, QindaOffice::Calc::CalcSettings::Mode::Manual);
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        QVERIFY(scene.host.actions()->entry(QStringLiteral("calcCalcManualAction"))->isChecked());
        QVERIFY(!scene.host.actions()->entry(QStringLiteral("calcCalcAutomaticAction"))->isChecked());
        QVERIFY(!scene.host.statusInfo().contains(QStringLiteral("Calculate")));
        type(scene, 0, 0, QStringLiteral("21"));
        QCOMPARE(cell(scene, 0, 0, 1), Value(2.0)); // stale
        QVERIFY2(scene.host.statusInfo().contains(QStringLiteral("Calculate")), qPrintable(scene.host.statusInfo()));
        QVERIFY(scene.host.formulas()->calculationPending());
        grab(scene, QStringLiteral("M104-manual-calculate-1280"));
        // F9 is Calculate Now, Shift+F9 Calculate Sheet.
        scene.window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(scene.window));
        scene.grid->forceActiveFocus();
        QTRY_VERIFY(scene.grid->hasActiveFocus());
        QTest::keyClick(scene.window, Qt::Key_F9);
        QCOMPARE(cell(scene, 0, 0, 1), Value(42.0));
        QVERIFY(!scene.host.statusInfo().contains(QStringLiteral("Calculate")));
        QVERIFY(!scene.host.formulas()->calculationPending());
        type(scene, 0, 0, QStringLiteral("1"));
        QCOMPARE(cell(scene, 0, 0, 1), Value(42.0));
        QTest::keyClick(scene.window, Qt::Key_F9, Qt::ShiftModifier);
        QCOMPARE(cell(scene, 0, 0, 1), Value(2.0));
        // The commands do the same without the keys, and Automatic catches everything up.
        type(scene, 0, 0, QStringLiteral("3"));
        trigger(scene, ActionId::kCalcCalculateNow);
        QCOMPARE(cell(scene, 0, 0, 1), Value(6.0));
        type(scene, 0, 0, QStringLiteral("5"));
        QCOMPARE(cell(scene, 0, 0, 1), Value(6.0));
        trigger(scene, ActionId::kCalcCalcAutomatic);
        QCOMPARE(cell(scene, 0, 0, 1), Value(10.0));
        QVERIFY(!scene.host.formulas()->calculationPending());
        trigger(scene, ActionId::kCalcCalcExceptTables);
        QCOMPARE(scene.doc->workbook()->calcSettings().mode, QindaOffice::Calc::CalcSettings::Mode::AutomaticExceptTables);
        QVERIFY(scene.host.actions()->entry(QStringLiteral("calcCalcExceptTablesAction"))->isChecked());
        // Undo brings the mode back along with the check mark.
        scene.doc->undoStack()->undo();
        QVERIFY(scene.host.actions()->entry(QStringLiteral("calcCalcAutomaticAction"))->isChecked());
    }

    void formulaOptionsSetIterationAndPrecision()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        trigger(scene, ActionId::kCalcFormulaOptions);
        QVERIFY(dialogOpened(scene, "formulaOptionsDialog"));
        grab(scene, QStringLiteral("M104-formula-options-1280"));
        for (int rule = 0; rule < 9; ++rule) { // Excel's nine rules
            QVERIFY2(scene.item(QStringLiteral("optionsRule_%1").arg(rule)) != nullptr, qPrintable(QString::number(rule)));
        }
        QVERIFY(scene.item(QStringLiteral("optionsRule_9")) == nullptr);
        QVERIFY(scene.item(QStringLiteral("optionsRule_0"))->property("checked").toBool());
        QVERIFY(!scene.item(QStringLiteral("optionsRule_7"))->property("checked").toBool()); // empty-cell references: off by default
        const int steps = scene.doc->undoStack()->count();
        scene.item(QStringLiteral("optionsIterate"))->setProperty("checked", true);
        scene.item(QStringLiteral("optionsIterations"))->setProperty("value", 40);
        scene.item(QStringLiteral("optionsMaxChange"))->setProperty("value", 0.0001);
        scene.item(QStringLiteral("optionsCalcMode"))->setProperty("currentIndex", 1);
        QVERIFY(answer(scene, "formulaOptionsDialog", true));
        const auto settings = scene.doc->workbook()->calcSettings();
        QVERIFY(settings.iterate);
        QCOMPARE(settings.iterateCount, 40);
        QCOMPARE(settings.iterateDelta, 0.0001);
        QCOMPARE(settings.mode, QindaOffice::Calc::CalcSettings::Mode::AutomaticExceptTables);
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        // With iteration on, a self-referencing formula iterates instead of showing the cycle error, and no warning is due.
        type(scene, 0, 0, QStringLiteral("=A1+1"));
        QCOMPARE(cell(scene, 0, 0, 0), Value(40.0));
        QVERIFY2(!scene.host.statusInfo().contains(QStringLiteral("Circular References")), qPrintable(scene.host.statusInfo()));
        QVERIFY(popup(scene, "circularWarningDialog") == nullptr || !popup(scene, "circularWarningDialog")->property("visible").toBool());
        scene.doc->undoStack()->undo(); // the formula
        scene.doc->undoStack()->undo(); // the options
        QVERIFY(!scene.doc->workbook()->calcSettings().iterate);
        // Excel's refusal for a count that is not a whole number from 1 to 32767.
        trigger(scene, ActionId::kCalcFormulaOptions);
        QVERIFY(dialogOpened(scene, "formulaOptionsDialog"));
        scene.item(QStringLiteral("optionsIterations"))->setProperty("value", 0);
        QVERIFY(refused(scene, "formulaOptionsDialog"));
        QVERIFY(prop(scene, "formulaOptionsError", "text").contains(QStringLiteral("Maximum Iterations")));
        QVERIFY(answer(scene, "formulaOptionsDialog", false));
        // Precision as displayed rounds the numbers to their formats, after a warning.
        type(scene, 3, 0, QStringLiteral("1.005"));
        QindaOffice::Apps::QindaCalc::StylePatch patch;
        patch.numberFormat = QStringLiteral("0.00");
        scene.doc->restyleRange({{3, 0}, {3, 0}}, patch, QStringLiteral("Number format"));
        QCOMPARE(number(scene, 0, 3, 0), 1.005);
        trigger(scene, ActionId::kCalcFormulaOptions);
        QVERIFY(dialogOpened(scene, "formulaOptionsDialog"));
        QVERIFY(!scene.item(QStringLiteral("optionsPrecisionWarning"))->isVisible());
        scene.item(QStringLiteral("optionsPrecision"))->setProperty("checked", true);
        QTRY_VERIFY(scene.item(QStringLiteral("optionsPrecisionWarning"))->isVisible());
        QVERIFY(answer(scene, "formulaOptionsDialog", true));
        QVERIFY(!scene.doc->workbook()->calcSettings().fullPrecision);
        QCOMPARE(number(scene, 0, 3, 0), 1.01);
        scene.doc->undoStack()->undo(); // one step back to full precision
        QVERIFY(scene.doc->workbook()->calcSettings().fullPrecision);
        QCOMPARE(number(scene, 0, 3, 0), 1.005);
        // Reset Ignored Errors clears what Ignore Error wrote.
        type(scene, 5, 0, QStringLiteral("'7"));
        scene.grid->setCursorCell(5, 0);
        trigger(scene, ActionId::kCalcErrorChecking);
        QVERIFY(dialogOpened(scene, "errorCheckingDialog"));
        click(scene, "errorCheckIgnore");
        QVERIFY(answer(scene, "errorCheckingDialog", true));
        QCOMPARE(scene.doc->workbook()->sheetAt(0).ignoredErrors().size(), 1);
        trigger(scene, ActionId::kCalcFormulaOptions);
        QVERIFY(dialogOpened(scene, "formulaOptionsDialog"));
        click(scene, "optionsResetIgnored");
        QVERIFY(answer(scene, "formulaOptionsDialog", true));
        QVERIFY(scene.doc->workbook()->sheetAt(0).ignoredErrors().isEmpty());
    }

    void aCircularReferenceWarnsOnceAndIsListed()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QVERIFY(scene.host.formulas()->circularText().isEmpty());
        QVERIFY(!scene.host.actions()->entry(QStringLiteral("calcCircularReferencesAction"))->isEnabled());
        type(scene, 0, 0, QStringLiteral("=B1+1"));
        type(scene, 0, 1, QStringLiteral("=A1*2"));
        QVERIFY(dialogOpened(scene, "circularWarningDialog")); // Excel's warning
        QVERIFY(answer(scene, "circularWarningDialog", true));
        QCOMPARE(cell(scene, 0, 0, 0), Value(Err::Circular));
        QCOMPARE(scene.host.formulas()->circularCells().size(), 2);
        QCOMPARE(scene.host.formulas()->circularText(), QStringLiteral("Circular References: A1"));
        QVERIFY(scene.host.statusInfo().contains(QStringLiteral("Circular References: A1")));
        QVERIFY(scene.host.actions()->entry(QStringLiteral("calcCircularReferencesAction"))->isEnabled());
        // Not again for the next edit of the loop; the menu lists the cells and goes to one.
        type(scene, 0, 1, QStringLiteral("=A1*3"));
        QTest::qWait(300);
        QVERIFY(!popup(scene, "circularWarningDialog")->property("visible").toBool());
        trigger(scene, ActionId::kCalcCircularReferences);
        QTRY_VERIFY(scene.item(QStringLiteral("circularItem_1")) != nullptr);
        QCOMPARE(prop(scene, "circularItem_1", "text"), QStringLiteral("B1"));
        scene.host.formulas()->goToCircular(1);
        QCOMPARE(scene.grid->cursorCol(), 1);
        QCOMPARE(scene.grid->cursorRow(), 0);
        type(scene, 0, 1, QStringLiteral("7")); // the loop is broken
        QVERIFY(scene.host.formulas()->circularCells().isEmpty());
        QVERIFY(!scene.host.actions()->entry(QStringLiteral("calcCircularReferencesAction"))->isEnabled());
        QVERIFY(!scene.host.statusInfo().contains(QStringLiteral("Circular References")));
    }

    void theRecoveryPayloadCarriesTheFormulasTabState()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("'123"));
        trigger(scene, ActionId::kCalcShowFormulas);
        trigger(scene, ActionId::kCalcCalcManual);
        QVERIFY(scene.host.formulas()->addWatch(QStringLiteral("A1")).isEmpty());
        scene.grid->setCursorCell(0, 0);
        trigger(scene, ActionId::kCalcErrorChecking);
        QVERIFY(dialogOpened(scene, "errorCheckingDialog"));
        click(scene, "errorCheckIgnore");
        QVERIFY(answer(scene, "errorCheckingDialog", true));
        SpreadsheetDocument restored;
        QString error;
        QVERIFY2(restored.loadRecovery(scene.doc->recoverySnapshot(), &error), qPrintable(error));
        QVERIFY(restored.workbook()->sheetAt(0).showFormulas());
        QCOMPARE(restored.workbook()->calcSettings().mode, QindaOffice::Calc::CalcSettings::Mode::Manual);
        QCOMPARE(restored.workbook()->sheetAt(0).watches().size(), 1);
        QVERIFY(restored.workbook()->sheetAt(0).watches().first() == (CellAddr{0, 0}));
        QCOMPARE(restored.workbook()->sheetAt(0).ignoredErrors().size(), 1);
        QVERIFY(restored.workbook()->sheetAt(0).ignoredErrors().first().ranges.first().topLeft == (CellAddr{0, 0}));
        QVERIFY(restored.workbook()->sheetAt(0).isErrorIgnored({0, 0}, QindaOffice::Calc::ErrorRule::NumberAsText));
    }
};

CALC_TEST_MAIN(CalcFormulasCalcUiTest)
#include "tst_calc_formulas_calc_ui.moc"
