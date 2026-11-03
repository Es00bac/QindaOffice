// SPDX-License-Identifier: GPL-3.0-or-later
// M104 (D-121) through the real QindaCalc window: the Function Library.
// The tab between Page Layout and Data and every function a command; Insert
// Function (search, categories, the list) into Function Arguments (a field per
// argument, each value, the result, OK enters the formula as one undo step); an
// existing call reopened by its caret; a reference picked from the grid while the
// dialog is collapsed; the category drop-downs and AutoSum's variants.
// QQO_GRAB_DIR saves the dialogs and the tab at 1280 and 520.

#include "calc_formulas_support.h"

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::M104;
using QindaOffice::Calc::CellAddr;
using QindaOffice::Calc::CellRange;
using QindaOffice::Calc::Err;
using QindaOffice::Calc::Value;

class CalcFormulasLibraryUiTest : public QObject {
    Q_OBJECT

private slots:
    void init() { forgetRecents(); }

    void theFormulasTabSitsBetweenPageLayoutAndDataAndEveryFunctionIsACommand()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QQuickItem *ribbon = scene.item(QStringLiteral("officeRibbon"));
        QVERIFY(ribbon != nullptr);
        const QStringList tabs = QindaOffice::Test::callStrings(ribbon, "layoutTabIds");
        const int formulas = int(tabs.indexOf(QStringLiteral("formulas")));
        QVERIFY(formulas > 0);
        QCOMPARE(tabs.at(formulas - 1), QStringLiteral("pageLayout"));
        QCOMPARE(tabs.at(formulas + 1), QStringLiteral("data"));
        // Every function the engine catalogues is a command with a stable id, reachable from the ribbon's
        // category drop-downs; the panel's menu has only the Function Library's category entries.
        const QStringList reachable = QindaOffice::Test::callStrings(ribbon, "commandIds");
        QSet<QString> ids;
        for (const QString &name : QindaOffice::Calc::catalogueNames()) {
            QString id = QStringLiteral("calcFunction_") + name;
            id.replace(QLatin1Char('.'), QLatin1Char('_'));
            QVERIFY2(scene.host.actions()->contains(id), qPrintable(id));
            QVERIFY2(reachable.contains(id), qPrintable(id + QStringLiteral(" is not on the ribbon")));
            ids.insert(id);
        }
        QCOMPARE(ids.size(), QindaOffice::Calc::catalogueNames().size()); // no two functions share an id
        QVERIFY(ids.size() >= 500);
        QVERIFY(scene.host.actions()->contains(QStringLiteral("calcFunction_T_DIST_2T")));
        QVERIFY(scene.host.actions()->contains(QStringLiteral("calcFunction_LAMBDA")));
        const auto *library = scene.host.menuTree()->find(QStringLiteral("calcFunctionLibraryMenu"));
        QVERIFY(library != nullptr);
        QCOMPARE(library->children.size(), 12); // Excel's categories but the two lists
        QStringList menuIds;
        QindaOffice::Test::collectMenuActions(scene.host.menuTree()->topLevel(), menuIds);
        for (const QString &id : std::as_const(menuIds)) {
            QVERIFY2(!id.startsWith(QLatin1String("calcFunction_")), qPrintable(id)); // 505 items would be half the panel's budget
        }
        for (const char *id : {"calcInsertFunctionAction", "calcAutoSumAverageAction", "calcNameManagerAction", "calcDefineNameAction",
                               "calcPasteNamesAction", "calcCreateNamesAction", "calcTracePrecedentsAction", "calcTraceDependentsAction",
                               "calcRemoveArrowsAction", "calcShowFormulasAction", "calcErrorCheckingAction", "calcTraceErrorAction",
                               "calcCircularReferencesAction", "calcEvaluateFormulaAction", "calcWatchWindowAction",
                               "calcCalcAutomaticAction", "calcCalcExceptTablesAction", "calcCalcManualAction", "calcCalculateNowAction",
                               "calcCalculateSheetAction", "calcFormulaOptionsAction", "calcFunctionCategory_Statistical"}) {
            QVERIFY2(menuIds.contains(QString::fromLatin1(id)), id);
        }
        // Excel's keys: Shift+F3, Ctrl+F3, F3, Ctrl+Shift+F3, Ctrl+`, F9, Shift+F9; Find Next made way for F3.
        const auto shortcut = [&](const char *id) { return scene.host.actions()->entry(QString::fromLatin1(id))->shortcutText(); };
        QCOMPARE(shortcut("calcInsertFunctionAction"), QStringLiteral("Shift+F3"));
        QCOMPARE(shortcut("calcNameManagerAction"), QStringLiteral("Ctrl+F3"));
        QCOMPARE(shortcut("calcPasteNamesAction"), QStringLiteral("F3"));
        QCOMPARE(shortcut("calcCreateNamesAction"), QStringLiteral("Ctrl+Shift+F3"));
        QCOMPARE(shortcut("calcShowFormulasAction"), QStringLiteral("Ctrl+`"));
        QCOMPARE(shortcut("calcCalculateNowAction"), QStringLiteral("F9"));
        QCOMPARE(shortcut("calcCalculateSheetAction"), QStringLiteral("Shift+F9"));
        QCOMPARE(shortcut("editFindNextAction"), QStringLiteral("Shift+F4"));
        QCOMPARE(shortcut("editFindPreviousAction"), QStringLiteral("Ctrl+Shift+F4"));
    }

    void theTabAtBothWidthsKeepsEveryCommandInsideTheRibbon_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("1280") << 1280;
        QTest::newRow("520") << 520;
    }
    void theTabAtBothWidthsKeepsEveryCommandInsideTheRibbon()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QQuickItem *ribbon = scene.item(QStringLiteral("officeRibbon"));
        QVariant ok;
        QMetaObject::invokeMethod(ribbon, "activateTab", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, QStringLiteral("formulas")));
        QVERIFY(ok.toBool());
        QTest::qWait(200);
        // The squeeze: every item of the tab, visible and inside the ribbon.
        const QStringList items = QindaOffice::Test::callStrings(ribbon, "tabItemIds", QStringLiteral("formulas"));
        QVERIFY(items.size() > 20);
        for (const QString &item : items) {
            QQuickItem *slot = QindaOffice::Test::findNamed(ribbon, QStringLiteral("ribbonItem_") + item);
            QVERIFY2(slot != nullptr, qPrintable(item));
            const QRectF r = slot->mapRectToItem(ribbon, QRectF(0, 0, slot->width(), slot->height()));
            QVERIFY2(slot->isVisible() && r.width() > 0 && r.height() > 0 && r.right() <= ribbon->width() + 0.5, qPrintable(item));
        }
        grab(scene, QStringLiteral("M104-formulas-tab-%1").arg(width));
    }

    void insertFunctionThenFunctionArgumentsEntersTheFormula_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("1280") << 1280;
        QTest::newRow("520") << 520;
    }
    void insertFunctionThenFunctionArgumentsEntersTheFormula()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fill(scene);
        scene.grid->setCursorCell(0, 3);
        const int steps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcInsertFunction);
        QVERIFY(dialogOpened(scene, "insertFunctionDialog"));
        QObject *insert = popup(scene, "insertFunctionDialog");
        // Categories are Excel's, with Most Recently Used and All first.
        const QStringList categories = scene.host.formulas()->functionCategories();
        QCOMPARE(categories.mid(0, 3), (QStringList{QStringLiteral("Most Recently Used"), QStringLiteral("All"), QStringLiteral("Financial")}));
        QCOMPARE(categories.size(), 14);
        QVERIFY(scene.host.formulas()->functionList(QStringLiteral("Financial"), QString()).size() >= 50);
        // Search: a word of the name or of the description; the best name is selected.
        setText(scene, "functionSearch", QStringLiteral("average"));
        call(insert, "refresh");
        QTRY_VERIFY(scene.item(QStringLiteral("function_AVERAGE")) != nullptr);
        QVERIFY(scene.item(QStringLiteral("function_AVERAGEIF")) != nullptr);
        QVERIFY(scene.item(QStringLiteral("function_SUM")) == nullptr);
        setText(scene, "functionSearch", QStringLiteral("sum"));
        call(insert, "refresh");
        QTRY_VERIFY(scene.item(QStringLiteral("function_SUM")) != nullptr);
        QCOMPARE(insert->property("selected").toString(), QStringLiteral("SUM"));
        QCOMPARE(text(scene, "functionSyntax"), QStringLiteral("SUM(number1, [number2], …)"));
        QVERIFY(text(scene, "functionDescription").contains(QStringLiteral("Adds all the numbers")));
        // A category lists its functions.
        setText(scene, "functionSearch", QString());
        insert->setProperty("category", QStringLiteral("Date & Time"));
        call(insert, "refresh");
        QTRY_VERIFY(scene.item(QStringLiteral("function_TODAY")) != nullptr);
        QVERIFY(scene.item(QStringLiteral("function_SUM")) == nullptr);
        setText(scene, "functionSearch", QStringLiteral("sum"));
        call(insert, "refresh");
        QTRY_VERIFY(scene.item(QStringLiteral("function_SUM")) != nullptr);
        grab(scene, QStringLiteral("M104-insert-function-%1").arg(width));
        QVERIFY(answer(scene, "insertFunctionDialog", true));
        // OK opens Function Arguments for it.
        QVERIFY(dialogOpened(scene, "functionArgumentsDialog"));
        QObject *args = popup(scene, "functionArgumentsDialog");
        QVERIFY(text(scene, "functionArgumentsSyntax").startsWith(QStringLiteral("SUM(")));
        QVERIFY(scene.item(QStringLiteral("functionArg_0")) != nullptr);
        QVERIFY(scene.item(QStringLiteral("functionArg_1")) != nullptr); // number1 and [number2]
        QVERIFY(scene.item(QStringLiteral("functionArg_2")) == nullptr);
        call(args, "setValue", 0, QStringLiteral("A1:A3"));
        call(args, "setValue", 1, QStringLiteral("B1"));
        QTRY_VERIFY(scene.item(QStringLiteral("functionArg_2")) != nullptr); // a field more once the last is used
        QCOMPARE(text(scene, "functionArgValue_0"), QStringLiteral("= {1;2;3}"));
        QCOMPARE(text(scene, "functionArgValue_1"), QStringLiteral("= 10"));
        QCOMPARE(prop(scene, "functionResult", "value"), QStringLiteral("16"));
        QCOMPARE(prop(scene, "functionFormula", "value"), QStringLiteral("=SUM(A1:A3,B1)"));
        grab(scene, QStringLiteral("M104-function-arguments-%1").arg(width));
        QVERIFY(answer(scene, "functionArgumentsDialog", true));
        QCOMPARE(scene.doc->inputTextAt({0, 3}), QStringLiteral("=SUM(A1:A3,B1)"));
        QCOMPARE(cell(scene, 0, 0, 3), Value(16.0));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1); // one undo step
        scene.doc->undoStack()->undo();
        QVERIFY(scene.doc->inputTextAt({0, 3}).isEmpty());
        // SUM is now the most recently used function, and the dialog opens on that list.
        QCOMPARE(scene.host.formulas()->recentFunctions().first(), QStringLiteral("SUM"));
        trigger(scene, ActionId::kCalcInsertFunction);
        QVERIFY(dialogOpened(scene, "insertFunctionDialog"));
        QCOMPARE(popup(scene, "insertFunctionDialog")->property("category").toString(), QStringLiteral("Most Recently Used"));
        QVERIFY(scene.item(QStringLiteral("function_SUM")) != nullptr);
        QVERIFY(answer(scene, "insertFunctionDialog", false));
        // A call that does not parse is refused in the dialog, and OK stays unavailable.
        scene.host.formulas()->openFunction(QStringLiteral("IF"));
        QVERIFY(dialogOpened(scene, "functionArgumentsDialog"));
        call(popup(scene, "functionArgumentsDialog"), "setValue", 0, QStringLiteral("SUM("));
        QTRY_VERIFY(!prop(scene, "functionArgumentsError", "text").isEmpty());
        QVERIFY(!popup(scene, "functionArgumentsDialog")->property("primaryEnabled").toBool());
        QVERIFY(answer(scene, "functionArgumentsDialog", false));
        QVERIFY(scene.doc->inputTextAt({0, 3}).isEmpty());
    }

    void aCallInTheFormulaIsFoundByTheCaretAndReopensWithItsArguments()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fill(scene);
        const QString formula = QStringLiteral("=SUM(A1:A3)+MAX(B1,B2,B3)*2");
        // The innermost call under the caret, its arguments and where it sits in the text.
        const QVariantMap sum = scene.host.formulas()->functionDialogState(QString(), formula, 5);
        QCOMPARE(sum.value(QStringLiteral("name")).toString(), QStringLiteral("SUM"));
        QCOMPARE(sum.value(QStringLiteral("values")).toStringList(), QStringList{QStringLiteral("A1:A3")});
        QCOMPARE(sum.value(QStringLiteral("start")).toInt(), 1);
        QCOMPARE(sum.value(QStringLiteral("end")).toInt(), 11);
        const QVariantMap max = scene.host.formulas()->functionDialogState(QString(), formula, 20);
        QCOMPARE(max.value(QStringLiteral("name")).toString(), QStringLiteral("MAX"));
        QCOMPARE(max.value(QStringLiteral("values")).toStringList(), (QStringList{QStringLiteral("B1"), QStringLiteral("B2"), QStringLiteral("B3")}));
        QCOMPARE(max.value(QStringLiteral("start")).toInt(), 12);
        QCOMPARE(max.value(QStringLiteral("end")).toInt(), 25);
        QVERIFY(!scene.host.formulas()->functionDialogState(QString(), formula, 26).value(QStringLiteral("found")).toBool()); // on "*2"
        QVERIFY(!scene.host.formulas()->functionDialogState(QString(), QStringLiteral("=A1+B1"), 3).value(QStringLiteral("found")).toBool());
        QVERIFY(!scene.host.formulas()->functionDialogState(QString(), QStringLiteral("SUM(A1)"), 3).value(QStringLiteral("found")).toBool()); // not a formula
        const QVariantMap nested = scene.host.formulas()->functionDialogState(QString(), QStringLiteral("=IF(A1>0,SUM(B1:B2),0)"), 14);
        QCOMPARE(nested.value(QStringLiteral("name")).toString(), QStringLiteral("SUM"));
        const QVariantMap outer = scene.host.formulas()->functionDialogState(QString(), QStringLiteral("=IF(A1>0,SUM(B1:B2),0)"), 7);
        QCOMPARE(outer.value(QStringLiteral("name")).toString(), QStringLiteral("IF"));
        QCOMPARE(outer.value(QStringLiteral("values")).toStringList().size(), 3);
        QCOMPARE(scene.host.formulas()->functionDialogState(QString(), QStringLiteral("=SUM(A1,"), 6).value(QStringLiteral("name")).toString(),
                 QStringLiteral("SUM")); // a call still being typed
        // From the window: fx on a cell with a formula opens the call at the start of it.
        type(scene, 0, 3, formula);
        scene.grid->setCursorCell(0, 3);
        trigger(scene, ActionId::kCalcInsertFunction);
        QVERIFY(dialogOpened(scene, "functionArgumentsDialog"));
        QObject *args = popup(scene, "functionArgumentsDialog");
        QVERIFY(text(scene, "functionArgumentsSyntax").startsWith(QStringLiteral("SUM(")));
        QCOMPARE(text(scene, "functionArg_0"), QStringLiteral("A1:A3"));
        QCOMPARE(prop(scene, "functionResult", "value"), QStringLiteral("6"));
        QCOMPARE(prop(scene, "functionFormula", "value"), formula);
        call(args, "setValue", 0, QStringLiteral("A1:A5"));
        QCOMPARE(prop(scene, "functionFormula", "value"), QStringLiteral("=SUM(A1:A5)+MAX(B1,B2,B3)*2")); // the rest kept
        QVERIFY(answer(scene, "functionArgumentsDialog", true));
        QCOMPARE(scene.doc->inputTextAt({0, 3}), QStringLiteral("=SUM(A1:A5)+MAX(B1,B2,B3)*2"));
        QCOMPARE(cell(scene, 0, 0, 3), Value(15.0 + 60.0));
        // A cell with no call opens Insert Function instead — from the fx button beside the formula bar too.
        scene.grid->setCursorCell(1, 3);
        click(scene, "insertFunctionButton");
        QVERIFY(dialogOpened(scene, "insertFunctionDialog"));
        QVERIFY(answer(scene, "insertFunctionDialog", false));
    }

    void aReferenceIsPickedFromTheGridWhileTheDialogIsCollapsed()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fill(scene);
        scene.doc->insertSheet(QStringLiteral("Other"));
        scene.host.setActiveSheet(0);
        scene.grid->setCursorCell(0, 4);
        scene.host.formulas()->openFunction(QStringLiteral("SUM"));
        QVERIFY(dialogOpened(scene, "functionArgumentsDialog"));
        click(scene, "functionArg_0Pick");
        QVERIFY(dialogClosed(scene, "functionArgumentsDialog")); // collapsed
        QVERIFY(scene.host.formulas()->picking());
        QVERIFY(dialogOpened(scene, "pickBar"));
        // The grid still takes the selection; the bar shows it as a reference.
        scene.grid->setCursorCell(0, 1);
        scene.grid->setCursorCell(2, 1, true);
        QCOMPARE(scene.host.formulas()->pickText(), QStringLiteral("B1:B3"));
        QTRY_COMPARE(text(scene, "pickText"), QStringLiteral("B1:B3"));
        grab(scene, QStringLiteral("M104-pick-bar-1280"));
        QVERIFY(answer(scene, "pickBar", true));
        QVERIFY(!scene.host.formulas()->picking());
        QVERIFY(dialogOpened(scene, "functionArgumentsDialog")); // back, with the reference in the field
        QCOMPARE(text(scene, "functionArg_0"), QStringLiteral("B1:B3"));
        QCOMPARE(prop(scene, "functionResult", "value"), QStringLiteral("60"));
        // Another sheet: the reference names the sheet, and Done returns to the formula's sheet.
        click(scene, "functionArg_0Pick");
        QVERIFY(dialogClosed(scene, "functionArgumentsDialog"));
        QVERIFY(dialogOpened(scene, "pickBar"));
        scene.host.setActiveSheet(1);
        scene.grid->setCursorCell(2, 2);
        QCOMPARE(scene.host.formulas()->pickText(), QStringLiteral("Other!C3"));
        QVERIFY(answer(scene, "pickBar", true));
        QCOMPARE(scene.host.activeSheet(), 0);
        QVERIFY(dialogOpened(scene, "functionArgumentsDialog"));
        QCOMPARE(text(scene, "functionArg_0"), QStringLiteral("Other!C3"));
        // Cancel keeps what the field had.
        click(scene, "functionArg_0Pick");
        QVERIFY(dialogClosed(scene, "functionArgumentsDialog"));
        QVERIFY(dialogOpened(scene, "pickBar"));
        scene.grid->setCursorCell(4, 4);
        QVERIFY(answer(scene, "pickBar", false));
        QVERIFY(dialogOpened(scene, "functionArgumentsDialog"));
        QCOMPARE(text(scene, "functionArg_0"), QStringLiteral("Other!C3"));
        QVERIFY(answer(scene, "functionArgumentsDialog", false));
    }

    void theCategoryMenusAndAutoSumVariants()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fill(scene);
        // A category drop-down's function opens Function Arguments for it.
        scene.host.actions()->trigger(QStringLiteral("calcFunction_PMT"));
        QVERIFY(dialogOpened(scene, "functionArgumentsDialog"));
        QVERIFY(text(scene, "functionArgumentsSyntax").startsWith(QStringLiteral("PMT(")));
        QVERIFY(scene.item(QStringLiteral("functionArg_4")) != nullptr); // rate, nper, pv, [fv], [type]
        QVERIFY(scene.item(QStringLiteral("functionArg_5")) == nullptr);
        QVERIFY(answer(scene, "functionArgumentsDialog", false));
        // The lists the ribbon drops down.
        QVERIFY(scene.host.formulas()->categoryActionIds(QStringLiteral("Financial")).contains(QStringLiteral("calcFunction_PMT")));
        QVERIFY(scene.host.formulas()->categoryActionIds(QStringLiteral("Statistical")).contains(QStringLiteral("calcFunction_STDEV_S")));
        // AutoSum's variants write their function over the numbers above.
        scene.grid->setCursorCell(5, 0);
        scene.host.actions()->trigger(QStringLiteral("calcAutoSumAverageAction"));
        QCOMPARE(scene.doc->inputTextAt({5, 0}), QStringLiteral("=AVERAGE(A1:A5)"));
        QCOMPARE(cell(scene, 0, 5, 0), Value(3.0));
        scene.grid->setCursorCell(5, 1);
        scene.host.actions()->trigger(QStringLiteral("calcAutoSumMaxAction"));
        QCOMPARE(scene.doc->inputTextAt({5, 1}), QStringLiteral("=MAX(B1:B5)"));
        QCOMPARE(cell(scene, 0, 5, 1), Value(50.0));
        scene.grid->setCursorCell(6, 1);
        scene.host.actions()->trigger(QStringLiteral("calcAutoSumCountAction"));
        QCOMPARE(scene.doc->inputTextAt({6, 1}), QStringLiteral("=COUNT(B1:B6)"));
        QCOMPARE(cell(scene, 0, 6, 1), Value(6.0));
        scene.grid->setCursorCell(7, 1);
        scene.host.actions()->trigger(QStringLiteral("calcAutoSumMinAction"));
        QCOMPARE(scene.doc->inputTextAt({7, 1}), QStringLiteral("=MIN(B1:B7)"));
        // More Functions… is Insert Function, even on a cell that holds a call.
        scene.host.actions()->trigger(QStringLiteral("calcAutoSumMoreAction"));
        QVERIFY(dialogOpened(scene, "insertFunctionDialog"));
        QVERIFY(answer(scene, "insertFunctionDialog", false));
        // The panel's Function Library entries open Insert Function on their category.
        scene.host.actions()->trigger(QStringLiteral("calcFunctionCategory_Financial"));
        QVERIFY(dialogOpened(scene, "insertFunctionDialog"));
        QCOMPARE(popup(scene, "insertFunctionDialog")->property("category").toString(), QStringLiteral("Financial"));
        QTRY_VERIFY(scene.item(QStringLiteral("function_PMT")) != nullptr);
        QVERIFY(scene.item(QStringLiteral("function_SUM")) == nullptr);
        QVERIFY(answer(scene, "insertFunctionDialog", false));
        scene.host.actions()->trigger(QStringLiteral("calcFunctionCategory_LookupReference"));
        QVERIFY(dialogOpened(scene, "insertFunctionDialog"));
        QCOMPARE(popup(scene, "insertFunctionDialog")->property("category").toString(), QStringLiteral("Lookup & Reference"));
        QTRY_VERIFY(scene.item(QStringLiteral("function_VLOOKUP")) != nullptr);
        QVERIFY(answer(scene, "insertFunctionDialog", false));
    }
};

CALC_TEST_MAIN(CalcFormulasLibraryUiTest)
#include "tst_calc_formulas_library_ui.moc"
