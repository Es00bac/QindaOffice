// SPDX-License-Identifier: GPL-3.0-or-later
// M106 (D-123): the Find and Replace dialog with its options and Find All, the
// Clear menu and sheet grouping (Ctrl+click and Shift+click on the tabs, typing,
// formatting, clearing, rows and Fill Across Worksheets on every grouped sheet
// as one undo step) — through the real window, with undo.

#include "calc_edit_support.h"

#include "qindacalc/src/calc_editing.h"

#include <QSignalSpy>
#include <QTemporaryDir>

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::M106Edit;
namespace App = QindaOffice::Apps::QindaCalc;

class CalcGroupUiTest final : public QObject {
    Q_OBJECT

private slots:
    void nonadjacentRowsAndColumnsEditEveryGroupedSheetInOneStep()
    {
        Scene scene(QSize(1280,760)); QVERIFY2(scene.ready(),qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window)); threeSheets(scene);
        for (int sheet=0;sheet<2;++sheet) for (int row=0;row<7;++row)
            scene.doc->workbook()->setCellValue(sheet,{row,0},Calc::Value(double(row+1)));
        scene.doc->setSheetGroup({0,1}); scene.doc->undoStack()->clear();
        scene.grid->setSelectionState({{{1,0},{1,Calc::Sheet::kMaxCols-1}},{{4,0},{4,Calc::Sheet::kMaxCols-1}}},{1,3});
        trigger(scene,ActionId::kCalcInsertRows);
        QCOMPARE(scene.doc->undoStack()->count(),1);
        for (int sheet=0;sheet<2;++sheet) {
            QCOMPARE(shown(scene,2,0,sheet),QStringLiteral("2")); QCOMPARE(shown(scene,6,0,sheet),QStringLiteral("5"));
        }
        QCOMPARE(scene.grid->selectionAreas().size(),2);
        grab(scene,QStringLiteral("M106-nonadjacent-rows-1280"));
        // The generic Delete Cells route recognizes the logical full-row areas.
        trigger(scene,ActionId::kCalcDeleteCells);
        QCOMPARE(scene.doc->undoStack()->count(),2);
        for (int sheet=0;sheet<2;++sheet) QCOMPARE(shown(scene,4,0,sheet),QStringLiteral("5"));
        scene.doc->undoStack()->undo(); QCOMPARE(shown(scene,6,0,1),QStringLiteral("5"));
        scene.doc->undoStack()->undo(); QCOMPARE(shown(scene,4,0,1),QStringLiteral("5"));
        scene.doc->undoStack()->redo(); QCOMPARE(shown(scene,6,0,1),QStringLiteral("5"));
        scene.grid->setSelectionState({{{0,0},{0,0}},{{0,2},{0,2}}},{0,0});
        QVERIFY(scene.host.editing()->applyCells(QStringLiteral("insert"),3).isEmpty());
        QCOMPARE(shown(scene,6,1,1),QStringLiteral("5"));
        QCOMPARE(scene.grid->selectionAreas().size(),2);
    }
    void groupedLineRefusalChangesNothingEvenOnAnEarlierWritableSheet()
    {
        Scene scene(QSize(520,760)); QVERIFY2(scene.ready(),qPrintable(scene.error)); threeSheets(scene);
        auto &book=*scene.doc->workbook();
        for (int sheet=0;sheet<2;++sheet) book.setCellValue(sheet,{4,0},Calc::Value(5.0));
        scene.doc->setSheetGroup({0,1}); scene.doc->undoStack()->clear();
        auto p=book.sheetAt(1).protection(); p.enabled=true; p.deleteRows=false; book.sheetAt(1).setProtection(p);
        scene.grid->setSelectionState({{{1,0},{1,0}},{{4,0},{4,0}}},{1,0});
        QVERIFY(!scene.host.editing()->applyCells(QStringLiteral("delete"),2).isEmpty());
        QCOMPARE(scene.doc->undoStack()->count(),0); QCOMPARE(shown(scene,4,0,0),QStringLiteral("5"));
        QCOMPARE(shown(scene,4,0,1),QStringLiteral("5"));
        // An unlocked used cell is insufficient: blank cells in the row remain locked.
        Calc::CellStyle unlocked; unlocked.locked=false;
        book.sheetAt(1).setStyleIdAt({4,0},book.addStyle(unlocked));
        QVERIFY(!scene.doc->editLines({{{4,0},{4,0}}},true,false)); QCOMPARE(scene.doc->undoStack()->count(),0);
        for (const int row:{1,4}) book.sheetAt(1).setRowStyleId(row,book.addStyle(unlocked));
        QVERIFY(scene.host.editing()->applyCells(QStringLiteral("delete"),2).isEmpty()); QCOMPARE(scene.doc->undoStack()->count(),1);
        QVERIFY(Calc::isBlank(book.cellValue(0,4,0))); QVERIFY(Calc::isBlank(book.cellValue(1,4,0)));
        // Partial disjoint cell shifts must not edit only the primary rectangle.
        scene.doc->undoStack()->undo(); scene.grid->setSelectionState({{{1,0},{1,0}},{{4,0},{4,0}}},{1,0});
        QVERIFY(!scene.host.editing()->applyCells(QStringLiteral("delete"),0).isEmpty());
        QCOMPARE(shown(scene,4,0,0),QStringLiteral("5"));
        grab(scene,QStringLiteral("M106-nonadjacent-rows-520"));
    }

    // ---- Find and Replace ----
    void ctrlFAndCtrlHOpenTheDialogAndFindAllListsTheHits()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("alpha"));
        type(scene, 4, 1, QStringLiteral("beta alpha"));
        type(scene, 9, 2, QStringLiteral("ALPHA"));
        type(scene, 9, 3, QStringLiteral("=\"alp\"&\"ha\""));
        trigger(scene, ActionId::kEditFind);
        QVERIFY(dialogOpened(scene, "findReplaceDialog"));
        QVERIFY(!scene.item(QStringLiteral("findReplaceWith"))->isVisible()); // Find has no Replace row
        QVariantMap options{{QStringLiteral("what"), QStringLiteral("alpha")}, {QStringLiteral("lookIn"), 1}};
        const QVariantList all = scene.host.editing()->findAllWith(options);
        QCOMPARE(all.size(), 4); // case-insensitive, by value: the formula's text too
        QCOMPARE(all.first().toMap().value(QStringLiteral("cell")).toString(), QStringLiteral("$A$1"));
        QCOMPARE(all.last().toMap().value(QStringLiteral("formula")).toString(), QStringLiteral("=\"alp\"&\"ha\""));
        scene.host.editing()->selectHits(all);
        QVERIFY(scene.grid->selectionAreas().size() >= 2);
        // Find Next steps through them and F3 repeats the search.
        scene.grid->setCursorCell(0, 0);
        QVERIFY(scene.host.editing()->findNextWith(options, true));
        QCOMPARE(scene.grid->cursorRow(), 4);
        trigger(scene, ActionId::kEditFindNext);
        QCOMPARE(scene.grid->cursorRow(), 9);
        trigger(scene, ActionId::kEditFindPrevious);
        QCOMPARE(scene.grid->cursorRow(), 4);
        QVERIFY(answer(scene, "findReplaceDialog", false));
        // Ctrl+H shows the Replace row.
        trigger(scene, ActionId::kEditReplace);
        QVERIFY(dialogOpened(scene, "findReplaceDialog"));
        QVERIFY(scene.item(QStringLiteral("findReplaceWith"))->isVisible());
        QVERIFY(scene.item(QStringLiteral("findReplaceAllButton"))->isVisible());
    }

    void replaceAllCountsAndIsOneUndoStepWithOptions()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("alpha"));
        type(scene, 4, 1, QStringLiteral("beta alpha"));
        type(scene, 9, 2, QStringLiteral("ALPHA"));
        const int before = scene.doc->undoStack()->count();
        QVariantMap options{{QStringLiteral("what"), QStringLiteral("alpha")}, {QStringLiteral("matchCase"), true}, {QStringLiteral("lookIn"), 0}};
        QCOMPARE(scene.host.editing()->replaceAllWith(options, QStringLiteral("omega")), 2);
        QCOMPARE(input(scene, 0, 0), QStringLiteral("omega"));
        QCOMPARE(input(scene, 4, 1), QStringLiteral("beta omega"));
        QCOMPARE(input(scene, 9, 2), QStringLiteral("ALPHA"));
        QCOMPARE(scene.doc->undoStack()->count(), before + 1);
        QCOMPARE(scene.host.statusMessage(), QStringLiteral("All done. We made 2 replacement(s)."));
        scene.doc->undoStack()->undo();
        QCOMPARE(input(scene, 0, 0), QStringLiteral("alpha"));
        // Match entire cell contents, wildcards.
        options = {{QStringLiteral("what"), QStringLiteral("a*a")}, {QStringLiteral("entireCell"), true}, {QStringLiteral("lookIn"), 0}};
        QCOMPARE(scene.host.editing()->findAllWith(options).size(), 2); // alpha, ALPHA
        options = {{QStringLiteral("what"), QStringLiteral("zzz")}};
        QVERIFY(!scene.host.editing()->findNextWith(options, true));
        QVERIFY2(scene.host.statusMessage().startsWith(QStringLiteral("We couldn't find")), qPrintable(scene.host.statusMessage()));
    }

    // ---- the Clear menu ----
    void theClearMenuTakesOffExactlyWhatItNames()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        const auto dress = [&scene] {
            scene.doc->undoStack()->clear();
            type(scene, 1, 1, QStringLiteral("42"));
            select(scene, 1, 1, 1, 1);
            trigger(scene, ActionId::kFormatBold);
            scene.doc->setComment({1, 1}, Calc::CellComment{QStringLiteral("tester"), QStringLiteral("a note")});
            Calc::Hyperlink linkTo;
            linkTo.range = Calc::CellRange{{1, 1}, {1, 1}};
            linkTo.address = QStringLiteral("https://example.org/");
            scene.doc->setHyperlink(linkTo.range, linkTo);
        };
        const auto note = [&scene] { return scene.doc->workbook()->sheetAt(0).commentAt({1, 1}) != nullptr; };
        const auto link = [&scene] { return !scene.doc->workbook()->sheetAt(0).hyperlinks().isEmpty(); };
        dress();
        QVERIFY(note() && link() && isBold(scene, 1, 1));
        trigger(scene, ActionId::kCalcClearFormats);
        QVERIFY(!isBold(scene, 1, 1));
        QCOMPARE(shown(scene, 1, 1), QStringLiteral("42"));
        QVERIFY(note() && link());
        scene.doc->undoStack()->undo();
        trigger(scene, ActionId::kCalcClearContents);
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 1, 1)));
        QVERIFY(isBold(scene, 1, 1));
        scene.doc->undoStack()->undo();
        trigger(scene, ActionId::kCalcClearNotes);
        QVERIFY(!note());
        QCOMPARE(shown(scene, 1, 1), QStringLiteral("42"));
        QVERIFY(link());
        scene.doc->undoStack()->undo();
        trigger(scene, ActionId::kCalcClearHyperlinks); // the link goes; the blue underline is a format
        QVERIFY(!link());
        scene.doc->undoStack()->undo();
        trigger(scene, ActionId::kCalcRemoveHyperlinks); // the link and its look
        QVERIFY(!link());
        QVERIFY(isBold(scene, 1, 1));
        scene.doc->undoStack()->undo();
        trigger(scene, ActionId::kCalcClearAll);
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 1, 1)));
        QVERIFY(!note() && !link() && !isBold(scene, 1, 1));
        QCOMPARE(scene.doc->undoStack()->count(), 4 + 1); // dressing (value, bold, note, link) + the one Clear
        scene.doc->undoStack()->undo();
        QVERIFY(note() && link() && isBold(scene, 1, 1));
    }

    // ---- sheet groups ----
    void ctrlAndShiftClickOnTabsGroupSheetsAndEditsApplyToAll()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        threeSheets(scene);
        QTest::qWait(100);
        QVERIFY(scene.item(QStringLiteral("tab_2")) != nullptr);
        QVERIFY(!scene.doc->isGrouped());
        QVERIFY(!scene.host.title().contains(QStringLiteral("[Group]")));
        clickTab(scene, 1, Qt::ControlModifier); // Ctrl+click adds the sheet and shows it
        QCOMPARE(scene.doc->groupedSheets(), (QList<qint32>{0, 1}));
        QCOMPARE(scene.doc->activeSheet(), qint32(1));
        QVERIFY2(scene.host.title().contains(QStringLiteral("[Group]")), qPrintable(scene.host.title()));
        QTRY_VERIFY(scene.item(QStringLiteral("sheetGroupMark_0"))->isVisible());
        QVERIFY(scene.item(QStringLiteral("sheetGroupMark_1"))->isVisible());
        QVERIFY(!scene.item(QStringLiteral("sheetGroupMark_2"))->isVisible());
        // Typing on one sheet types on both: one undo step.
        scene.grid->setCursorCell(0, 0);
        const int before = scene.doc->undoStack()->count();
        type(scene, 0, 0, QStringLiteral("shared"));
        QCOMPARE(scene.doc->undoStack()->count(), before + 1);
        QCOMPARE(shown(scene, 0, 0, 0), QStringLiteral("shared"));
        QCOMPARE(shown(scene, 0, 0, 1), QStringLiteral("shared"));
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(2, 0, 0)));
        // Formatting.
        trigger(scene, ActionId::kFormatBold);
        QVERIFY(isBold(scene, 0, 0, 0) && isBold(scene, 0, 0, 1) && !isBold(scene, 0, 0, 2));
        scene.doc->undoStack()->undo();
        QVERIFY(!isBold(scene, 0, 0, 0) && !isBold(scene, 0, 0, 1));
        // Undo of the typing restores both sheets and the group with the active sheet.
        scene.doc->undoStack()->undo();
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 0, 0)));
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(1, 0, 0)));
        QCOMPARE(scene.doc->activeSheet(), qint32(1));
        QVERIFY(scene.doc->isGrouped());
        // A redo does the typing on both again and stays on the sheet that was on show.
        scene.doc->undoStack()->redo();
        QCOMPARE(shown(scene, 0, 0, 0), QStringLiteral("shared"));
        QCOMPARE(shown(scene, 0, 0, 1), QStringLiteral("shared"));
        QCOMPARE(scene.doc->activeSheet(), qint32(1));
        scene.doc->undoStack()->undo();
        // Shift+click selects the run from the active sheet to the clicked one.
        clickTab(scene, 0);
        QVERIFY2(scene.doc->isGrouped(), "a plain click on a sheet of the group keeps the group");
        QCOMPARE(scene.doc->activeSheet(), qint32(0));
        clickTab(scene, 2, Qt::ShiftModifier);
        QCOMPARE(scene.doc->groupedSheets(), (QList<qint32>{0, 1, 2}));
        QCOMPARE(scene.doc->activeSheet(), qint32(0));
        // Ctrl+click on a grouped sheet takes it out again.
        clickTab(scene, 1, Qt::ControlModifier);
        QCOMPARE(scene.doc->groupedSheets(), (QList<qint32>{0, 2}));
        // A plain click on a sheet outside ends the group.
        clickTab(scene, 1);
        QVERIFY(!scene.doc->isGrouped());
        QVERIFY(!scene.host.title().contains(QStringLiteral("[Group]")));
        QCOMPARE(scene.doc->activeSheet(), qint32(1));
    }

    // A workbook saved with two grouped tabs opens grouped; a lone selected tab (every Excel
    // workbook has one) opens as no group, and a group the active sheet is not part of gains it.
    void theGroupIsSavedAndALoneSelectedTabLoadsAsNoGroup()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        {
            Scene scene(QSize(1280, 760));
            QVERIFY2(scene.ready(), qPrintable(scene.error));
            threeSheets(scene);
            type(scene, 0, 0, QStringLiteral("kept"));
            scene.doc->setSheetGroup({0, 2});
            QString error;
            QVERIFY2(scene.doc->save(dir.filePath(QStringLiteral("group.xlsx")), &error), qPrintable(error));
            scene.doc->setSheetGroup({});
            scene.doc->workbook()->sheetAt(1).setTabSelected(true); // Excel's lone tab
            QVERIFY2(scene.doc->save(dir.filePath(QStringLiteral("lone.xlsx")), &error), qPrintable(error));
        }
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QString error;
        QVERIFY2(scene.doc->load(dir.filePath(QStringLiteral("group.xlsx")), &error), qPrintable(error));
        QCOMPARE(scene.doc->groupedSheets(), (QList<qint32>{0, 2}));
        QVERIFY2(scene.doc->groupedSheets().contains(scene.doc->activeSheet()), "the active sheet is in the group");
        QVERIFY2(scene.doc->load(dir.filePath(QStringLiteral("lone.xlsx")), &error), qPrintable(error));
        QVERIFY(!scene.doc->isGrouped());
        for (qint32 i = 0; i < 3; ++i) {
            QVERIFY2(!scene.doc->workbook()->sheetAt(i).isTabSelected(), "a lone selection is dropped");
        }
    }

    // Crash recovery keeps the group (the journal's snapshot carries each sheet's selected tab).
    void theGroupSurvivesCrashRecovery()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        threeSheets(scene);
        scene.doc->setSheetGroup({0, 1});
        type(scene, 0, 0, QStringLiteral("typed on two"));
        const QByteArray snapshot = scene.doc->recoverySnapshot();
        App::SpreadsheetDocument other;
        QString error;
        QVERIFY2(other.loadRecovery(snapshot, &error), qPrintable(error));
        QCOMPARE(other.groupedSheets(), (QList<qint32>{0, 1}));
        QCOMPARE(Calc::toText(other.workbook()->cellValue(1, 0, 0)), QStringLiteral("typed on two"));
    }

    void groupedRowsClearAndFillAcrossSheetsAreOneStepEach()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        threeSheets(scene);
        scene.doc->setSheetGroup({0, 1});
        QVERIFY(scene.doc->isGrouped());
        // Row insertion and deletion on every grouped sheet.
        scene.doc->applyInput({0, 0}, QStringLiteral("top"));
        scene.doc->undoStack()->clear();
        scene.doc->insertRows(0, 2);
        QCOMPARE(shown(scene, 2, 0, 0), QStringLiteral("top"));
        QCOMPARE(shown(scene, 2, 0, 1), QStringLiteral("top"));
        QCOMPARE(scene.doc->undoStack()->count(), 1);
        scene.doc->undoStack()->undo();
        QCOMPARE(shown(scene, 0, 0, 1), QStringLiteral("top"));
        // Clearing.
        select(scene, 0, 0, 0, 0);
        trigger(scene, ActionId::kCalcClearContents);
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 0, 0)));
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(1, 0, 0)));
        scene.doc->undoStack()->undo();
        QCOMPARE(shown(scene, 0, 0, 1), QStringLiteral("top"));
        // Fill ▸ Across Worksheets: sheet one's block goes to the other grouped sheet, not to the third.
        scene.doc->setSheetGroup({0, 1});
        scene.doc->setActiveSheet(0);
        scene.doc->undoStack()->clear();
        scene.doc->workbook()->setCellValue(0, {5, 1}, Calc::Value(7.0));
        scene.doc->workbook()->setCellValue(0, {6, 1}, Calc::Value(8.0));
        select(scene, 5, 1, 6, 1);
        QSignalSpy asked(scene.host.editing(), &App::CalcEditing::fillAcrossRequested);
        trigger(scene, ActionId::kCalcFillAcrossSheets);
        QCOMPARE(asked.count(), 1);
        QCOMPARE(scene.host.editing()->applyFillAcross(0), QString());
        QCOMPARE(shown(scene, 5, 1, 1), QStringLiteral("7"));
        QCOMPARE(shown(scene, 6, 1, 1), QStringLiteral("8"));
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(2, 5, 1)));
        QCOMPARE(scene.doc->undoStack()->count(), 1);
        scene.doc->undoStack()->undo();
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(1, 5, 1)));
        // Ungroup Sheets.
        trigger(scene, ActionId::kCalcUngroupSheets);
        QVERIFY(!scene.doc->isGrouped());
        QVERIFY(!scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcFillAcrossSheets))->isEnabled());
        // Without a group, Across Worksheets says so and changes nothing.
        QVERIFY(!scene.host.editing()->applyFillAcross(0).isEmpty());
        // Select All Sheets.
        trigger(scene, ActionId::kCalcSelectAllSheets);
        QCOMPARE(scene.doc->groupedSheets(), (QList<qint32>{0, 1, 2}));
    }
};

CALC_TEST_MAIN(CalcGroupUiTest)
#include "tst_calc_group_ui.moc"
