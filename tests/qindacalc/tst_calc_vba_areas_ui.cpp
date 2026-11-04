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
        "Sub FormatAreas()\nRange(\"A1,C1:D1\").Value = 7\nRange(\"A1,C1:D1\").Font.Bold = True\nEnd Sub\n");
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
