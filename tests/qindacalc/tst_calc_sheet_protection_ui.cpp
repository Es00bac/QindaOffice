// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "qindacalc/src/calc_macros.h"
#include "qindacalc/src/calc_edit_access.h"
#include "qindacalc/src/calc_edit_ranges.h"
#include "qindacalc/src/calc_review.h"
#include <QSignalSpy>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QUndoStack>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace {
const QString program = QStringLiteral(
    "Public held As Object\n"
    "Sub UiProtect()\nActiveSheet.Protect Password:=\"sheet\", UserInterfaceOnly:=True\nSet held = Range(\"A1\")\nheld.Value = 7\nEnd Sub\n"
    "Sub ModeOnly()\nActiveSheet.Protect Password:=\"sheet\", UserInterfaceOnly:=True\nEnd Sub\n"
    "Sub WriteAgain()\nheld.Value = 8\nDebug.Print ActiveSheet.ProtectionMode\nEnd Sub\n"
    "Sub Mode()\nDebug.Print ActiveSheet.ProtectionMode\nEnd Sub\n"
    "Sub UnprotectOmitted()\nActiveSheet.Unprotect\nEnd Sub\n"
    "Sub Partial()\nActiveSheet.Protect Password:=\"sheet\", Contents:=False, DrawingObjects:=True, Scenarios:=False, AllowFormattingCells:=True\nEnd Sub\n");
bool install(Scene &scene)
{
    const bool ok = scene.doc->editWorkbook(QStringLiteral("Install macro fixture"), [](Calc::Workbook &book, qint32 *) {
        book.vba.state = Calc::WorkbookVba::State::Editable;
        book.vba.modules = {{QStringLiteral("Module1"), Calc::VbaModuleSource::Kind::Standard, program}}; return QString();
    }, false);
    scene.host.macros()->enableContent(false);
    return ok && scene.host.macros()->enabled();
}
}
class CalcSheetProtectionUiTest : public QObject {
    Q_OBJECT
private slots:
    void interfaceOnlySurvivesCellUndoButNotProtectionUndoOrRecovery()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(install(scene));
        auto *macros = scene.host.macros(); QSignalSpy failures(macros, &QindaOffice::Apps::QindaCalc::CalcMacros::runFailed);
        QVERIFY(macros->runMacro(QStringLiteral("UiProtect")).isEmpty()); QCOMPARE(failures.count(), 0);
        const auto identity = scene.doc->workbook()->sheetAt(0).identity();
        QSignalSpy refused(scene.doc, &SpreadsheetDocument::editRefused);
        scene.doc->applyInput({0, 0}, QStringLiteral("User"));
        QCOMPARE(cell(scene, 0, 0, 0), Calc::Value(7.0)); QCOMPARE(refused.count(), 1);
        const auto before = scene.doc->recoverySnapshot(); const int steps = scene.doc->undoStack()->count();
        QVERIFY(macros->runMacro(QStringLiteral("ModeOnly")).isEmpty());
        QCOMPARE(scene.doc->recoverySnapshot(), before); QCOMPARE(scene.doc->undoStack()->count(), steps);
        QVERIFY(macros->runMacro(QStringLiteral("WriteAgain")).isEmpty()); QCOMPARE(failures.count(), 0);
        QCOMPARE(cell(scene, 0, 0, 0), Calc::Value(8.0));
        scene.doc->undoStack()->undo(); QCOMPARE(cell(scene, 0, 0, 0), Calc::Value(7.0));
        QCOMPARE(scene.doc->workbook()->sheetAt(0).identity(), identity);
        QVERIFY(macros->runMacro(QStringLiteral("WriteAgain")).isEmpty()); QCOMPARE(failures.count(), 0);
        QVERIFY(macros->immediateText().endsWith(QStringLiteral("True"))); // held Range and UI-only mode survived the rebuilt sheets
        QVERIFY(scene.doc->unprotectSheet(QStringLiteral("sheet")));
        scene.doc->undoStack()->undo(); // same protection record, but its expired mode must not return
        QVERIFY(macros->runMacro(QStringLiteral("Mode")).isEmpty()); QVERIFY(macros->immediateText().endsWith(QStringLiteral("False")));
        SpreadsheetDocument recovered; QString error;
        QVERIFY2(recovered.loadRecovery(before, &error), qPrintable(error));
        QCOMPARE(recovered.workbook()->sheetAt(0).identity(), identity);
        QVERIFY(!recovered.editAccess()->canEdit(0, {{0, 0}, {0, 0}}));
    }
    void drawingOnlyProtectionKeepsContentsEditableAndDefinitionsGuarded()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(install(scene));
        QVERIFY(scene.host.macros()->runMacro(QStringLiteral("Partial")).isEmpty());
        const auto &p = scene.doc->workbook()->sheetAt(0).protection(); QVERIFY(!p.enabled); QVERIFY(p.objects); QVERIFY(p.isProtected());
        scene.doc->applyInput({0, 0}, QStringLiteral("User")); QCOMPARE(cell(scene, 0, 0, 0), Calc::Value(QStringLiteral("User")));
        QVERIFY(scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcUnprotectSheet))->isEnabled());
        QVERIFY(!scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcProtectSheet))->isEnabled());
        scene.doc->setComment({0, 0}, {{}, QStringLiteral("Blocked")}); QVERIFY(!scene.doc->workbook()->sheetAt(0).commentAt({0, 0}));
        auto *manager = scene.host.review()->editRanges(); manager->begin();
        QVERIFY(!manager->state().value(QStringLiteral("refusal")).toString().isEmpty());
        QVERIFY(scene.doc->unprotectSheet(QStringLiteral("sheet"))); QVERIFY(!scene.doc->workbook()->sheetAt(0).protection().isProtected());
    }
    void sheetCopiesDoNotInheritModesAndDuplicateRecoveryIdsAreRefused()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(install(scene));
        QVERIFY(scene.host.macros()->runMacro(QStringLiteral("UiProtect")).isEmpty());
        const auto original = scene.doc->workbook()->sheetAt(0).identity();
        scene.doc->duplicateSheet(0, QStringLiteral("Copy")); QCOMPARE(scene.doc->workbook()->sheetCount(), 2);
        QVERIFY(scene.doc->workbook()->sheetAt(1).identity() != original);
        scene.doc->setActiveSheet(1);
        QVERIFY(scene.host.macros()->runMacro(QStringLiteral("Mode")).isEmpty());
        QVERIFY(scene.host.macros()->immediateText().endsWith(QStringLiteral("False")));
        QVERIFY(scene.doc->workbook()->sheetAt(1).protection().enabled);
        const auto payload = scene.doc->recoverySnapshot();
        const auto tag = QByteArrayLiteral("QINDACALC-Z/1\n");
        QVERIFY(payload.startsWith(tag));
        auto json = QJsonDocument::fromJson(qUncompress(payload.mid(tag.size()))).object();
        auto sheets = json.value(QStringLiteral("sheets")).toArray(); QCOMPARE(sheets.size(), 2);
        auto duplicate = sheets.at(1).toObject(); duplicate.insert(QStringLiteral("identity"), original.toString(QUuid::WithoutBraces)); sheets[1] = duplicate;
        json.insert(QStringLiteral("sheets"), sheets);
        SpreadsheetDocument rejected; QString error;
        QVERIFY(!rejected.loadRecovery(QJsonDocument(json).toJson(), &error)); QVERIFY(error.contains(QStringLiteral("duplicate sheet identities")));
    }
    void scenarioProtectionIsIndependentAndRespectsIndividualLocks()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        Calc::Scenario locked; locked.name = QStringLiteral("Locked"); locked.cells = {{0, 0}}; locked.values = {QStringLiteral("4")}; locked.hidden = true;
        auto open = locked; open.name = QStringLiteral("Open"); open.locked = false; open.hidden = false;
        Calc::ScenarioSet set; set.scenarios = {locked, open}; scene.doc->setScenarios(set, QStringLiteral("Fixture"));
        QVERIFY(scene.doc->editWorkbook(QStringLiteral("Scenario protection"), [](Calc::Workbook &book, qint32 *) {
            Calc::SheetProtection p; p.scenarios = true; book.sheetAt(0).setProtection(p); return QString();
        }, false));
        QCOMPARE(scene.host.scenarioList().size(), 1); QVERIFY(scene.host.scenarioState(0).isEmpty());
        QVERIFY(!scene.doc->showScenario(0)); QVERIFY(scene.doc->showScenario(1));
        set.scenarios[1].comment = QStringLiteral("Allowed"); scene.doc->setScenarios(set, QStringLiteral("Edit open"));
        QCOMPARE(scene.doc->workbook()->sheetAt(0).scenarios().scenarios.at(1).comment, QStringLiteral("Allowed"));
        set.scenarios[0].comment = QStringLiteral("Refused"); scene.doc->setScenarios(set, QStringLiteral("Edit locked"));
        QVERIFY(scene.doc->workbook()->sheetAt(0).scenarios().scenarios.at(0).comment.isEmpty());
        set.scenarios.removeAt(0); scene.doc->setScenarios(set, QStringLiteral("Delete locked"));
        QCOMPARE(scene.doc->workbook()->sheetAt(0).scenarios().scenarios.size(), 2);
        QVERIFY(scene.doc->editWorkbook(QStringLiteral("Contents protection"), [](Calc::Workbook &book, qint32 *) {
            Calc::SheetProtection p; p.enabled = true; book.sheetAt(0).setProtection(p); return QString();
        }, false));
        QCOMPARE(scene.host.scenarioList().size(), 2); QVERIFY(!scene.host.scenarioState(0).isEmpty());
        scene.doc->setScenarios(set, QStringLiteral("Delete now allowed"));
        QCOMPARE(scene.doc->workbook()->sheetAt(0).scenarios().scenarios.size(), 1);
        QVERIFY(!scene.doc->showScenario(0)); // locked cell contents remain protected
    }
    void passwordDialogPixels_data()
    {
        QTest::addColumn<int>("width"); QTest::addColumn<QString>("preset");
        for (const auto &theme : {QStringLiteral("sloom-dark"), QStringLiteral("sloom-light")}) for (int width : {1280, 520})
            QTest::newRow(qPrintable(theme + QString::number(width))) << width << theme;
    }
    void passwordDialogPixels()
    {
        QFETCH(int, width); QFETCH(QString, preset);
        Scene scene(QSize(width, 900)); QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(install(scene));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        auto *theme = scene.engine.singletonInstance<QObject *>(QStringLiteral("QindaTK"), QStringLiteral("Theme")); bool applied = false;
        QVERIFY(QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied), Q_ARG(QString, preset))); QVERIFY(applied);
        auto *macros = scene.host.macros(); QVERIFY(macros->runMacro(QStringLiteral("Partial")).isEmpty());
        bool answered = false;
        connect(macros, &QindaOffice::Apps::QindaCalc::CalcMacros::passwordRequested, macros, [&](const QString &, const QString &) {
            if (!dialogOpened(scene, "macroPasswordDialog")) { macros->answerInput(false, {}); return; }
            auto *field = scene.item(QStringLiteral("macroPasswordField"));
            if (!field || field->property("echoMode").toInt() != 2) { macros->answerInput(false, {}); return; } // QtQuick TextInput.Password
            setText(scene, "macroPasswordField", QStringLiteral("sheet"));
            grab(scene, QStringLiteral("M114-worksheet-password-%1-%2").arg(preset).arg(width));
            answered = answer(scene, "macroPasswordDialog", true);
        }, Qt::QueuedConnection);
        QVERIFY(macros->runMacro(QStringLiteral("UnprotectOmitted")).isEmpty()); QVERIFY(answered);
        QVERIFY(!scene.doc->workbook()->sheetAt(0).protection().isProtected());
        QVERIFY(text(scene, "macroPasswordField").isEmpty());
    }
};
CALC_TEST_MAIN(CalcSheetProtectionUiTest)
#include "tst_calc_sheet_protection_ui.moc"
