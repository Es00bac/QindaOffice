// SPDX-License-Identifier: GPL-3.0-or-later
// M114 (D-131) through the real QindaCalc window: an .xlsm opens with its
// macros disabled — the message bar shows, a user-defined function is
// #NAME?, nothing runs — and Enable Content runs Workbook_Open and makes
// the function work; the Visual Basic editor inserts a module, its edit is
// ONE undo step, saved as .xlsm and read back (and Excel's question before
// an .xlsx); the Macros dialog runs a macro as ONE undo step, sets Options
// (shortcut, description kept as Excel's attributes), deletes; MsgBox goes
// through the window's dialog; a runaway macro stops with Stop;
// Worksheet_Change follows typing. QQO_GRAB_DIR saves the bar, the editor
// and the Macros dialog at 1280 and 520, dark and light.

#include "calc_m78_support.h"

#include "qindacalc/src/calc_macros.h"
#include "qindacalc/src/calc_edit_access.h"
#include "qindacalc/src/calc_edit_ranges.h"
#include "qindacalc/src/calc_review.h"

#include "calc_io/carry_fixtures.h"
#include "preferences.h"
#include "vba_project.h"
#include "xlsx_bridge.h"

#include <QFile>
#include <QSignalSpy>
#include <QTimer>
#include <QUndoStack>
#include <code_document.h>

using namespace CalcTest;
using namespace CalcTest::M78;
using QindaOffice::Apps::QindaCalc::CalcMacros;

namespace {

const QString kModule = QStringLiteral(
    "Attribute VB_Name = \"Module1\"\n"
    "Public Function Twice(x)\n    Twice = x * 2\nEnd Function\n\n"
    "Sub FillCells()\n    Range(\"A1\").Value = 10\n    Range(\"A2\").Value = 20\n    Range(\"A3\").Formula = \"=A1+A2\"\nEnd Sub\n\n"
    "Sub AskMe()\n    If MsgBox(\"Write it?\", vbYesNo) = vbYes Then Range(\"C1\").Value = \"yes\"\nEnd Sub\n\n"
    "Sub Forever()\n    Do\n        DoEvents\n    Loop\nEnd Sub\n");
const QString kBook = QStringLiteral(
    "Attribute VB_Name = \"ThisWorkbook\"\nAttribute VB_Base = \"0{00020819-0000-0000-C000-000000000046}\"\n"
    "Private Sub Workbook_Open()\n    Sheets(1).Range(\"D1\").Value = \"opened\"\nEnd Sub\n");
const QString kSheet = QStringLiteral(
    "Attribute VB_Name = \"Sheet1\"\nAttribute VB_Base = \"0{00020820-0000-0000-C000-000000000046}\"\n"
    "Private Sub Worksheet_Change(ByVal Target As Range)\n"
    "    If Target.Address = \"$E$1\" Then Range(\"F1\").Value = Target.Value + 1\nEnd Sub\n");

// An .xlsm with the three modules above (code names ThisWorkbook, Sheet1)
// and =Twice(5) in B1; `extra` is appended to Module1.
QString writeMacroBook(const QString &dir, const QString &extra = {})
{
    QindaOffice::Vba::Project project;
    project.modules = {{QStringLiteral("ThisWorkbook"), {}, QindaOffice::Vba::ModuleKind::Document, kBook, {}, 0, false, false},
                       {QStringLiteral("Sheet1"), {}, QindaOffice::Vba::ModuleKind::Document, kSheet, {}, 0, false, false},
                       {QStringLiteral("Module1"), {}, QindaOffice::Vba::ModuleKind::Standard, kModule + extra, {}, 0, false, false}};
    QByteArray bin;
    QString error;
    if (!QindaOffice::Vba::writeProject(project, {}, &bin, &error)) return {};
    QindaOffice::Test::ExcelWorkbook book = QindaOffice::Test::macroBook();
    book.parts[0].data = bin;
    book.sheets[0].sheetData = QByteArrayLiteral("<row r=\"1\"><c r=\"B1\"><f>Twice(5)</f><v>10</v></c></row>");
    const QString path = dir + QStringLiteral("/macros.xlsm");
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return {};
    file.write(book.build());
    return path;
}

bool open(Scene &scene, const QString &path)
{
    if (!scene.host.loadPath(path)) return false;
    return QTest::qWaitFor([&scene] { return !scene.host.isLoading(); }, 60000);
}

QString cellText(Scene &scene, int row, int col)
{
    return QindaOffice::Calc::toText(cell(scene, 0, row, col));
}

double cellNumber(Scene &scene, int row, int col)
{
    return QindaOffice::Calc::toNumber(cell(scene, 0, row, col)).value_or(-1);
}

bool blank(Scene &scene, int row, int col)
{
    return QindaOffice::Calc::isBlank(cell(scene, 0, row, col));
}

QindaTK::CodeDocument *editorOf(CalcMacros *macros)
{
    return qobject_cast<QindaTK::CodeDocument *>(macros->editorDocument());
}

} // namespace

class CalcMacrosUiTest : public QObject {
    Q_OBJECT
private slots:
    void disabledUntilEnabled();
    void trustedDocuments();
    void editorEditSaveReopen();
    void macrosDialogRunOptionsDelete();
    void messageBoxAndStop();
    void grabs();
    void editableRangeObjectModelUsesDocumentSessionAccess();
    void heldReferencesFollowDocumentUndo();
};

void CalcMacrosUiTest::heldReferencesFollowDocumentUndo()
{
    QTemporaryDir dir;
    Scene scene(QSize(1280,800)); QVERIFY2(scene.ready(),qPrintable(scene.error));
    const auto extra=QStringLiteral(
        "Dim held As Range, later As Range\n"
        "Sub Hold()\nSet held=Range(\"C3\")\nEnd Sub\n"
        "Sub HoldLater()\nSet later=Range(\"D2\")\nEnd Sub\n"
        "Sub CheckHeld()\nDebug.Print held.Address\nheld.Select\nEnd Sub\n"
        "Sub CheckLater()\nDebug.Print later.Address\nEnd Sub\n");
    QVERIFY(open(scene,writeMacroBook(dir.path(),extra)));
    auto *macros=scene.host.macros(); macros->enableContent(false);
    QSignalSpy failures(macros,&CalcMacros::runFailed);
    QVERIFY(macros->runMacro(QStringLiteral("Hold")).isEmpty());
    scene.doc->insertRows(1,2);
    QVERIFY(macros->runMacro(QStringLiteral("CheckHeld")).isEmpty());
    QVERIFY(macros->immediateText().endsWith(QLatin1String("$C$5")));
    QVERIFY(macros->runMacro(QStringLiteral("HoldLater")).isEmpty());
    scene.doc->undoStack()->undo();
    QVERIFY(macros->runMacro(QStringLiteral("CheckHeld")).isEmpty());
    QVERIFY(macros->immediateText().endsWith(QLatin1String("$C$3")));
    QVERIFY(macros->runMacro(QStringLiteral("CheckLater")).isEmpty()); QCOMPARE(failures.count(),1);
    QVERIFY(dialogOpened(scene,"macroErrorDialog"));
    grab(scene,QStringLiteral("M114-deleted-range-1280"));
    QVERIFY(answer(scene,"macroErrorDialog",true));
    scene.doc->undoStack()->redo();
    QVERIFY(macros->runMacro(QStringLiteral("CheckLater")).isEmpty()); QCOMPARE(failures.count(),1);
    QVERIFY(macros->immediateText().endsWith(QLatin1String("$D$2")));
    scene.doc->removeRows(4,1);
    QVERIFY(macros->runMacro(QStringLiteral("CheckHeld")).isEmpty()); QCOMPARE(failures.count(),2);
    QVERIFY(dialogOpened(scene,"macroErrorDialog")); QVERIFY(answer(scene,"macroErrorDialog",true));
    scene.doc->undoStack()->undo();
    QVERIFY(macros->runMacro(QStringLiteral("CheckHeld")).isEmpty()); QCOMPARE(failures.count(),2);
    QVERIFY(macros->immediateText().endsWith(QLatin1String("$C$5")));
    scene.doc->undoStack()->undo();
    scene.doc->insertColumns(0,1); // a new Undo branch, old references still live
    QVERIFY(macros->runMacro(QStringLiteral("CheckHeld")).isEmpty()); QCOMPARE(failures.count(),2);
    QVERIFY(macros->immediateText().endsWith(QLatin1String("$D$3")));
    grab(scene,QStringLiteral("M114-range-undo-1280"));
}

void CalcMacrosUiTest::editableRangeObjectModelUsesDocumentSessionAccess()
{
    QTemporaryDir dir;
    Scene scene(QSize(1280, 800)); QVERIFY2(scene.ready(), qPrintable(scene.error));
    const auto extra = QStringLiteral(
        "Sub DefineRanges()\nDim r\nSet r = ActiveSheet.Protection.AllowEditRanges.Add(\"Inputs\", Range(\"A2:A3\"), \"secret\")\n"
        "r.Users.Add \"AU\", True\nActiveSheet.Protect\nEnd Sub\n"
        "Sub UnlockOnly()\nActiveSheet.Protection.AllowEditRanges(\"Inputs\").Unprotect \"secret\"\nEnd Sub\n"
        "Sub UnlockPrompt()\nActiveSheet.Protection.AllowEditRanges(\"Inputs\").Unprotect\nEnd Sub\n"
        "Sub WrongPassword()\nActiveSheet.Protection.AllowEditRanges(\"Inputs\").Unprotect \"wrong\"\nEnd Sub\n"
        "Sub WriteInput()\nRange(\"A2\").Value = 42\nEnd Sub\n");
    QVERIFY(open(scene, writeMacroBook(dir.path(), extra)));
    auto *macros = scene.host.macros(); macros->enableContent(false); QVERIFY(macros->enabled());
    const auto steps = scene.doc->undoStack()->count();
    QSignalSpy failures(macros, &CalcMacros::runFailed);
    QVERIFY(macros->runMacro(QStringLiteral("DefineRanges")).isEmpty());
    QCOMPARE(failures.count(), 0);
    QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
    const auto definition = scene.doc->workbook()->sheetAt(0).protectedRanges().first();
    const auto before = scene.doc->recoverySnapshot();
    const auto unlockSteps = scene.doc->undoStack()->count();
    QVERIFY(macros->runMacro(QStringLiteral("WrongPassword")).isEmpty());
    QCOMPARE(failures.count(), 1); QVERIFY(failures.first().at(0).toString().contains(QStringLiteral("1004")));
    QVERIFY(dialogOpened(scene, "macroErrorDialog")); QVERIFY(answer(scene, "macroErrorDialog", true)); failures.clear();
    QVERIFY(!scene.doc->editAccess()->canEdit(0, {{1, 0}, {1, 0}}));
    QVERIFY(macros->runMacro(QStringLiteral("UnlockOnly")).isEmpty());
    QCOMPARE(scene.doc->recoverySnapshot(), before); QCOMPARE(scene.doc->undoStack()->count(), unlockSteps);
    QVERIFY(scene.doc->editAccess()->canEdit(0, {{1, 0}, {1, 0}}));
    QVERIFY(scene.doc->workbook()->isCellLocked(0, {1, 0}));
    QVERIFY(macros->runMacro(QStringLiteral("WriteInput")).isEmpty()); QCOMPARE(cellNumber(scene, 1, 0), 42.0);
    scene.doc->undoStack()->undo(); QVERIFY(blank(scene, 1, 0));
    scene.doc->editAccess()->relock();
    auto *manager = scene.host.review()->editRanges(); bool prompted = false;
    const auto promptConnection = connect(manager, &QindaOffice::Apps::QindaCalc::CalcEditRanges::unlockRequested, manager, [&] {
        prompted = manager->unlockState().value(QStringLiteral("pending")).toBool() && dialogOpened(scene, "editRangeUnlockDialog");
        if (!prompted) { manager->runCommand(QString::fromLatin1(ActionId::kCalcEditRangeCancelUnlock)); return; }
        grab(scene, QStringLiteral("M111-vba-range-unlock-1280"));
        setText(scene, "editRangeUnlockPassword", QStringLiteral("secret"));
        QTimer::singleShot(8000, manager, [manager] { manager->cancelPendingUnlock(); });
        auto *submit = scene.item(QStringLiteral("editRangeUnlockSubmit"));
        if (!submit) { manager->cancelPendingUnlock(); return; }
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, submit->mapToScene(QPointF(submit->width()/2, submit->height()/2)).toPoint());
    }, Qt::QueuedConnection);
    QVERIFY(macros->runMacro(QStringLiteral("UnlockPrompt")).isEmpty()); QVERIFY(prompted);
    disconnect(promptConnection);
    QVERIFY(scene.doc->editAccess()->canEdit(0, {{1, 0}, {1, 0}}));
    QCOMPARE(failures.count(), 0);
    scene.doc->editAccess()->relock();
    const auto stopConnection = connect(manager, &QindaOffice::Apps::QindaCalc::CalcEditRanges::unlockRequested, macros, &CalcMacros::stop, Qt::QueuedConnection);
    QVERIFY(macros->runMacro(QStringLiteral("UnlockPrompt")).isEmpty()); disconnect(stopConnection);
    QVERIFY(!manager->unlockPending()); QVERIFY(!scene.doc->editAccess()->canEdit(0, {{1, 0}, {1, 0}}));
    QCOMPARE(failures.count(), 1); QCOMPARE(failures.first().at(0).toString(), QStringLiteral("Macro stopped"));
    QVERIFY(dialogOpened(scene, "macroErrorDialog")); QVERIFY(answer(scene, "macroErrorDialog", true));
    failures.clear();
    QTimer::singleShot(0, macros, &CalcMacros::stop);
    QVERIFY(macros->runMacro(QStringLiteral("UnlockOnly")).isEmpty());
    QVERIFY(!scene.doc->editAccess()->canEdit(0, {{1, 0}, {1, 0}}));
    QCOMPARE(failures.count(), 1); QCOMPARE(failures.first().at(0).toString(), QStringLiteral("Macro stopped"));
    QVERIFY(dialogOpened(scene, "macroErrorDialog")); QVERIFY(answer(scene, "macroErrorDialog", true));
    SpreadsheetDocument recovered; QString error; QVERIFY2(recovered.loadRecovery(before, &error), qPrintable(error));
    QCOMPARE(recovered.workbook()->sheetAt(0).protectedRanges().first().identity, definition.identity);
    QVERIFY(!recovered.editAccess()->canEdit(0, {{1, 0}, {1, 0}}));
    scene.doc->undoStack()->undo(); QVERIFY(scene.doc->workbook()->sheetAt(0).protectedRanges().isEmpty());
    scene.doc->undoStack()->redo(); QCOMPARE(scene.doc->workbook()->sheetAt(0).protectedRanges().first().identity, definition.identity);
    QVERIFY(!scene.doc->editAccess()->canEdit(0, {{1, 0}, {1, 0}}));
}

void CalcMacrosUiTest::disabledUntilEnabled()
{
    QTemporaryDir dir;
    const QString path = writeMacroBook(dir.path());
    QVERIFY(!path.isEmpty());
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    QVERIFY(open(scene, path));
    CalcMacros *macros = scene.host.macros();
    QVERIFY(macros->hasProject());
    QVERIFY(!macros->enabled());
    QTRY_VERIFY(scene.item(QStringLiteral("macroNoticeBar"))->isVisible());
    // Nothing ran: no Workbook_Open, the function is unknown.
    QVERIFY(blank(scene, 0, 3));
    QCOMPARE(cell(scene, 0, 0, 1), QindaOffice::Calc::Value(QindaOffice::Calc::Err::Name));
    QVERIFY(!macros->runMacro(QStringLiteral("FillCells")).isEmpty()); // refused
    QVERIFY(blank(scene, 0, 0));
    // The macro list is there before consent (nothing runs to list it).
    QCOMPARE(macros->macroList().size(), 3);
    grab(scene, QStringLiteral("M114-macro-notice-1280"));
    QMetaObject::invokeMethod(scene.item(QStringLiteral("enableContentButton")), "clicked");
    QTRY_VERIFY(macros->enabled());
    QTRY_VERIFY(!scene.item(QStringLiteral("macroNoticeBar"))->isVisible());
    QCOMPARE(cellText(scene, 0, 3), QStringLiteral("opened"));      // Workbook_Open
    QCOMPARE(cellNumber(scene, 0, 1), 10.0); // =Twice(5)
    QCOMPARE(scene.doc->undoStack()->undoText(), QStringLiteral("Workbook_Open"));
    // A function typed into a cell now works like a built-in one.
    scene.grid->setCursorCell(4, 2);
    scene.host.commitFormulaBar(QStringLiteral("=Twice(21)+1"));
    QCOMPARE(cellNumber(scene, 4, 2), 43.0);
    // Typing fires Worksheet_Change.
    scene.grid->setCursorCell(0, 4);
    scene.host.commitFormulaBar(QStringLiteral("41"));
    QCOMPARE(cellNumber(scene, 0, 5), 42.0);
    // Undo takes back the handler's step, then the typing.
    QCOMPARE(scene.doc->undoStack()->undoText(), QStringLiteral("Worksheet_Change"));
    scene.doc->undoStack()->undo();
    QVERIFY(blank(scene, 0, 5));
    QCOMPARE(cellNumber(scene, 0, 4), 41.0);
    // A new document withdraws the consent.
    QVERIFY(open(scene, path));
    QVERIFY(!scene.host.macros()->enabled());
}

void CalcMacrosUiTest::trustedDocuments()
{
    QTemporaryDir dir;
    const QString path = writeMacroBook(dir.path());
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(open(scene, path));
        QQuickItem *trust = scene.item(QStringLiteral("trustDocumentButton"));
        QVERIFY(trust != nullptr);
        QTRY_VERIFY(trust->isVisible());
        QMetaObject::invokeMethod(trust, "clicked");
        QTRY_VERIFY(scene.host.macros()->enabled());
        QCOMPARE(scene.host.macros()->trustedDocuments().size(), 1);
    }
    {
        // Trusted: Workbook_Open runs as it opens, and no bar shows.
        Scene scene(QSize(1280, 800));
        QVERIFY(scene.ready());
        QVERIFY(open(scene, path));
        QVERIFY(scene.host.macros()->enabled());
        QTRY_COMPARE(cellText(scene, 0, 3), QStringLiteral("opened"));
        QVERIFY(!scene.item(QStringLiteral("macroNoticeBar"))->isVisible());
    }
    // Other code at the trusted path (the file replaced, or edited
    // elsewhere) is asked about again.
    QVERIFY(QFile::remove(path));
    QCOMPARE(writeMacroBook(dir.path(), QStringLiteral("\nSub Planted()\nEnd Sub\n")), path);
    {
        Scene scene(QSize(1280, 800));
        QVERIFY(scene.ready());
        QVERIFY(open(scene, path));
        QVERIFY(!scene.host.macros()->enabled());
        QTRY_VERIFY(scene.item(QStringLiteral("macroNoticeBar"))->isVisible());
        QVERIFY(blank(scene, 0, 3));
        // Macro Security lists it; Clear All forgets it.
        trigger(scene, ActionId::kCalcMacroSecurity);
        QVERIFY(dialogOpened(scene, "macroSecurityDialog"));
        QVERIFY(scene.item(QStringLiteral("trustedDocument_0")) != nullptr);
        QMetaObject::invokeMethod(scene.item(QStringLiteral("clearTrusted")), "clicked");
        QTRY_VERIFY(scene.host.macros()->trustedDocuments().isEmpty());
        QVERIFY(answer(scene, "macroSecurityDialog", true));
    }
}

void CalcMacrosUiTest::editorEditSaveReopen()
{
    QTemporaryDir dir;
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    CalcMacros *macros = scene.host.macros();
    QVERIFY(!macros->hasProject());
    // Developer ▸ Visual Basic opens the editor, a window of its own.
    trigger(scene, ActionId::kCalcVisualBasic);
    QQuickWindow *editorWindow = nullptr;
    QTRY_VERIFY((editorWindow = scene.window->findChild<QQuickWindow *>(QStringLiteral("vbaEditorWindow"))) != nullptr);
    QTRY_VERIFY(editorWindow->isVisible());
    // Insert ▸ Module from the editor's toolbar.
    QQuickItem *insert = findItem(editorWindow->contentItem(), QStringLiteral("vbaInsertModule"));
    QVERIFY(insert);
    QMetaObject::invokeMethod(insert, "clicked");
    QCOMPARE(macros->currentModule(), QStringLiteral("Module1"));
    QVERIFY(macros->hasProject());
    QVERIFY(macros->enabled()); // the owner's own code runs without asking
    const int steps = scene.doc->undoStack()->count();
    QindaTK::CodeDocument *editor = editorOf(macros);
    QVERIFY(editor);
    editor->setText(QStringLiteral("Sub Hello()\n    Range(\"B2\").Value = 42\nEnd Sub\n"));
    QVERIFY(macros->commitEditor());
    QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
    QCOMPARE(scene.doc->undoStack()->undoText(), QStringLiteral("Edit macro code"));
    QVERIFY(macros->runMacro(QStringLiteral("Hello")).isEmpty());
    QCOMPARE(cellNumber(scene, 1, 1), 42.0);
    // Undo takes the code edit back too, and the macro is gone with it.
    scene.doc->undoStack()->undo(); // the run
    scene.doc->undoStack()->undo(); // the code
    QVERIFY(!editor->text().contains(QLatin1String("Hello")));
    QVERIFY(!macros->runMacro(QStringLiteral("Hello")).isEmpty());
    scene.doc->undoStack()->redo();
    QVERIFY(editor->text().contains(QLatin1String("Hello")));
    // Save As .xlsx asks Excel's question first: No goes back to Save As,
    // Yes saves the workbook without its project.
    const QString plain = dir.filePath(QStringLiteral("plain.xlsx"));
    QSignalSpy asked(&scene.host, &CalcHost::saveFormatConsentRequested);
    QSignalSpy saveAsAgain(&scene.host, &CalcHost::saveAsDialogRequested);
    scene.host.saveAsPathChosen(QUrl::fromLocalFile(plain), QStringLiteral("Excel Workbook (*.xlsx)"));
    QCOMPARE(asked.size(), 1);
    QVERIFY(asked.first().at(1).toString().contains(QLatin1String("VB project")));
    QVERIFY(dialogOpened(scene, "macroSaveFormatDialog"));
    grab(scene, QStringLiteral("M114-macro-free-question-1280"));
    QVERIFY(answer(scene, "macroSaveFormatDialog", false)); // No
    QCOMPARE(saveAsAgain.size(), 1);
    QVERIFY(!QFile::exists(plain));
    scene.host.saveAsPathChosen(QUrl::fromLocalFile(plain), QStringLiteral("Excel Workbook (*.xlsx)"));
    QVERIFY(dialogOpened(scene, "macroSaveFormatDialog"));
    QVERIFY(answer(scene, "macroSaveFormatDialog", true)); // Yes
    QTRY_VERIFY(QFile::exists(plain));
    QString error;
    QindaOffice::Calc::Workbook macroFree;
    QVERIFY2(QindaOffice::Calc::IO::readXlsxFile(plain, &macroFree, &error), qPrintable(error));
    QVERIFY(!macroFree.vba.present());
    // Save As .xlsm asks nothing and writes the project.
    const QString path = dir.filePath(QStringLiteral("edited.xlsm"));
    scene.host.saveAsPathChosen(QUrl::fromLocalFile(path), QStringLiteral("Excel Macro-Enabled Workbook (*.xlsm)"));
    QCOMPARE(asked.size(), 2);
    QTRY_VERIFY(QFile::exists(path));
    Scene again(QSize(1280, 800));
    QVERIFY(again.ready());
    QVERIFY(open(again, path));
    QVERIFY(again.host.macros()->hasProject());
    QVERIFY(!again.host.macros()->enabled());
    const QindaOffice::Calc::VbaModuleSource *module = again.doc->workbook()->vba.module(QStringLiteral("Module1"));
    QVERIFY(module);
    QVERIFY(module->code.contains(QLatin1String("Range(\"B2\").Value = 42")));
    QCOMPARE(again.doc->workbook()->source.codeName, QStringLiteral("ThisWorkbook"));
    // The editor shows the module without its Attribute lines.
    again.host.macros()->selectModule(QStringLiteral("Module1"));
    QCOMPARE(editorOf(again.host.macros())->text(),
             QStringLiteral("Sub Hello()\n    Range(\"B2\").Value = 42\nEnd Sub\n"));
    // Recovery carries the code.
    SpreadsheetDocument restored;
    QVERIFY(restored.loadRecovery(scene.doc->recoverySnapshot(), &error));
    QCOMPARE(restored.workbook()->vba.modules, scene.doc->workbook()->vba.modules);
}

void CalcMacrosUiTest::macrosDialogRunOptionsDelete()
{
    QTemporaryDir dir;
    Scene scene(QSize(1280, 800));
    QVERIFY(scene.ready());
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    QVERIFY(open(scene, writeMacroBook(dir.path())));
    CalcMacros *macros = scene.host.macros();
    macros->enableContent(false);
    QVERIFY(macros->enabled());
    trigger(scene, ActionId::kCalcMacros);
    QVERIFY(dialogOpened(scene, "macrosDialog"));
    QVERIFY(scene.item(QStringLiteral("macroRow_FillCells")) != nullptr);
    QMetaObject::invokeMethod(scene.item(QStringLiteral("macroRow_FillCells")), "clicked");
    grab(scene, QStringLiteral("M114-macros-dialog-1280"));
    const int steps = scene.doc->undoStack()->count();
    QVERIFY(answer(scene, "macrosDialog", true)); // Run
    QCOMPARE(cellNumber(scene, 2, 0), 30.0);
    QCOMPARE(scene.doc->undoStack()->count(), steps + 1); // the whole run is one step
    QCOMPARE(scene.doc->undoStack()->undoText(), QStringLiteral("FillCells"));
    scene.doc->undoStack()->undo();
    QVERIFY(blank(scene, 0, 0) && blank(scene, 2, 0));
    // Options: Ctrl+K and a description, kept as Excel's attributes.
    QVERIFY(macros->setMacroOptions(QStringLiteral("FillCells"), QStringLiteral("k"), QStringLiteral("Fills A1:A3")).isEmpty());
    const QString code = scene.doc->workbook()->vba.module(QStringLiteral("Module1"))->code;
    QVERIFY(code.contains(QLatin1String("Attribute FillCells.VB_Description = \"Fills A1:A3\"")));
    QVERIFY(code.contains(QLatin1String("Attribute FillCells.VB_ProcData.VB_Invoke_Func = \"k\\n14\"")));
    QCOMPARE(macros->shortcuts().first().toMap().value(QStringLiteral("sequence")).toString(), QStringLiteral("Ctrl+K"));
    scene.window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(scene.window));
    QTest::keyClick(scene.window, Qt::Key_K, Qt::ControlModifier);
    QTRY_COMPARE(cellNumber(scene, 2, 0), 30.0);
    // Create and Delete.
    QVERIFY(macros->createMacro(QStringLiteral("Fresh")).isEmpty());
    QCOMPARE(macros->macroList().size(), 4);
    QVERIFY(macros->deleteMacro(QStringLiteral("Fresh")).isEmpty());
    QCOMPARE(macros->macroList().size(), 3);
    QVERIFY(!scene.doc->workbook()->vba.module(QStringLiteral("Module1"))->code.contains(QLatin1String("Sub Fresh")));
}

void CalcMacrosUiTest::messageBoxAndStop()
{
    QTemporaryDir dir;
    Scene scene(QSize(1280, 800));
    QVERIFY(scene.ready());
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    QVERIFY(open(scene, writeMacroBook(dir.path())));
    CalcMacros *macros = scene.host.macros();
    macros->enableContent(false);
    // A run waits for MsgBox in a nested event loop: what the owner does
    // there happens in this timer, inside that loop.
    QString shown;
    QTimer answerer;
    answerer.setInterval(50);
    connect(&answerer, &QTimer::timeout, this, [&] {
        QObject *dialog = popup(scene, "macroMessageDialog");
        if (dialog == nullptr || !dialog->property("opened").toBool()) return;
        answerer.stop();
        shown = dialog->property("text").toString();
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("M114-macro-msgbox-1280"));
        QMetaObject::invokeMethod(dialog, "accept"); // Yes
    });
    answerer.start();
    QVERIFY(macros->runMacro(QStringLiteral("AskMe")).isEmpty());
    QCOMPARE(shown, QStringLiteral("Write it?"));
    QCOMPARE(cellText(scene, 0, 2), QStringLiteral("yes"));
    // A macro that never ends. Under it the window takes nothing: Ctrl+Z
    // and typing do not reach the workbook; the running dialog shows after
    // 400 ms and its Stop ends the run, one undo step away from before.
    const int steps = scene.doc->undoStack()->count();
    bool sawDialog = false;
    QTimer stopper;
    stopper.setInterval(50);
    connect(&stopper, &QTimer::timeout, this, [&] {
        QObject *dialog = popup(scene, "macroRunningDialog");
        if (dialog == nullptr || !dialog->property("opened").toBool()) {
            QTest::keyClick(scene.window, Qt::Key_Z, Qt::ControlModifier);
            QTest::keyClick(scene.window, Qt::Key_Q);
            QTest::keyClick(scene.window, Qt::Key_Return);
            return;
        }
        stopper.stop();
        sawDialog = true;
        QMetaObject::invokeMethod(dialog, "reject"); // Stop
    });
    scene.window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(scene.window));
    scene.grid->forceActiveFocus();
    scene.grid->setCursorCell(9, 0);
    stopper.start(); // its first tick comes inside the run
    QVERIFY(macros->runMacro(QStringLiteral("Forever")).isEmpty());
    QVERIFY(sawDialog);
    QVERIFY(!macros->running());
    QCOMPARE(scene.doc->undoStack()->count(), steps);
    QCOMPARE(cellText(scene, 0, 2), QStringLiteral("yes"));
    QVERIFY(blank(scene, 9, 0));
    QVERIFY(dialogOpened(scene, "macroErrorDialog"));
    QVERIFY(popup(scene, "macroErrorDialog")->property("text").toString().contains(QLatin1String("interrupted")));
    QVERIFY(answer(scene, "macroErrorDialog", true));
    // Esc stops a run too.
    QTimer escaper;
    escaper.setInterval(100);
    connect(&escaper, &QTimer::timeout, this, [&] {
        escaper.stop();
        QTest::keyClick(scene.window, Qt::Key_Escape);
    });
    escaper.start();
    QVERIFY(macros->runMacro(QStringLiteral("Forever")).isEmpty());
    QVERIFY(!macros->running());
    QVERIFY(dialogOpened(scene, "macroErrorDialog"));
    QVERIFY(answer(scene, "macroErrorDialog", true));
}

void CalcMacrosUiTest::grabs()
{
    if (qEnvironmentVariableIsEmpty("QQO_GRAB_DIR")) QSKIP("QQO_GRAB_DIR not set");
    QTemporaryDir dir;
    const QString path = writeMacroBook(dir.path());
    for (const QString &theme : {QStringLiteral("sloom-light"), QStringLiteral("sloom-dark")}) {
        QindaOffice::Quick::Preferences::instance().setThemePreset(theme);
        const QString tone = theme.endsWith(QLatin1String("light")) ? QStringLiteral("light") : QStringLiteral("dark");
        for (const int width : {1280, 520}) {
            Scene scene(QSize(width, 760));
            QVERIFY(scene.ready());
            QVERIFY(QTest::qWaitForWindowExposed(scene.window));
            QVERIFY(open(scene, path));
            scene.host.setActiveSheet(0);
            // The Developer tab under the message bar.
            QQuickItem *ribbon = scene.item(QStringLiteral("officeRibbon"));
            QVERIFY(ribbon != nullptr);
            QVariant ok;
            QMetaObject::invokeMethod(ribbon, "activateTab", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, QStringLiteral("developer")));
            QVERIFY(ok.toBool());
            QTest::qWait(250);
            grab(scene, QStringLiteral("M114-developer-%1-%2").arg(width).arg(tone));
            scene.host.macros()->enableContent(false);
            scene.host.macros()->openEditor();
            QQuickWindow *editor = nullptr;
            QTRY_VERIFY((editor = scene.window->findChild<QQuickWindow *>(QStringLiteral("vbaEditorWindow"))) != nullptr);
            editor->resize(width, 640);
            QVERIFY(QTest::qWaitForWindowExposed(editor));
            QTest::qWait(300);
            QindaOffice::Test::saveGrab(editor, QStringLiteral("M114-editor-%1-%2").arg(width).arg(tone));
            editor->close();
            trigger(scene, ActionId::kCalcMacros);
            QVERIFY(dialogOpened(scene, "macrosDialog"));
            grab(scene, QStringLiteral("M114-macros-%1-%2").arg(width).arg(tone));
            QVERIFY(answer(scene, "macrosDialog", false));
        }
    }
}

CALC_TEST_MAIN(CalcMacrosUiTest)
#include "tst_calc_macros_ui.moc"
