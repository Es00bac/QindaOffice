// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "qindacalc/src/calc_macros.h"
#include "qindacalc/src/calc_review.h"
#include "qindacalc/src/calc_edit_ranges.h"
#include "qindacalc/src/calc_edit_access.h"
#include <QSignalSpy>
#include <QUndoStack>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace Apps = QindaOffice::Apps::QindaCalc;
namespace {
double cellNumber(Scene &scene, int row, int col) { return std::get<double>(cell(scene, 0, row, col)); }
bool blank(Scene &scene, int row, int col) { return cell(scene, 0, row, col) == Calc::Value(); }
bool install(Scene &scene)
{
    const auto program = QStringLiteral(
        "Sub Setup()\nRange(\"A1\").Value = 11\nRange(\"C1\").Value = 33\n"
        "ActiveSheet.Protection.AllowEditRanges.Add \"First\", Range(\"A1\"), \"secret\"\n"
        "ActiveSheet.Protection.AllowEditRanges.Add \"Second\", Range(\"C1\"), \"secret\"\n"
        "ActiveSheet.Protect\nEnd Sub\n"
        "Sub WriteAreas()\nRange(\"A1,C1\").Value = 99\nEnd Sub\n"
        "Sub FormatAreas()\nRange(\"A1,C1:D1\").Value = 7\nRange(\"A1,C1:D1\").Font.Bold = True\nEnd Sub\n"
        "Sub SelectAreas()\nApplication.ScreenUpdating = False\nRange(\"A1:B2,D4:F6\").Select\nRange(\"E5\").Activate\nEnd Sub\n"
        "Sub Inspect()\nDebug.Print Selection.Address; ActiveCell.Address\nEnd Sub\n");
    const bool ok = scene.doc->editWorkbook(QStringLiteral("Install fixture"), [&](Calc::Workbook &book, qint32 *) {
        book.vba.state = Calc::WorkbookVba::State::Editable;
        book.vba.modules = {{QStringLiteral("Module1"), Calc::VbaModuleSource::Kind::Standard, program}}; return QString();
    }, false);
    scene.host.macros()->enableContent(false); return ok && scene.host.macros()->enabled();
}
bool submit(Scene &scene)
{
    if (!dialogOpened(scene, "editRangeUnlockDialog")) return false;
    setText(scene, "editRangeUnlockPassword", QStringLiteral("secret"));
    auto *button = scene.item(QStringLiteral("editRangeUnlockSubmit")); if (!button) return false;
    QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, button->mapToScene(QPointF(button->width()/2, button->height()/2)).toPoint());
    return true;
}
}
class CalcVbaAreasUiTest : public QObject {
    Q_OBJECT
private slots:
    void gridSelectionEventsCarryEveryArea()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(install(scene));
        QVERIFY(scene.doc->editWorkbook(QStringLiteral("Event fixture"), [](Calc::Workbook &book, qint32 *) {
            book.source.codeName = QStringLiteral("ThisWorkbook");
            auto source = book.sheetAt(0).source(); source.codeName = QStringLiteral("Sheet1"); book.sheetAt(0).setSource(source);
            book.vba.modules.append({QStringLiteral("Sheet1"), Calc::VbaModuleSource::Kind::Document,
                QStringLiteral("Sub Worksheet_SelectionChange(ByVal Target As Range)\nDebug.Print \"sheet:\"; Target.Address\nEnd Sub\n")});
            book.vba.modules.append({QStringLiteral("ThisWorkbook"), Calc::VbaModuleSource::Kind::Document,
                QStringLiteral("Sub Workbook_SheetSelectionChange(ByVal Sh As Object, ByVal Target As Range)\nDebug.Print Sh.Name; Target.Areas.Count\nEnd Sub\n")});
            return QString();
        }, false));
        auto *macros = scene.host.macros(); QVERIFY(macros->runMacro(QStringLiteral("Inspect")).isEmpty());
        QSignalSpy failures(macros, &Apps::CalcMacros::runFailed), runs(macros, &Apps::CalcMacros::runningChanged);
        const auto steps = scene.doc->undoStack()->count();
        const QList<Calc::CellRange> areas{{{0,0},{1,1}},{{3,3},{5,5}}};
        QVERIFY(scene.host.grid()->setSelectionState(areas, {4,4}));
        QCOMPARE(failures.count(), 0); QCOMPARE(runs.count(), 2);
        QVERIFY(macros->immediateText().contains(QStringLiteral("sheet:$A$1:$B$2,$D$4:$F$6")));
        QVERIFY(macros->immediateText().endsWith(QStringLiteral("Sheet1 2")) || macros->immediateText().endsWith(QStringLiteral("Sheet1 2 ")));
        QCOMPARE(scene.host.grid()->selectionAreas(), areas); QCOMPARE(scene.doc->undoStack()->count(), steps);
        QVERIFY(scene.host.grid()->setSelectionState(areas, {1,1})); QCOMPARE(runs.count(), 2); // Activate does not change selection
        QVERIFY(!scene.host.grid()->setSelectionState(areas, {2,2})); QCOMPARE(scene.host.grid()->selectionAreas(), areas);
    }
    void selectionAndInteriorCursor_data()
    {
        QTest::addColumn<int>("width"); QTest::addColumn<QString>("preset");
        for (const auto &theme : {QStringLiteral("sloom-dark"), QStringLiteral("sloom-light")}) for (int width : {1280,520})
            QTest::newRow(qPrintable(theme + QString::number(width))) << width << theme;
    }
    void selectionAndInteriorCursor()
    {
        QFETCH(int, width); QFETCH(QString, preset);
        Scene scene(QSize(width,900)); QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(install(scene));
        auto *theme = scene.engine.singletonInstance<QObject *>(QStringLiteral("QindaTK"), QStringLiteral("Theme")); bool applied = false;
        QVERIFY(QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied), Q_ARG(QString, preset))); QVERIFY(applied);
        auto *grid = scene.host.grid(); auto *macros = scene.host.macros();
        scene.doc->applyInput({0,0}, QStringLiteral("7")); scene.doc->applyInput({4,4}, QStringLiteral("8"));
        scene.doc->applyInput({2,2}, QStringLiteral("99"));
        const auto steps = scene.doc->undoStack()->count(), before = scene.doc->undoStack()->index();
        const auto recovery = scene.doc->recoverySnapshot(); QSignalSpy failures(macros, &Apps::CalcMacros::runFailed);
        QVERIFY(macros->runMacro(QStringLiteral("SelectAreas")).isEmpty()); QCOMPARE(failures.count(), 0);
        const QList<Calc::CellRange> areas{{{0,0},{1,1}},{{3,3},{5,5}}};
        QCOMPARE(grid->selectionAreas(), areas); QCOMPARE(grid->cursorCell(), (Calc::CellAddr{4,4}));
        QCOMPARE(grid->selectionRange(), areas.last()); QVERIFY(grid->isMultiSelection()); QVERIFY(!grid->isSelected({2,2}));
        QCOMPARE(scene.doc->undoStack()->count(), steps); QCOMPARE(scene.doc->recoverySnapshot(), recovery);
        QVERIFY(macros->runMacro(QStringLiteral("Inspect")).isEmpty());
        QVERIFY(macros->immediateText().endsWith(QStringLiteral("$A$1:$B$2,$D$4:$F$6$E$5")));
        QCOMPARE(grid->selectionAreas(), areas);
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QTRY_VERIFY(grid->cursorItemRect().top() >= grid->headerHeight() && grid->cursorItemRect().bottom() <= grid->height());
        QTRY_VERIFY(grid->cursorItemRect().left() >= grid->headerWidth() && grid->cursorItemRect().right() <= grid->width());
        grab(scene, QStringLiteral("M114-vba-selection-%1-%2").arg(preset).arg(width));
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::ControlModifier,
            grid->mapToScene(grid->rangeItemRect(2,2,2,2).center()).toPoint());
        QCOMPARE(grid->selectionAreas().size(), 3); QVERIFY(grid->isSelected({2,2}));
        QVERIFY(macros->runMacro(QStringLiteral("SelectAreas")).isEmpty()); QCOMPARE(grid->selectionAreas(), areas);
        if (width == 1280) {
            QSignalSpy fills(grid, &Apps::SpreadsheetItem::fillRequested);
            const auto handle = grid->mapToScene(grid->rangeItemRect(3,3,5,5).bottomRight()).toPoint();
            QTest::mousePress(scene.window, Qt::LeftButton, Qt::NoModifier, handle);
            QTest::mouseMove(scene.window, handle + QPoint(0,40));
            QTest::mouseRelease(scene.window, Qt::LeftButton, Qt::NoModifier, handle + QPoint(0,40));
            QCOMPARE(fills.count(), 0); QCOMPARE(scene.doc->undoStack()->index(), before);
            QVERIFY(macros->runMacro(QStringLiteral("SelectAreas")).isEmpty());
        }
        grid->forceActiveFocus(); QTest::keyClick(scene.window, Qt::Key_Delete);
        QVERIFY(blank(scene, 0,0)); QVERIFY(blank(scene, 4,4)); QCOMPARE(cellNumber(scene, 2,2), 99.0);
        QCOMPARE(scene.doc->undoStack()->index(), before + 1); scene.doc->undoStack()->undo();
        QCOMPARE(cellNumber(scene, 0,0), 7.0); QCOMPARE(cellNumber(scene, 4,4), 8.0);
        grid->setSelectionAreas({{{0,1},{1,1}},{{0,5},{1,5}}});
        QVERIFY(macros->runMacro(QStringLiteral("Inspect")).isEmpty());
        QVERIFY(macros->immediateText().endsWith(QStringLiteral("$B$1:$B$2,$F$1:$F$2$F$1")));
        grid->forceActiveFocus(); QTest::keyClick(scene.window, Qt::Key_Right);
        QVERIFY(!grid->isMultiSelection()); QCOMPARE(grid->selectionRange().cellCount(), 1);
    }
    void laterPasswordCancellationDoesNotWriteOrCreateUndo()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(install(scene));
        auto *macros = scene.host.macros(); auto *manager = scene.host.review()->editRanges();
        QSignalSpy failures(macros, &Apps::CalcMacros::runFailed);
        QVERIFY(macros->runMacro(QStringLiteral("Setup")).isEmpty()); QCOMPARE(failures.count(), 0);
        const auto before = scene.doc->recoverySnapshot(); const auto steps = scene.doc->undoStack()->count();
        int prompts = 0; bool submitted = false;
        const auto cancel = connect(manager, &Apps::CalcEditRanges::unlockRequested, manager, [&] {
            ++prompts;
            if (prompts == 1) { submitted = submit(scene); if (submitted) return; }
            manager->cancelPendingUnlock();
        }, Qt::QueuedConnection);
        QTimer watchdog; watchdog.setSingleShot(true); watchdog.setInterval(10000);
        connect(&watchdog, &QTimer::timeout, manager, &Apps::CalcEditRanges::cancelPendingUnlock);
        watchdog.start(); QVERIFY(macros->runMacro(QStringLiteral("WriteAreas")).isEmpty()); watchdog.stop(); disconnect(cancel);
        QVERIFY(submitted); QCOMPARE(prompts, 2); QCOMPARE(failures.count(), 1);
        QCOMPARE(cellNumber(scene, 0,0), 11.0); QCOMPARE(cellNumber(scene, 0,2), 33.0);
        QCOMPARE(scene.doc->recoverySnapshot(), before); QCOMPARE(scene.doc->undoStack()->count(), steps);
        QVERIFY(dialogOpened(scene, "macroErrorDialog")); QVERIFY(answer(scene, "macroErrorDialog", true)); failures.clear();
        prompts = 0; submitted = false;
        const auto allow = connect(manager, &Apps::CalcEditRanges::unlockRequested, manager, [&] {
            ++prompts; submitted = submit(scene); if (!submitted) manager->cancelPendingUnlock();
        }, Qt::QueuedConnection);
        watchdog.start(); QVERIFY(macros->runMacro(QStringLiteral("WriteAreas")).isEmpty()); watchdog.stop(); disconnect(allow);
        QVERIFY(submitted); QCOMPARE(prompts, 1); QCOMPARE(failures.count(), 0);
        QCOMPARE(cellNumber(scene, 0,0), 99.0); QCOMPARE(cellNumber(scene, 0,2), 99.0); QVERIFY(blank(scene, 0,1));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        scene.doc->undoStack()->undo(); QCOMPARE(cellNumber(scene, 0,0), 11.0); QCOMPARE(cellNumber(scene, 0,2), 33.0);
    }
    void valuesAndFormattingShareOneMacroUndo()
    {
        Scene scene(QSize(1280, 900)); QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(install(scene));
        const auto steps = scene.doc->undoStack()->count();
        QSignalSpy failures(scene.host.macros(), &Apps::CalcMacros::runFailed);
        QVERIFY(scene.host.macros()->runMacro(QStringLiteral("FormatAreas")).isEmpty()); QCOMPARE(failures.count(), 0);
        for (int col : {0,2,3}) {
            QCOMPARE(cellNumber(scene, 0,col), 7.0);
            const auto *book = scene.doc->workbook(); QVERIFY(book->style(book->sheetAt(0).styleIdAt({0,col}))->bold);
        }
        grab(scene, QStringLiteral("M114-vba-multiple-areas-1280"));
        QVERIFY(blank(scene, 0,1)); QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        scene.doc->undoStack()->undo();
        for (int col : {0,2,3}) {
            QVERIFY(blank(scene, 0,col)); const auto *book = scene.doc->workbook(); QVERIFY(!book->style(book->sheetAt(0).styleIdAt({0,col}))->bold);
        }
        scene.doc->undoStack()->redo(); QCOMPARE(cellNumber(scene, 0,2), 7.0);
    }
};
CALC_TEST_MAIN(CalcVbaAreasUiTest)
#include "tst_calc_vba_areas_ui.moc"
