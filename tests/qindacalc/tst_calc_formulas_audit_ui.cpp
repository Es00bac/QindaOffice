// SPDX-License-Identifier: GPL-3.0-or-later
// M104 (D-121) through the real QindaCalc window: Formula Auditing's arrows and
// indicators. Trace Precedents / Dependents level by level and Remove Arrows,
// Trace Error, other-sheet and error arrows, Show Formulas, and the green
// error indicators with background checking switched off.
// QQO_GRAB_DIR saves the dialogs and the tab at 1280 and 520.

#include "calc_formulas_support.h"

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::M104;
using QindaOffice::Calc::CellAddr;
using QindaOffice::Calc::CellRange;
using QindaOffice::Calc::Err;
using QindaOffice::Calc::Value;

class CalcFormulasAuditUiTest : public QObject {
    Q_OBJECT

private slots:
    void init() { forgetRecents(); }

    void tracePrecedentsAndDependentsLevelByLevelAndRemoveArrows()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("2"));
        type(scene, 0, 1, QStringLiteral("=A1*3"));   // B1
        type(scene, 3, 1, QStringLiteral("=B1+A1"));  // B4
        type(scene, 3, 3, QStringLiteral("=B4*10"));  // D4
        scene.grid->setCursorCell(3, 3);
        QTest::qWait(150);
        const QPointF origin = scene.grid->mapToScene(QPointF(0, 0));
        const QRect gridArea(origin.toPoint(), QSize(int(scene.grid->width()), int(scene.grid->height())));
        const int blueBefore = pixelsOf(scene.window->grabWindow(), gridArea, kBlue, 40);
        QVERIFY(!scene.host.actions()->entry(QStringLiteral("calcRemoveArrowsAction"))->isEnabled());
        trigger(scene, ActionId::kCalcTracePrecedents);
        QCOMPARE(scene.grid->auditArrows().size(), 1); // B4 → D4
        QVERIFY(scene.grid->auditArrows().first().tail == (CellRange{{3, 1}, {3, 1}}));
        QVERIFY(scene.grid->auditArrows().first().head == (CellAddr{3, 3}));
        QVERIFY(!scene.grid->auditArrows().first().error);
        QVERIFY(scene.host.actions()->entry(QStringLiteral("calcRemoveArrowsAction"))->isEnabled());
        QTest::qWait(150);
        grab(scene, QStringLiteral("M104-trace-precedents-level1-1280"));
        const int blueAfter = pixelsOf(scene.window->grabWindow(), gridArea, kBlue, 40);
        QVERIFY2(blueAfter > blueBefore + 15, qPrintable(QStringLiteral("blue pixels %1 → %2").arg(blueBefore).arg(blueAfter)));
        // Again: one level further (B1→B4, A1→B4); again: A1→B1 as well.
        trigger(scene, ActionId::kCalcTracePrecedents);
        QCOMPARE(scene.grid->auditArrows().size(), 3);
        trigger(scene, ActionId::kCalcTracePrecedents);
        QCOMPARE(scene.grid->auditArrows().size(), 4);
        QTest::qWait(150);
        grab(scene, QStringLiteral("M104-trace-precedents-1280"));
        trigger(scene, ActionId::kCalcTracePrecedents); // nothing further: Excel beeps, we say so
        QCOMPARE(scene.grid->auditArrows().size(), 4);
        QVERIFY(scene.host.statusMessage().contains(QStringLiteral("no more levels")));
        // Dependents: the cells that read a constant of their own.
        type(scene, 10, 0, QStringLiteral("7"));
        type(scene, 10, 2, QStringLiteral("=A11+1"));
        scene.grid->setCursorCell(10, 0);
        trigger(scene, ActionId::kCalcTraceDependents);
        QCOMPARE(scene.grid->auditArrows().size(), 5);
        // Remove Arrows: the precedent ones, the dependent ones, all.
        trigger(scene, ActionId::kCalcRemovePrecedentArrows);
        QCOMPARE(scene.grid->auditArrows().size(), 1);
        QVERIFY(scene.grid->auditArrows().first().head == (CellAddr{10, 2}));
        trigger(scene, ActionId::kCalcRemoveDependentArrows);
        QVERIFY(scene.grid->auditArrows().isEmpty());
        QVERIFY(!scene.host.actions()->entry(QStringLiteral("calcRemoveArrowsAction"))->isEnabled());
        scene.grid->setCursorCell(0, 0);
        trigger(scene, ActionId::kCalcTracePrecedents); // A1 holds no formula
        QVERIFY(scene.grid->auditArrows().isEmpty());
        QVERIFY(scene.host.statusMessage().contains(QStringLiteral("Trace Precedents")));
        scene.grid->setCursorCell(3, 3);
        trigger(scene, ActionId::kCalcTracePrecedents);
        QCOMPARE(scene.grid->auditArrows().size(), 1);
        trigger(scene, ActionId::kCalcRemoveArrows);
        QVERIFY(scene.grid->auditArrows().isEmpty());
        // An error source is a red arrow.
        type(scene, 5, 0, QStringLiteral("=1/0"));
        type(scene, 5, 1, QStringLiteral("=A6+1"));
        scene.grid->setCursorCell(5, 1);
        trigger(scene, ActionId::kCalcTracePrecedents);
        QCOMPARE(scene.grid->auditArrows().size(), 1);
        QVERIFY(scene.grid->auditArrows().first().error);
        QTest::qWait(150);
        grab(scene, QStringLiteral("M104-trace-error-1280"));
        trigger(scene, ActionId::kCalcRemoveArrows);
        // Another sheet's precedent is a worksheet icon, drawn off the sheet.
        scene.doc->insertSheet(QStringLiteral("Other"));
        scene.host.setActiveSheet(0);
        type(scene, 7, 0, QStringLiteral("=Other!A1+1"));
        scene.grid->setCursorCell(7, 0);
        trigger(scene, ActionId::kCalcTracePrecedents);
        QCOMPARE(scene.grid->auditArrows().size(), 1);
        QVERIFY(scene.grid->auditArrows().first().tailOffSheet);
        // The arrows belong to the sheet on show.
        scene.host.setActiveSheet(1);
        QVERIFY(scene.grid->auditArrows().isEmpty());
        scene.host.setActiveSheet(0);
        QCOMPARE(scene.grid->auditArrows().size(), 1);
        // A structural edit moves the cells the arrows were drawn for: they are dropped, not left pointing at the wrong ones.
        scene.doc->insertRows(0, 1);
        QVERIFY(scene.grid->auditArrows().isEmpty());
    }

    void traceErrorFollowsAnErrorBackToItsSource()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("=1/0"));
        type(scene, 1, 0, QStringLiteral("=A1+1"));
        type(scene, 2, 0, QStringLiteral("=A2*2"));
        scene.grid->setCursorCell(2, 0);
        QVERIFY(scene.host.actions()->entry(QStringLiteral("calcTraceErrorAction"))->isEnabled());
        trigger(scene, ActionId::kCalcTraceError);
        QCOMPARE(scene.grid->auditArrows().size(), 2); // A2 → A3 and A1 → A2, both red
        for (const auto &arrow : scene.grid->auditArrows()) {
            QVERIFY(arrow.error);
        }
        scene.grid->setCursorCell(0, 5); // an empty cell shows no error
        QVERIFY(!scene.host.actions()->entry(QStringLiteral("calcTraceErrorAction"))->isEnabled());
    }

    void showFormulasAndTheErrorIndicators()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("5"));
        type(scene, 0, 1, QStringLiteral("=A1*2"));
        type(scene, 1, 0, QStringLiteral("'123")); // a number stored as text
        scene.grid->setCursorCell(0, 1);
        QTest::qWait(150);
        const QImage plain = scene.window->grabWindow();
        const int steps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcShowFormulas);
        QVERIFY(scene.doc->workbook()->sheetAt(0).showFormulas());
        QVERIFY(scene.host.actions()->entry(QStringLiteral("calcShowFormulasAction"))->isChecked());
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        QTest::qWait(150);
        QVERIFY2(scene.window->grabWindow() != plain, "the formula takes the place of the value");
        grab(scene, QStringLiteral("M104-show-formulas-1280"));
        trigger(scene, ActionId::kCalcShowFormulas);
        QVERIFY(!scene.doc->workbook()->sheetAt(0).showFormulas());
        QVERIFY(!scene.host.actions()->entry(QStringLiteral("calcShowFormulasAction"))->isChecked());
        scene.doc->undoStack()->undo(); // the second toggle
        QVERIFY(scene.doc->workbook()->sheetAt(0).showFormulas());
        QVERIFY(scene.host.actions()->entry(QStringLiteral("calcShowFormulasAction"))->isChecked()); // the tab follows an undo
        scene.doc->undoStack()->undo();
        QVERIFY(!scene.doc->workbook()->sheetAt(0).showFormulas());
        // The green indicator in A2's top-left corner, for Excel's number-stored-as-text rule.
        const auto greenAtA2 = [&scene]() {
            QTest::qWait(200);
            const QPointF corner = scene.grid->mapToScene(QPointF(scene.grid->headerWidth() + scene.grid->colLeftForTest(0),
                                                                  scene.grid->headerHeight() + scene.grid->rowTopForTest(1)));
            return pixelsOf(scene.window->grabWindow(), QRect(corner.toPoint(), QSize(8, 8)), kGreen, 30);
        };
        const int green = greenAtA2();
        QVERIFY2(green >= 6, qPrintable(QString::number(green)));
        QCOMPARE(scene.host.formulas()->errorsAtCursor().size(), 0);
        scene.grid->setCursorCell(1, 0);
        QCOMPARE(scene.host.formulas()->errorsAtCursor().size(), 1);
        QCOMPARE(scene.host.formulas()->errorsAtCursor().first().toMap().value(QStringLiteral("title")).toString(),
                 QStringLiteral("Number Stored as Text"));
        // Background checking switched off: the indicator is gone.
        QVariantMap options = scene.host.formulas()->errorOptionsState();
        QVERIFY(options.value(QStringLiteral("background")).toBool());
        options.insert(QStringLiteral("background"), false);
        scene.host.formulas()->applyErrorOptions(options, false);
        QVERIFY(greenAtA2() < 3);
    }
};

CALC_TEST_MAIN(CalcFormulasAuditUiTest)
#include "tst_calc_formulas_audit_ui.moc"
