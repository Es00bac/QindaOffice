// SPDX-License-Identifier: GPL-3.0-or-later
// M104 (D-121) through the real QindaCalc window: Defined Names. Name Manager
// (New, Edit with a rename following into formulas, Delete, Filter, the
// Refers-to box), Define Name with a LAMBDA, a comment and a sheet scope, Create
// from Selection, Paste Names and Paste List, each one undo step and carried by
// the recovery payload.
// QQO_GRAB_DIR saves the dialogs and the tab at 1280 and 520.

#include "calc_formulas_support.h"

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::M104;
using QindaOffice::Calc::CellAddr;
using QindaOffice::Calc::CellRange;
using QindaOffice::Calc::Err;
using QindaOffice::Calc::Value;

class CalcFormulasNamesUiTest : public QObject {
    Q_OBJECT

private slots:
    void init() { forgetRecents(); }

    void nameManagerNewEditAndDeleteEachOneUndoStep_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("1280") << 1280;
        QTest::newRow("520") << 520;
    }
    void nameManagerNewEditAndDeleteEachOneUndoStep()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fill(scene);
        scene.grid->setCursorCell(0, 1);
        scene.grid->setCursorCell(4, 1, true); // B1:B5
        const int steps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcNameManager);
        QVERIFY(dialogOpened(scene, "nameManagerDialog"));
        click(scene, "nameNew");
        QVERIFY(dialogOpened(scene, "nameEditDialog"));
        QCOMPARE(text(scene, "nameEditRefersTo"), QStringLiteral("=Sheet1!$B$1:$B$5")); // the selection
        setText(scene, "nameEditName", QStringLiteral("Sales"));
        setText(scene, "nameEditComment", QStringLiteral("monthly sales"));
        QVERIFY(answer(scene, "nameEditDialog", true));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        QCOMPARE(nameRows(scene), QStringList{QStringLiteral("Sales==Sheet1!$B$1:$B$5")});
        const QVariantMap sales = scene.host.formulas()->nameEntries().first().toMap();
        QCOMPARE(sales.value(QStringLiteral("value")).toString(), QStringLiteral("{10;20;30;40;50}"));
        QCOMPARE(sales.value(QStringLiteral("comment")).toString(), QStringLiteral("monthly sales"));
        QCOMPARE(sales.value(QStringLiteral("scopeName")).toString(), QStringLiteral("Workbook"));
        type(scene, 0, 3, QStringLiteral("=SUM(Sales)"));
        QCOMPARE(cell(scene, 0, 0, 3), Value(150.0));
        // Excel's rules refuse a bad name, and the dialog says why.
        QVERIFY(dialogOpened(scene, "nameManagerDialog"));
        QTRY_COMPARE(popup(scene, "nameManagerDialog")->property("entries").toList().size(), 1);
        click(scene, "nameNew");
        QVERIFY(dialogOpened(scene, "nameEditDialog"));
        setText(scene, "nameEditName", QStringLiteral("2fast"));
        setText(scene, "nameEditRefersTo", QStringLiteral("=1"));
        QVERIFY(refused(scene, "nameEditDialog"));
        QVERIFY2(!prop(scene, "nameEditError", "text").isEmpty(), "the refusal is shown");
        setText(scene, "nameEditName", QStringLiteral("sales")); // there already, case aside
        QVERIFY(refused(scene, "nameEditDialog"));
        QVERIFY(prop(scene, "nameEditError", "text").contains(QStringLiteral("already exists")));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 2); // the =SUM(Sales) typing, nothing from the refusals
        QVERIFY(answer(scene, "nameEditDialog", false));
        // Edit: a rename follows into the formulas that use the name.
        QVERIFY(dialogOpened(scene, "nameManagerDialog"));
        QObject *manager = popup(scene, "nameManagerDialog");
        manager->setProperty("selected", 0);
        click(scene, "nameEdit");
        QVERIFY(dialogOpened(scene, "nameEditDialog"));
        QCOMPARE(text(scene, "nameEditName"), QStringLiteral("Sales"));
        QVERIFY(!scene.item(QStringLiteral("nameEditScope"))->property("enabled").toBool()); // the scope is fixed
        setText(scene, "nameEditName", QStringLiteral("Revenue"));
        QVERIFY(answer(scene, "nameEditDialog", true));
        QCOMPARE(scene.doc->inputTextAt({0, 3}), QStringLiteral("=SUM(Revenue)"));
        QCOMPARE(cell(scene, 0, 0, 3), Value(150.0));
        QCOMPARE(nameRows(scene), QStringList{QStringLiteral("Revenue==Sheet1!$B$1:$B$5")});
        // The filter, and the Refers-to box under the list.
        QVERIFY(dialogOpened(scene, "nameManagerDialog"));
        manager->setProperty("filter", 6); // Table Names
        QCOMPARE(manager->property("shown").toList().size(), 0);
        manager->setProperty("filter", 2); // Names Scoped to Workbook
        QCOMPARE(manager->property("shown").toList().size(), 1);
        manager->setProperty("filter", 3); // Names with Errors
        QCOMPARE(manager->property("shown").toList().size(), 0);
        manager->setProperty("filter", 0);
        manager->setProperty("selected", 0);
        QTRY_COMPARE(text(scene, "nameRefersTo"), QStringLiteral("=Sheet1!$B$1:$B$5"));
        grab(scene, QStringLiteral("M104-name-manager-%1").arg(width));
        setText(scene, "nameRefersTo", QStringLiteral("=Sheet1!$B$1:$B$3"));
        click(scene, "nameRefersApply");
        QCOMPARE(cell(scene, 0, 0, 3), Value(60.0));
        scene.doc->undoStack()->undo();
        QCOMPARE(cell(scene, 0, 0, 3), Value(150.0));
        // Delete: the formula shows #NAME?, and undo brings the name back.
        manager->setProperty("selected", 0);
        click(scene, "nameDelete");
        QVERIFY(scene.host.formulas()->nameEntries().isEmpty());
        QCOMPARE(cell(scene, 0, 0, 3), Value(Err::Name));
        scene.doc->undoStack()->undo();
        QCOMPARE(nameRows(scene), QStringList{QStringLiteral("Revenue==Sheet1!$B$1:$B$5")});
        QCOMPARE(cell(scene, 0, 0, 3), Value(150.0));
        QVERIFY(answer(scene, "nameManagerDialog", true));
        // The name box goes to the name's range.
        scene.grid->setCursorCell(9, 9);
        scene.host.commitNameBox(QStringLiteral("Revenue"));
        QVERIFY(scene.grid->selectionRange() == (CellRange{{0, 1}, {4, 1}}));
    }

    void aLambdaNameItsCommentAndASheetScopeSurviveTheDialogs()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        trigger(scene, ActionId::kCalcDefineName);
        QVERIFY(dialogOpened(scene, "nameEditDialog"));
        setText(scene, "nameEditName", QStringLiteral("Twice"));
        setText(scene, "nameEditRefersTo", QStringLiteral("=LAMBDA(x,x*2)"));
        setText(scene, "nameEditComment", QStringLiteral("doubles"));
        QVERIFY(answer(scene, "nameEditDialog", true));
        type(scene, 0, 0, QStringLiteral("=Twice(21)"));
        QCOMPARE(cell(scene, 0, 0, 0), Value(42.0));
        const QVariantMap entry = scene.host.formulas()->nameEntries().first().toMap();
        QCOMPARE(entry.value(QStringLiteral("refersTo")).toString(), QStringLiteral("=LAMBDA(x,x*2)"));
        QCOMPARE(entry.value(QStringLiteral("comment")).toString(), QStringLiteral("doubles"));
        // The crash-recovery payload carries the name with its comment.
        {
            SpreadsheetDocument restored;
            QString error;
            QVERIFY2(restored.loadRecovery(scene.doc->recoverySnapshot(), &error), qPrintable(error));
            bool found = false;
            for (const auto &name : QindaOffice::Calc::listNames(*restored.workbook(), 0, {0, 0})) {
                if (name.name == QLatin1String("Twice")) {
                    found = true;
                    QCOMPARE(name.comment, QStringLiteral("doubles"));
                    QCOMPARE(name.refersTo, QStringLiteral("=LAMBDA(x,x*2)"));
                }
            }
            QVERIFY(found);
        }
        // Undo takes the name away again, redo puts it back.
        scene.doc->undoStack()->undo(); // =Twice(21)
        scene.doc->undoStack()->undo(); // Define Name
        QVERIFY(scene.host.formulas()->nameEntries().isEmpty());
        scene.doc->undoStack()->redo();
        scene.doc->undoStack()->redo();
        QCOMPARE(cell(scene, 0, 0, 0), Value(42.0));
        QCOMPARE(scene.host.formulas()->nameEntries().size(), 1);
        // A sheet scope, chosen in the dialog.
        scene.doc->insertSheet(QStringLiteral("Second"));
        scene.host.setActiveSheet(1);
        trigger(scene, ActionId::kCalcDefineName);
        QVERIFY(dialogOpened(scene, "nameEditDialog"));
        setText(scene, "nameEditName", QStringLiteral("Local"));
        setText(scene, "nameEditRefersTo", QStringLiteral("=5"));
        scene.item(QStringLiteral("nameEditScope"))->setProperty("currentIndex", 2); // Workbook, Sheet1, Second
        QVERIFY(answer(scene, "nameEditDialog", true));
        QStringList scopes;
        for (const QVariant &row : scene.host.formulas()->nameEntries()) {
            scopes.append(row.toMap().value(QStringLiteral("name")).toString() + QLatin1Char('@')
                          + row.toMap().value(QStringLiteral("scopeName")).toString());
        }
        QVERIFY2(scopes.contains(QStringLiteral("Local@Second")), qPrintable(scopes.join(QLatin1Char(' '))));
        QVERIFY(scopes.contains(QStringLiteral("Twice@Workbook")));
        // On Second the local name wins in a formula; on Sheet1 it does not exist.
        type(scene, 0, 0, QStringLiteral("=Local+1"));
        QCOMPARE(cell(scene, 1, 0, 0), Value(6.0));
        scene.host.setActiveSheet(0);
        type(scene, 3, 0, QStringLiteral("=Local+1"));
        QCOMPARE(cell(scene, 0, 3, 0), Value(Err::Name));
    }

    void createFromSelectionPasteNamesAndPasteList()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 1, QStringLiteral("Sales"));
        type(scene, 0, 2, QStringLiteral("Cost"));
        type(scene, 1, 0, QStringLiteral("North"));
        type(scene, 2, 0, QStringLiteral("South"));
        for (const auto &[row, col] : {std::pair{1, 1}, {1, 2}, {2, 1}, {2, 2}}) {
            type(scene, row, col, QString::number(row * 10 + col));
        }
        scene.grid->setCursorCell(0, 0);
        scene.grid->setCursorCell(2, 2, true);
        const int steps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcCreateNames);
        QVERIFY(dialogOpened(scene, "createNamesDialog"));
        QVERIFY2(prop(scene, "createNamesSummary", "text").startsWith(QStringLiteral("2 names")), qPrintable(prop(scene, "createNamesSummary", "text")));
        scene.item(QStringLiteral("createNamesLeft"))->setProperty("checked", true);
        call(popup(scene, "createNamesDialog"), "update");
        QTRY_VERIFY(prop(scene, "createNamesSummary", "text").startsWith(QStringLiteral("4 names")));
        grab(scene, QStringLiteral("M104-create-names-1280"));
        QVERIFY(answer(scene, "createNamesDialog", true));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        QCOMPARE(nameRows(scene), (QStringList{QStringLiteral("Cost==Sheet1!$C$2:$C$3"), QStringLiteral("North==Sheet1!$B$2:$C$2"),
                                                QStringLiteral("Sales==Sheet1!$B$2:$B$3"), QStringLiteral("South==Sheet1!$B$3:$C$3")}));
        type(scene, 5, 0, QStringLiteral("=SUM(Sales)+SUM(North)"));
        QCOMPARE(cell(scene, 0, 5, 0), Value(11.0 + 21.0 + 11.0 + 12.0));
        // Choosing it again replaces what is there, and the notice says so.
        scene.grid->setCursorCell(0, 0);
        scene.grid->setCursorCell(2, 2, true);
        trigger(scene, ActionId::kCalcCreateNames);
        QVERIFY(dialogOpened(scene, "createNamesDialog"));
        QVERIFY(prop(scene, "createNamesSummary", "text").contains(QStringLiteral("already exist")));
        QVERIFY(answer(scene, "createNamesDialog", false));
        // Paste Names: the list, then the name into the formula bar.
        scene.grid->setCursorCell(7, 0);
        trigger(scene, ActionId::kCalcPasteNames);
        QVERIFY(dialogOpened(scene, "pasteNamesDialog"));
        QVERIFY(scene.item(QStringLiteral("pasteName_Sales")) != nullptr);
        popup(scene, "pasteNamesDialog")->setProperty("selected", QStringLiteral("Cost"));
        grab(scene, QStringLiteral("M104-paste-names-1280"));
        QVERIFY(answer(scene, "pasteNamesDialog", true));
        QCOMPARE(text(scene, "formulaField"), QStringLiteral("=Cost"));
        // Paste List: every name and what it refers to, as text from the active cell.
        const int before = scene.doc->undoStack()->count();
        scene.grid->setCursorCell(8, 4);
        scene.host.formulas()->pasteNameList();
        QCOMPARE(scene.doc->inputTextAt({8, 4}), QStringLiteral("Cost"));
        QCOMPARE(cell(scene, 0, 8, 5), Value(QStringLiteral("=Sheet1!$C$2:$C$3")));
        QCOMPARE(cell(scene, 0, 11, 4), Value(QStringLiteral("South")));
        QCOMPARE(scene.doc->undoStack()->count(), before + 1);
        scene.doc->undoStack()->undo();
        QVERIFY(scene.doc->inputTextAt({8, 4}).isEmpty());
        // Use in Formula's menu list: the names this sheet can use.
        QCOMPARE(scene.host.formulas()->nameChoices().size(), 4);
    }

    void aNamesReferenceIsPickedFromTheGridAndNamesItsSheet()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fill(scene);
        scene.grid->setCursorCell(7, 7);
        trigger(scene, ActionId::kCalcDefineName);
        QVERIFY(dialogOpened(scene, "nameEditDialog"));
        setText(scene, "nameEditName", QStringLiteral("Picked"));
        click(scene, "nameEditRefersToPick");
        QVERIFY(dialogClosed(scene, "nameEditDialog"));
        QVERIFY(dialogOpened(scene, "pickBar"));
        scene.grid->setCursorCell(0, 1);
        scene.grid->setCursorCell(2, 1, true);
        QCOMPARE(scene.host.formulas()->pickText(), QStringLiteral("Sheet1!$B$1:$B$3")); // a name's reference is absolute and names its sheet
        QVERIFY(answer(scene, "pickBar", true));
        QVERIFY(dialogOpened(scene, "nameEditDialog"));
        QCOMPARE(text(scene, "nameEditRefersTo"), QStringLiteral("=Sheet1!$B$1:$B$3"));
        QVERIFY(answer(scene, "nameEditDialog", true));
        type(scene, 0, 3, QStringLiteral("=SUM(Picked)"));
        QCOMPARE(number(scene, 0, 0, 3), 60.0);
    }
};

CALC_TEST_MAIN(CalcFormulasNamesUiTest)
#include "tst_calc_formulas_names_ui.moc"
