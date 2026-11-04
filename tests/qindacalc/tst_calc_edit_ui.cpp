// SPDX-License-Identifier: GPL-3.0-or-later
// M106 (D-123): Insert / Delete Cells, drag-and-drop by the selection border,
// a selection of several areas, Go To and Go To Special — through the real
// window, with synthetic mouse events where the gesture is the point, and undo.

#include "calc_edit_support.h"

#include "qindacalc/src/calc_editing.h"

#include <QClipboard>
#include <QSignalSpy>

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::M106Edit;
namespace App = QindaOffice::Apps::QindaCalc;

class CalcEditUiTest final : public QObject {
    Q_OBJECT

private slots:
    // ---- Insert / Delete Cells ----
    void insertAndDeleteCellsAskThenShiftAsOneUndoStep()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 1, 1, QStringLiteral("1"));
        type(scene, 2, 1, QStringLiteral("2"));
        type(scene, 3, 1, QStringLiteral("3"));
        type(scene, 0, 3, QStringLiteral("=B3"));
        select(scene, 1, 1, 1, 1);
        QSignalSpy asked(scene.host.editing(), &App::CalcEditing::cellsDialogRequested);
        trigger(scene, ActionId::kCalcInsertCells);
        QCOMPARE(asked.count(), 1);
        QCOMPARE(asked.first().first().toString(), QStringLiteral("insert"));
        QCOMPARE(scene.host.editing()->cellsDialogState(QStringLiteral("insert")).value(QStringLiteral("range")).toString(),
                 QStringLiteral("B2"));
        const int before = scene.doc->undoStack()->count();
        QCOMPARE(scene.host.editing()->applyCells(QStringLiteral("insert"), 1), QString()); // shift down
        QCOMPARE(scene.doc->undoStack()->count(), before + 1);
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 1, 1)));
        QCOMPARE(shown(scene, 2, 1), QStringLiteral("1"));
        QCOMPARE(shown(scene, 4, 1), QStringLiteral("3"));
        QCOMPARE(input(scene, 0, 3), QStringLiteral("=B4")); // the reference followed the cell
        scene.doc->undoStack()->undo();
        QCOMPARE(shown(scene, 1, 1), QStringLiteral("1"));
        QCOMPARE(input(scene, 0, 3), QStringLiteral("=B3"));
        // Delete Cells, shift up, then left.
        select(scene, 2, 1, 2, 1);
        trigger(scene, ActionId::kCalcDeleteCells);
        QCOMPARE(asked.last().first().toString(), QStringLiteral("delete"));
        QCOMPARE(scene.host.editing()->applyCells(QStringLiteral("delete"), 1), QString());
        QCOMPARE(shown(scene, 2, 1), QStringLiteral("3"));
        QCOMPARE(input(scene, 0, 3), QStringLiteral("=#REF!")); // its cell is gone
        scene.doc->undoStack()->undo();
        QCOMPARE(shown(scene, 2, 1), QStringLiteral("2"));
        type(scene, 1, 2, QStringLiteral("x"));
        select(scene, 1, 1, 1, 1);
        QCOMPARE(scene.host.editing()->applyCells(QStringLiteral("delete"), 0), QString()); // shift left
        QCOMPARE(shown(scene, 1, 1), QStringLiteral("x"));
        // Whole rows selected: Insert Cells inserts rows, with no question.
        scene.doc->undoStack()->undo();
        scene.grid->selectRow(5, false);
        asked.clear();
        trigger(scene, ActionId::kCalcInsertCells);
        QCOMPARE(asked.count(), 0);
        QVERIFY(scene.doc->undoStack()->text(scene.doc->undoStack()->index() - 1).contains(QStringLiteral("row"), Qt::CaseInsensitive));
    }

    void insertCopiedCellsPutsTheCopyInAndShiftsTheRest()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("10"));
        type(scene, 1, 0, QStringLiteral("20"));
        type(scene, 4, 3, QStringLiteral("old"));
        QSignalSpy asked(scene.host.editing(), &App::CalcEditing::cellsDialogRequested);
        select(scene, 0, 0, 1, 0);
        trigger(scene, ActionId::kCalcInsertCopiedCells);
        QVERIFY2(!scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcInsertCopiedCells))->isEnabled(),
                 "nothing has been copied yet");
        QCOMPARE(asked.count(), 0);
        trigger(scene, ActionId::kEditCopy);
        select(scene, 4, 3, 4, 3);
        QVERIFY(scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcInsertCopiedCells))->isEnabled());
        trigger(scene, ActionId::kCalcInsertCopiedCells);
        QCOMPARE(asked.count(), 1);
        QCOMPARE(asked.first().first().toString(), QStringLiteral("insertCopied"));
        const int before = scene.doc->undoStack()->count();
        QCOMPARE(scene.host.editing()->applyCells(QStringLiteral("insertCopied"), 1), QString()); // shift down
        QCOMPARE(scene.doc->undoStack()->count(), before + 1);
        QCOMPARE(shown(scene, 4, 3), QStringLiteral("10"));
        QCOMPARE(shown(scene, 5, 3), QStringLiteral("20"));
        QCOMPARE(shown(scene, 6, 3), QStringLiteral("old"));
        QCOMPARE(shown(scene, 0, 0), QStringLiteral("10")); // the source stays
        scene.doc->undoStack()->undo();
        QCOMPARE(shown(scene, 4, 3), QStringLiteral("old"));
    }

    // ---- drag and drop by the border ----
    void draggingTheBorderMovesCopiesAndInserts()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("7"));
        type(scene, 1, 0, QStringLiteral("8"));
        type(scene, 0, 3, QStringLiteral("=A1+A2"));
        // Plain drag: moved, and the formula that read the cells follows them.
        select(scene, 0, 0, 1, 0);
        int before = scene.doc->undoStack()->count();
        dragBorder(scene, borderOf(scene, 0, 0, 1, 0), 4, 2);
        QCOMPARE(scene.doc->undoStack()->count(), before + 1);
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 0, 0)));
        QCOMPARE(shown(scene, 4, 2), QStringLiteral("7"));
        QCOMPARE(shown(scene, 5, 2), QStringLiteral("8"));
        QCOMPARE(input(scene, 0, 3), QStringLiteral("=C5+C6"));
        QCOMPARE(scene.grid->selectionRange().topLeft.row, qint32(4)); // the selection travelled
        scene.doc->undoStack()->undo();
        QCOMPARE(shown(scene, 0, 0), QStringLiteral("7"));
        QCOMPARE(input(scene, 0, 3), QStringLiteral("=A1+A2"));
        // Ctrl: copied, the source stays and the formula keeps reading it.
        select(scene, 0, 0, 1, 0);
        dragBorder(scene, borderOf(scene, 0, 0, 1, 0), 4, 2, Qt::ControlModifier);
        QCOMPARE(shown(scene, 0, 0), QStringLiteral("7"));
        QCOMPARE(shown(scene, 4, 2), QStringLiteral("7"));
        QCOMPARE(shown(scene, 5, 2), QStringLiteral("8"));
        QCOMPARE(input(scene, 0, 3), QStringLiteral("=A1+A2"));
        scene.doc->undoStack()->undo();
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 4, 2)));
        // Shift: inserted between the cells at the drop, the rest shift down.
        type(scene, 6, 5, QStringLiteral("below"));
        type(scene, 7, 5, QStringLiteral("below2"));
        select(scene, 0, 0, 1, 0);
        before = scene.doc->undoStack()->count();
        dragBorder(scene, borderOf(scene, 0, 0, 1, 0), 6, 5, Qt::ShiftModifier);
        QCOMPARE(scene.doc->undoStack()->count(), before + 1);
        QCOMPARE(shown(scene, 6, 5), QStringLiteral("7"));
        QCOMPARE(shown(scene, 7, 5), QStringLiteral("8"));
        QCOMPARE(shown(scene, 8, 5), QStringLiteral("below"));
        QCOMPARE(shown(scene, 9, 5), QStringLiteral("below2"));
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 0, 0)));
        scene.doc->undoStack()->undo();
        QCOMPARE(shown(scene, 6, 5), QStringLiteral("below"));
        QCOMPARE(shown(scene, 0, 0), QStringLiteral("7"));
    }

    // ---- several areas ----
    void ctrlClickBuildsSeveralAreasAndTheNameBoxListsThem()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("1"));
        type(scene, 2, 2, QStringLiteral("2"));
        type(scene, 4, 4, QStringLiteral("3"));
        type(scene, 5, 4, QStringLiteral("4"));
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, centre(scene, 0, 0));
        ctrlClick(scene, 2, 2);
        // Ctrl+drag adds a block.
        const QPoint from = centre(scene, 4, 4);
        const QPoint to = centre(scene, 5, 4);
        QTest::mousePress(scene.window, Qt::LeftButton, Qt::ControlModifier, from);
        QTest::mouseMove(scene.window, (from + to) / 2);
        QTest::mouseMove(scene.window, to);
        QTest::mouseRelease(scene.window, Qt::LeftButton, Qt::ControlModifier, to);
        QCOMPARE(scene.grid->selectionAreas().size(), 3);
        QCOMPARE(scene.host.cursorText(), QStringLiteral("A1,C3,E5:E6"));
        QVERIFY2(scene.host.statusInfo().contains(QStringLiteral("Sum: 10")), qPrintable(scene.host.statusInfo()));
        QVERIFY2(scene.host.statusInfo().contains(QStringLiteral("Count: 4")), qPrintable(scene.host.statusInfo()));
        // A plain click leaves them again.
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, centre(scene, 9, 9));
        QCOMPARE(scene.grid->selectionAreas().size(), 1);
        // Typing the areas in the name box selects them.
        scene.host.commitNameBox(QStringLiteral("B2:B3,D4"));
        QCOMPARE(scene.grid->selectionAreas().size(), 2);
        QCOMPARE(scene.host.cursorText(), QStringLiteral("B2:B3,D4"));
    }

    void formattingAndClearingActOnEveryAreaAsOneStep()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("a"));
        type(scene, 2, 2, QStringLiteral("b"));
        type(scene, 4, 1, QStringLiteral("c"));
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, centre(scene, 0, 0));
        ctrlClick(scene, 2, 2);
        ctrlClick(scene, 4, 1);
        const int steps = scene.doc->undoStack()->index();
        trigger(scene, ActionId::kFormatBold);
        QVERIFY(isBold(scene, 0, 0) && isBold(scene, 2, 2) && isBold(scene, 4, 1));
        QVERIFY(!isBold(scene, 1, 1));
        scene.doc->undoStack()->undo(); // ONE undo takes all three back
        QCOMPARE(scene.doc->undoStack()->index(), steps);
        QVERIFY(!isBold(scene, 0, 0) && !isBold(scene, 2, 2) && !isBold(scene, 4, 1));
        scene.doc->undoStack()->redo();
        QVERIFY(isBold(scene, 4, 1));
        // Clear Contents (the Delete key) clears each area and keeps the look.
        trigger(scene, ActionId::kCalcClearContents);
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 0, 0)));
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 2, 2)));
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 4, 1)));
        QVERIFY(isBold(scene, 2, 2));
        scene.doc->undoStack()->undo();
        QCOMPARE(shown(scene, 2, 2), QStringLiteral("b"));
        // Clear All takes the look too.
        trigger(scene, ActionId::kCalcClearAll);
        QVERIFY(!isBold(scene, 2, 2));
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 4, 1)));
    }

    void copyAndCutRefuseSeveralAreas()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("a"));
        type(scene, 2, 2, QStringLiteral("b"));
        QGuiApplication::clipboard()->setText(QStringLiteral("sentinel"));
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, centre(scene, 0, 0));
        ctrlClick(scene, 2, 2);
        trigger(scene, ActionId::kEditCopy);
        QCOMPARE(scene.host.statusMessage(), QStringLiteral("This action won't work on multiple selections."));
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("sentinel"));
        trigger(scene, ActionId::kEditCut);
        QCOMPARE(shown(scene, 0, 0), QStringLiteral("a")); // nothing was cut
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("sentinel"));
    }

    void addToSelectionModeMakesPlainClicksAddAreas()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, centre(scene, 1, 1));
        trigger(scene, ActionId::kCalcSelectionAddMode); // Shift+F8
        QVERIFY(scene.grid->addMode());
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, centre(scene, 3, 3));
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, centre(scene, 5, 5));
        QCOMPARE(scene.grid->selectionAreas().size(), 3);
        trigger(scene, ActionId::kCalcSelectionAddMode);
        QVERIFY(!scene.grid->addMode());
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, centre(scene, 7, 7));
        QCOMPARE(scene.grid->selectionAreas().size(), 1);
    }

    // ---- Go To, Go To Special ----
    void goToSelectsReferencesNamesAndSaysWhenInvalid()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        scene.doc->insertSheet(QStringLiteral("Other"));
        scene.host.setActiveSheet(0);
        scene.doc->defineName(QStringLiteral("Totals"), Calc::RangeRef{{}, Calc::CellRange{{6, 6}, {8, 7}}});
        QSignalSpy asked(scene.host.editing(), &App::CalcEditing::goToRequested);
        trigger(scene, ActionId::kCalcGoTo);
        QCOMPARE(asked.count(), 1);
        QCOMPARE(scene.host.editing()->goTo(QStringLiteral("B2:C3,E5")), QString());
        QCOMPARE(scene.host.cursorText(), QStringLiteral("B2:C3,E5"));
        QCOMPARE(scene.host.editing()->goTo(QStringLiteral("Totals")), QString());
        QCOMPARE(scene.grid->areasText(), QStringLiteral("G7:H9"));
        QCOMPARE(scene.host.cursorText(), QStringLiteral("G7")); // one area: the name box shows the active cell
        QCOMPARE(scene.host.editing()->goTo(QStringLiteral("Other!D4")), QString());
        QCOMPARE(scene.doc->activeSheet(), qint32(1));
        QCOMPARE(scene.grid->areasText(), QStringLiteral("D4"));
        QCOMPARE(scene.host.editing()->goTo(QStringLiteral("not a reference ((")), QStringLiteral("Reference isn't valid."));
        QCOMPARE(scene.host.editing()->goTo(QStringLiteral("Nowhere!A1")), QStringLiteral("Reference isn't valid."));
        const QVariantMap state = scene.host.editing()->goToState();
        QVERIFY(state.value(QStringLiteral("names")).toStringList().contains(QStringLiteral("Totals")));
        QCOMPARE(state.value(QStringLiteral("recent")).toStringList().first(), QStringLiteral("Other!D4"));
    }

    void goToSpecialSelectsByKindAndSaysWhenNothingMatches()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("1"));
        type(scene, 1, 0, QStringLiteral("text"));
        type(scene, 2, 0, QStringLiteral("=A1*2"));
        type(scene, 4, 0, QStringLiteral("=1/0"));
        type(scene, 0, 2, QStringLiteral("5"));
        select(scene, 0, 0, 4, 0);
        QSignalSpy asked(scene.host.editing(), &App::CalcEditing::goToSpecialRequested);
        trigger(scene, ActionId::kCalcGoToSpecial);
        QCOMPARE(asked.count(), 1);
        // Formulas whose result is a number (the error is left out), within the selection.
        QCOMPARE(scene.host.editing()->applyGoToSpecial({{QStringLiteral("kind"), 2}, {QStringLiteral("text"), false},
                                                          {QStringLiteral("logicals"), false}, {QStringLiteral("errors"), false}}),
                 QString());
        QCOMPARE(scene.grid->areasText(), QStringLiteral("A3"));
        // Constants: the number and the text.
        select(scene, 0, 0, 4, 0);
        QCOMPARE(scene.host.editing()->applyGoToSpecial({{QStringLiteral("kind"), 1}}), QString());
        QCOMPARE(scene.grid->areasText(), QStringLiteral("A1:A2"));
        // Blanks: A4 (one cell selected searches the whole sheet, so keep a block).
        select(scene, 0, 0, 4, 0);
        QCOMPARE(scene.host.editing()->applyGoToSpecial({{QStringLiteral("kind"), 3}}), QString());
        QCOMPARE(scene.grid->areasText(), QStringLiteral("A4"));
        // Last cell.
        QCOMPARE(scene.host.editing()->applyGoToSpecial({{QStringLiteral("kind"), 11}}), QString());
        QCOMPARE(scene.grid->areasText(), QStringLiteral("C5"));
        // Notes: none yet.
        select(scene, 0, 0, 4, 0);
        const QString none = scene.host.editing()->applyGoToSpecial({{QStringLiteral("kind"), 0}});
        QCOMPARE(none, QStringLiteral("No cells were found."));
        QCOMPARE(scene.grid->areasText(), QStringLiteral("A1:A5")); // the selection is left as it was
        // The quick selects of Find & Select.
        trigger(scene, ActionId::kCalcSelectFormulas);
        QVERIFY2(scene.grid->selectionAreas().size() == 2, "the formulas A3 and A5 of the selection");
        QCOMPARE(scene.grid->selectionAreas().first(), (Calc::CellRange{{2, 0}, {2, 0}}));
    }
};

CALC_TEST_MAIN(CalcEditUiTest)
#include "tst_calc_edit_ui.moc"
