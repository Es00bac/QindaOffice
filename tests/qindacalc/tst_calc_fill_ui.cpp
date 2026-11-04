// SPDX-License-Identifier: GPL-3.0-or-later
// M106 (D-123): AutoFill through the real window — the fill handle dragged
// with synthetic mouse events (copy, series, Ctrl, up, left, right, formulas,
// formats), the double click to the end of the data, the floating AutoFill
// Options button and its menu, the Fill menu (Down, Right, Up, Left, Series,
// Justify), the Series dialog and the custom lists that outlive the window.

#include "calc_m78_support.h"

#include "qindacalc/src/calc_custom_lists.h"

#include "paths.h"

#include <QFile>
#include <QUndoStack>

using namespace CalcTest;
using namespace CalcTest::M78;
namespace App = QindaOffice::Apps::QindaCalc;
namespace Calc = QindaOffice::Calc;
namespace ActionId = QindaOffice::Quick::ActionId;

namespace {

QString shown(Scene &scene, int row, int col)
{
    return Calc::toText(scene.doc->workbook()->cellValue(0, row, col));
}

// What the grid shows (the number format applied).
QString display(Scene &scene, int row, int col)
{
    return scene.doc->displayTextAt({row, col});
}

QString input(Scene &scene, int row, int col)
{
    return scene.doc->inputTextAt({row, col});
}

void select(Scene &scene, int row0, int col0, int row1, int col1)
{
    scene.grid->setCursorCell(row0, col0, false);
    scene.grid->setCursorCell(row1, col1, true);
}

// A point of the grid in window pixels.
QPoint at(Scene &scene, const QPointF &itemPos)
{
    return scene.grid->mapToScene(itemPos).toPoint();
}

QPoint centre(Scene &scene, int row, int col)
{
    return at(scene, scene.grid->rangeItemRect(row, col, row, col).center());
}

// The fill handle of the selection whose last cell is (row, col): its lower-right corner.
QPoint handle(Scene &scene, int row, int col)
{
    return at(scene, scene.grid->rangeItemRect(row, col, row, col).bottomRight());
}

// Drags the fill handle from the selection ending at (row, col) to the centre of (toRow, toCol).
void dragHandle(Scene &scene, int row, int col, int toRow, int toCol, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    const QPoint from = handle(scene, row, col);
    const QPoint to = centre(scene, toRow, toCol);
    QTest::mousePress(scene.window, Qt::LeftButton, Qt::NoModifier, from);
    for (int step = 1; step <= 6; ++step) {
        QTest::mouseMove(scene.window, from + (to - from) * step / 6);
    }
    QTest::mouseRelease(scene.window, Qt::LeftButton, modifiers, to);
}

} // namespace

class CalcFillUiTest final : public QObject {
    Q_OBJECT

private slots:
    void theFillHandleCopiesANumberAndCtrlMakesItASeries()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("5"));
        select(scene, 0, 0, 0, 0);
        const int before = scene.doc->undoStack()->count();
        dragHandle(scene, 0, 0, 3, 0);
        QCOMPARE(scene.doc->undoStack()->count(), before + 1); // one step
        for (int r = 1; r <= 3; ++r) {
            QCOMPARE(shown(scene, r, 0), QStringLiteral("5")); // one number is copied
        }
        QCOMPARE(scene.grid->selectionRange().bottomRight.row, qint32(3)); // the filled cells are selected
        scene.doc->undoStack()->undo();
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 2, 0)));
        // Ctrl at the drop: the opposite — a series.
        select(scene, 0, 0, 0, 0);
        dragHandle(scene, 0, 0, 3, 0, Qt::ControlModifier);
        QCOMPARE(shown(scene, 1, 0), QStringLiteral("6"));
        QCOMPARE(shown(scene, 2, 0), QStringLiteral("7"));
        QCOMPARE(shown(scene, 3, 0), QStringLiteral("8"));
    }

    void twoNumbersTextDatesAndListsContinue()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("1"));
        type(scene, 1, 0, QStringLiteral("2"));
        type(scene, 0, 1, QStringLiteral("Item 1"));
        type(scene, 0, 2, QStringLiteral("Mon"));
        type(scene, 0, 3, QStringLiteral("Q1"));
        select(scene, 0, 0, 1, 0);
        dragHandle(scene, 1, 0, 5, 0);
        QCOMPARE(shown(scene, 2, 0), QStringLiteral("3"));
        QCOMPARE(shown(scene, 5, 0), QStringLiteral("6"));
        select(scene, 0, 1, 0, 1);
        dragHandle(scene, 0, 1, 3, 1);
        QCOMPARE(shown(scene, 1, 1), QStringLiteral("Item 2"));
        QCOMPARE(shown(scene, 3, 1), QStringLiteral("Item 4"));
        select(scene, 0, 2, 0, 2);
        dragHandle(scene, 0, 2, 7, 2);
        QCOMPARE(shown(scene, 6, 2), QStringLiteral("Sun"));
        QCOMPARE(shown(scene, 7, 2), QStringLiteral("Mon")); // wraps
        select(scene, 0, 3, 0, 3);
        dragHandle(scene, 0, 3, 0, 6); // to the right
        QCOMPARE(shown(scene, 0, 4), QStringLiteral("Q2"));
        QCOMPARE(shown(scene, 0, 6), QStringLiteral("Q4"));
        // Up: the series runs backward from the far end.
        type(scene, 10, 0, QStringLiteral("10"));
        type(scene, 11, 0, QStringLiteral("20"));
        select(scene, 10, 0, 11, 0);
        dragHandle(scene, 11, 0, 8, 0); // the handle is at the lower-right corner; a drag above the top edge fills up
        QCOMPARE(shown(scene, 9, 0), QStringLiteral("0"));
        QCOMPARE(shown(scene, 8, 0), QStringLiteral("-10"));
    }

    void formulasAdjustAndFormatsTravel()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("1"));
        type(scene, 0, 1, QStringLiteral("=A1*2"));
        Calc::CellStyle style;
        style.bold = true;
        style.numberFormat = QStringLiteral("0.00");
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({0, 0}, scene.doc->workbook()->addStyle(style));
        select(scene, 0, 0, 0, 1);
        dragHandle(scene, 0, 1, 3, 1);
        QCOMPARE(input(scene, 3, 1), QStringLiteral("=A4*2"));
        QCOMPARE(display(scene, 3, 0), QStringLiteral("1.00")); // copied, in its number format
        const qint32 id = scene.doc->workbook()->sheetAt(0).styleIdAt({3, 0});
        QVERIFY(id != 0 && scene.doc->workbook()->style(id)->bold);
    }

    void aDoubleClickFillsToTheEndOfTheAdjacentData()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        for (int r = 0; r < 6; ++r) {
            type(scene, r, 1, QString::number((r + 1) * 10));
        }
        type(scene, 0, 0, QStringLiteral("1"));
        type(scene, 1, 0, QStringLiteral("2"));
        select(scene, 0, 0, 1, 0);
        const int before = scene.doc->undoStack()->count();
        QTest::mouseDClick(scene.window, Qt::LeftButton, Qt::NoModifier, handle(scene, 1, 0));
        QCOMPARE(scene.doc->undoStack()->count(), before + 1);
        QCOMPARE(shown(scene, 2, 0), QStringLiteral("3"));
        QCOMPARE(shown(scene, 5, 0), QStringLiteral("6"));
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 6, 0))); // the data ends at row 6
        QVERIFY(!scene.item(QStringLiteral("cellEditor"))->isVisible()); // and no editor opened
    }

    void theOptionsButtonFillsAgainAnotherWay()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        // A date cell shown as dd-mmm: a drag goes by the day.
        Calc::CellStyle dateStyle;
        dateStyle.numberFormat = QStringLiteral("m/d/yyyy");
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({0, 0}, scene.doc->workbook()->addStyle(dateStyle));
        type(scene, 0, 0, QString::number(45292)); // 1/1/2024
        select(scene, 0, 0, 0, 0);
        QQuickItem *button = scene.item(QStringLiteral("autoFillOptionsButton"));
        QVERIFY(button != nullptr && !button->isVisible());
        const int before = scene.doc->undoStack()->count();
        dragHandle(scene, 0, 0, 3, 0);
        QTRY_VERIFY(button->isVisible());
        QCOMPARE(display(scene, 3, 0), QStringLiteral("1/4/2024"));
        grab(scene, QStringLiteral("M106-autofill-options-button-1280"));
        // The menu's state: dates take the unit entries and Fill Series, not the trends.
        const auto entry = [&](const char *kind) {
            return scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcFillOptionPrefix) + QString::fromLatin1(kind));
        };
        QVERIFY(entry("months")->isEnabled() && entry("weekdays")->isEnabled() && entry("series")->isEnabled());
        QVERIFY(!entry("linearTrend")->isEnabled());
        QVERIFY(entry("series")->isChecked() && !entry("copy")->isChecked());
        trigger(scene, "calcFillOption_months");
        QCOMPARE(scene.doc->undoStack()->count(), before + 1); // made again, not on top
        QCOMPARE(display(scene, 1, 0), QStringLiteral("2/1/2024"));
        QCOMPARE(display(scene, 3, 0), QStringLiteral("4/1/2024"));
        QVERIFY(entry("months")->isChecked());
        trigger(scene, "calcFillOption_copy");
        QCOMPARE(display(scene, 3, 0), QStringLiteral("1/1/2024"));
        trigger(scene, "calcFillOption_withoutFormats");
        // Values and formulas went down, the target's own (default) format stayed.
        QCOMPARE(shown(scene, 2, 0), QStringLiteral("45294"));
        trigger(scene, "calcFillOption_formatsOnly");
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 2, 0)));
        QCOMPARE(scene.doc->workbook()->style(scene.doc->workbook()->sheetAt(0).styleIdAt({2, 0}))->numberFormat, QStringLiteral("m/d/yyyy"));
        scene.doc->undoStack()->undo();
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 1, 0)));
        QTRY_VERIFY(!button->isVisible());
        // Trends: two numbers offer them.
        type(scene, 0, 2, QStringLiteral("2"));
        type(scene, 1, 2, QStringLiteral("4"));
        select(scene, 0, 2, 1, 2);
        dragHandle(scene, 1, 2, 3, 2);
        QCOMPARE(shown(scene, 3, 2), QStringLiteral("8"));
        QVERIFY(entry("linearTrend")->isEnabled() && entry("growthTrend")->isEnabled() && !entry("months")->isEnabled());
        trigger(scene, "calcFillOption_growthTrend");
        QCOMPARE(shown(scene, 2, 2), QStringLiteral("8"));
        QCOMPARE(shown(scene, 3, 2), QStringLiteral("16"));
    }

    void theFillMenuFillsInEveryDirection()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 1, 1, QStringLiteral("7"));
        type(scene, 1, 2, QStringLiteral("=B2+1"));
        // Down over a block copies its first row (a copy, never a series).
        select(scene, 1, 1, 3, 2);
        trigger(scene, ActionId::kCalcFillDown);
        QCOMPARE(shown(scene, 3, 1), QStringLiteral("7"));
        QCOMPARE(input(scene, 3, 2), QStringLiteral("=B4+1"));
        // Up copies the last row.
        type(scene, 6, 1, QStringLiteral("a"));
        type(scene, 6, 2, QStringLiteral("b"));
        select(scene, 4, 1, 6, 2);
        trigger(scene, ActionId::kCalcFillUp);
        QCOMPARE(shown(scene, 4, 1), QStringLiteral("a"));
        QCOMPARE(shown(scene, 5, 2), QStringLiteral("b"));
        // Right and Left copy the first / last column.
        type(scene, 9, 0, QStringLiteral("L"));
        type(scene, 9, 3, QStringLiteral("R"));
        select(scene, 9, 0, 9, 3);
        trigger(scene, ActionId::kCalcFillRight);
        QCOMPARE(shown(scene, 9, 3), QStringLiteral("L"));
        type(scene, 9, 3, QStringLiteral("R"));
        trigger(scene, ActionId::kCalcFillLeft);
        QCOMPARE(shown(scene, 9, 0), QStringLiteral("R"));
        QCOMPARE(shown(scene, 9, 1), QStringLiteral("R"));
        // A single cell fills from its neighbour: Ctrl+D copies the cell above.
        type(scene, 12, 5, QStringLiteral("above"));
        select(scene, 13, 5, 13, 5);
        trigger(scene, ActionId::kCalcFillDown);
        QCOMPARE(shown(scene, 13, 5), QStringLiteral("above"));
        select(scene, 13, 6, 13, 6);
        trigger(scene, ActionId::kCalcFillRight);
        QCOMPARE(shown(scene, 13, 6), QStringLiteral("above")); // from the cell to its left
    }

    // The Options buttons belong to the step they followed: an undo takes them away, and another edit
    // landing on the same undo index does not bring them back.
    void theOptionsButtonsStayGoneAfterAnUndoAndAnotherEdit()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("5"));
        select(scene, 0, 0, 0, 0);
        QQuickItem *fill = scene.item(QStringLiteral("autoFillOptionsButton"));
        QQuickItem *paste = scene.item(QStringLiteral("pasteOptionsButton"));
        QVERIFY(fill != nullptr && paste != nullptr);
        dragHandle(scene, 0, 0, 3, 0);
        QTRY_VERIFY(fill->isVisible());
        scene.doc->undoStack()->undo();
        QTRY_VERIFY(!fill->isVisible());
        type(scene, 8, 8, QStringLiteral("x")); // a new step at the index the fill had
        QTest::qWait(150);
        QVERIFY(!fill->isVisible());
        select(scene, 0, 0, 0, 0);
        trigger(scene, ActionId::kEditCopy);
        select(scene, 10, 0, 10, 0);
        trigger(scene, ActionId::kEditPaste);
        QTRY_VERIFY(paste->isVisible());
        scene.doc->undoStack()->undo();
        QTRY_VERIFY(!paste->isVisible());
        type(scene, 12, 12, QStringLiteral("y"));
        QTest::qWait(150);
        QVERIFY(!paste->isVisible());
    }

    void theSeriesDialogMakesSeriesAndExplainsRefusals()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("1"));
        select(scene, 0, 0, 5, 0);
        trigger(scene, ActionId::kCalcFillSeries);
        QVERIFY(dialogOpened(scene, "fillSeriesDialog"));
        QObject *dialog = popup(scene, "fillSeriesDialog");
        QCOMPARE(dialog->property("byRows").toBool(), false); // a column: Columns
        QVERIFY(setText(scene, "fillSeriesStep", QStringLiteral("3")));
        grab(scene, QStringLiteral("M106-series-dialog-1280"));
        QVERIFY(answer(scene, "fillSeriesDialog", true));
        QCOMPARE(shown(scene, 1, 0), QStringLiteral("4"));
        QCOMPARE(shown(scene, 5, 0), QStringLiteral("16")); // 1 + 5 × 3
        QCOMPARE(scene.grid->selectionRange().bottomRight.row, qint32(5));
        scene.doc->undoStack()->undo();
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 1, 0)));
        // Growth with a Stop value from one cell, along the row.
        type(scene, 8, 0, QStringLiteral("2"));
        select(scene, 8, 0, 8, 0);
        QString why = scene.host.editing()->applySeries({{QStringLiteral("byRows"), true}, {QStringLiteral("type"), 1},
                                                          {QStringLiteral("step"), QStringLiteral("2")}, {QStringLiteral("stop"), QStringLiteral("40")}});
        QVERIFY2(why.isEmpty(), qPrintable(why));
        QCOMPARE(shown(scene, 8, 4), QStringLiteral("32"));
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 8, 5))); // 64 is past the stop
        // A single cell needs a Stop value; a bad step is a message.
        select(scene, 11, 0, 11, 0);
        type(scene, 11, 0, QStringLiteral("1"));
        QVERIFY(!scene.host.editing()->applySeries({{QStringLiteral("type"), 0}}).isEmpty());
        QVERIFY(!scene.host.editing()->applySeries({{QStringLiteral("type"), 0}, {QStringLiteral("step"), QStringLiteral("x")},
                                                     {QStringLiteral("stop"), QStringLiteral("9")}}).isEmpty());
        // A trend through the starting values.
        type(scene, 14, 0, QStringLiteral("10"));
        type(scene, 14, 1, QStringLiteral("20"));
        select(scene, 14, 0, 14, 4);
        why = scene.host.editing()->applySeries({{QStringLiteral("byRows"), true}, {QStringLiteral("type"), 0}, {QStringLiteral("trend"), true}});
        QVERIFY2(why.isEmpty(), qPrintable(why));
        QCOMPARE(shown(scene, 14, 4), QStringLiteral("50"));
        // A date series by month, formatted like its first cell.
        Calc::CellStyle dateStyle;
        dateStyle.numberFormat = QStringLiteral("m/d/yyyy");
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({17, 0}, scene.doc->workbook()->addStyle(dateStyle));
        type(scene, 17, 0, QString::number(45322)); // 1/31/2024
        select(scene, 17, 0, 20, 0);
        why = scene.host.editing()->applySeries({{QStringLiteral("byRows"), false}, {QStringLiteral("type"), 2}, {QStringLiteral("unit"), 2}});
        QVERIFY2(why.isEmpty(), qPrintable(why));
        QCOMPARE(display(scene, 18, 0), QStringLiteral("2/29/2024"));
        QCOMPARE(display(scene, 19, 0), QStringLiteral("3/31/2024"));
    }

    void justifyRewrapsTextAndRefusesToOverwrite()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        scene.doc->setColumnWidths({0}, 90);
        type(scene, 0, 0, QStringLiteral("alpha beta gamma delta epsilon zeta eta theta"));
        select(scene, 0, 0, 3, 0);
        trigger(scene, ActionId::kCalcFillJustify);
        QVERIFY(!shown(scene, 1, 0).isEmpty()); // wrapped onto the next rows
        QStringList lines;
        for (int r = 0; r < 8 && !shown(scene, r, 0).isEmpty(); ++r) {
            lines.append(shown(scene, r, 0));
        }
        QCOMPARE(lines.join(QLatin1Char(' ')), QStringLiteral("alpha beta gamma delta epsilon zeta eta theta"));
        QVERIFY(lines.size() >= 3);
        scene.doc->undoStack()->undo();
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 1, 0)));
    }

    void customListsAreContinuedAndKeptPerUser()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        App::CalcEditing *editing = scene.host.editing();
        QVERIFY(editing->addCustomList(QStringLiteral("Low, Medium\nHigh")).isEmpty());
        QVERIFY(!editing->addCustomList(QStringLiteral("low, medium, high")).isEmpty()); // already there
        QVERIFY(!editing->addCustomList(QStringLiteral("only")).isEmpty());
        QVERIFY(!editing->removeCustomList(0).isEmpty()); // the built-in lists stay
        type(scene, 0, 0, QStringLiteral("Medium"));
        select(scene, 0, 0, 0, 0);
        dragHandle(scene, 0, 0, 3, 0);
        QCOMPARE(shown(scene, 1, 0), QStringLiteral("High"));
        QCOMPARE(shown(scene, 2, 0), QStringLiteral("Low"));
        QCOMPARE(shown(scene, 3, 0), QStringLiteral("Medium"));
        // Import from cells: a column of entries.
        type(scene, 6, 0, QStringLiteral("North"));
        type(scene, 7, 0, QStringLiteral("South"));
        type(scene, 8, 0, QStringLiteral("East"));
        QVERIFY(editing->importCustomList(QStringLiteral("A7:A9")).isEmpty());
        type(scene, 0, 3, QStringLiteral("East"));
        select(scene, 0, 3, 0, 3);
        dragHandle(scene, 0, 3, 2, 3);
        QCOMPARE(shown(scene, 1, 3), QStringLiteral("North")); // wraps to the list's start
        // The dialog lists them; it is the way to delete one.
        trigger(scene, ActionId::kCalcEditCustomLists);
        QVERIFY(dialogOpened(scene, "customListsDialog"));
        QObject *dialog = popup(scene, "customListsDialog");
        const QVariantList lists = dialog->property("lists").toList();
        QCOMPARE(lists.size(), 6); // four built in, two of the owner's
        QVERIFY(lists.at(0).toMap().value(QStringLiteral("builtin")).toBool());
        QVERIFY(!lists.at(4).toMap().value(QStringLiteral("builtin")).toBool());
        grab(scene, QStringLiteral("M106-custom-lists-1280"));
        QVERIFY(answer(scene, "customListsDialog", true));
        // Kept: a new store over the same file reads them.
        QVERIFY(!App::CalcCustomLists::instance().lastSaveFailed());
        const QString path = QindaOffice::Core::configDirFor(QindaOffice::Core::appLeaf()) + QStringLiteral("/custom-lists.json");
        QVERIFY2(QFile::exists(path), qPrintable(path));
        const App::CalcCustomLists again(path);
        QCOMPARE(again.lists().userLists().size(), 2);
        QCOMPARE(again.lists().userLists().first(), (QStringList{"Low", "Medium", "High"}));
        QVERIFY(editing->removeCustomList(4).isEmpty());
        QVERIFY(editing->removeCustomList(4).isEmpty());
        QCOMPARE(App::CalcCustomLists(path).lists().userLists().size(), 0);
    }
};

CALC_TEST_MAIN(CalcFillUiTest)
#include "tst_calc_fill_ui.moc"
