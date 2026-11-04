// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_test_support.h"
#include "calc_m78_support.h"
#include "qindacalc/src/calc_edit_access.h"
#include "qindacalc/src/calc_edit_ranges.h"
#include "qindacalc/src/calc_edit_ranges_refs.h"
#include "qindacalc/src/calc_recovery.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QUndoStack>
#include <QTimer>
#include <QFutureWatcher>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace App = QindaOffice::Apps::QindaCalc;
namespace {
QByteArray oldPayload(const App::SpreadsheetDocument &doc)
{
    auto root = QJsonDocument::fromJson(App::snapshotToJson(App::takeSnapshot(*doc.workbook(), doc.activeSheet()))).object();
    auto sheets = root.value(QStringLiteral("sheets")).toArray();
    for (int i = 0; i < sheets.size(); ++i) {
        auto sheet = sheets.at(i).toObject();
        sheet.remove(QStringLiteral("protectedRanges"));
        sheet.remove(QStringLiteral("protectedRangesInitialized"));
        sheets[i] = sheet;
    }
    root.insert(QStringLiteral("sheets"), sheets);
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}
void install(App::SpreadsheetDocument &doc)
{
    Calc::ProtectedRange range;
    range.name = QStringLiteral("Regional inputs");
    range.areas = {{{1, 0}, {3, 1}}, {{7, 4}, {7, 4}}};
    Calc::setProtectedRangePassword(&range, QStringLiteral("secret"));
    doc.editWorkbook(QStringLiteral("Define edit ranges"), [&](Calc::Workbook &book, qint32 *) {
        book.sheetAt(0).setProtectedRanges({range}); return QString();
    }, false);
}
}
class CalcProtectedRangesUiTest : public QObject {
    Q_OBJECT
private slots:
    void grantsAreSessionOnlyAndDoNotChangeLockedFormatting()
    {
        App::SpreadsheetDocument doc; install(doc);
        Calc::SheetProtection p; doc.protectSheet(p, QStringLiteral("sheet"));
        auto *access = doc.editAccess();
        const auto key = Calc::protectedRangeAccessKey(doc.workbook()->sheetAt(0).protectedRanges().first());
        const auto before = doc.recoverySnapshot();
        const auto steps = doc.undoStack()->count();
        QVERIFY(!access->canEdit(0, {{1, 0}, {1, 0}}));
        QVERIFY(!access->unlock(0, key, QStringLiteral("wrong")).isEmpty());
        QVERIFY(access->unlock(0, key, QStringLiteral("secret")).isEmpty());
        QVERIFY(access->canEdit(0, {{1, 0}, {3, 1}}));
        QVERIFY(!access->canEdit(0, {{0, 0}, {3, 1}}));
        QVERIFY(doc.workbook()->isCellLocked(0, {1, 0}));
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), steps);
        QVERIFY(doc.refuseLockedCells({{1, 0}, {1, 0}}, false)); // format/sort checks still use physical lock
        doc.applyInput({1, 0}, QStringLiteral("42"));
        QCOMPARE(doc.workbook()->cellValue(0, 1, 0), Calc::Value(42.0));
        doc.undoStack()->undo();
        QVERIFY(access->canEdit(0, {{1, 0}, {1, 0}}));
        App::SpreadsheetDocument recovered;
        QString error;
        QVERIFY(recovered.loadRecovery(doc.recoverySnapshot(), &error));
        QVERIFY(!recovered.editAccess()->canEdit(0, {{1, 0}, {1, 0}}));
        doc.editWorkbook(QStringLiteral("Change definition"), [](Calc::Workbook &book, qint32 *) {
            auto ranges = book.sheetAt(0).protectedRanges(); ranges.first().name = QStringLiteral("Changed"); book.sheetAt(0).setProtectedRanges(ranges); return QString();
        }, false);
        doc.undoStack()->undo();
        QVERIFY(!access->canEdit(0, {{1, 0}, {1, 0}})); // Undo does not resurrect the old grant
        QVERIFY(access->unlock(0, key, QStringLiteral("secret")).isEmpty());
        QVERIFY(doc.unprotectSheet(QStringLiteral("sheet")));
        doc.protectSheet(p, QStringLiteral("sheet"));
        QVERIFY(!access->canEdit(0, {{1, 0}, {1, 0}}));
    }
    void passwordlessRangesAndPromptedEditsUseTheSameGuard()
    {
        App::SpreadsheetDocument doc; install(doc);
        Calc::SheetProtection p; doc.protectSheet(p, {});
        auto *access = doc.editAccess();
        int prompts = 0;
        access->setPrompt([&](qint32 s, Calc::CellAddr at, const QList<int> &choices) {
            ++prompts;
            if (at != Calc::CellAddr{1, 0} || choices.size() != 1) return false;
            return access->unlock(s, Calc::protectedRangeAccessKey(doc.workbook()->sheetAt(s).protectedRanges().at(choices.first())), QStringLiteral("secret")).isEmpty();
        });
        doc.applyInput({1, 0}, QStringLiteral("23"));
        QCOMPARE(prompts, 1);
        QCOMPARE(doc.workbook()->cellValue(0, 1, 0), Calc::Value(23.0));
        doc.applyInput({2, 1}, QStringLiteral("24"));
        QCOMPARE(prompts, 1);
        access->relock();
        access->setPrompt([](qint32, Calc::CellAddr, const QList<int> &) { return false; });
        doc.applyInput({1, 0}, QStringLiteral("Must be cancelled"));
        QCOMPARE(doc.workbook()->cellValue(0, 1, 0), Calc::Value(23.0));
        access->setPrompt([&](qint32, Calc::CellAddr, const QList<int> &) {
            doc.editWorkbook(QStringLiteral("Outside edit"), [](Calc::Workbook &book, qint32 *) { book.setCellInput(0, {0, 5}, QStringLiteral("Outside")); return QString(); }, false);
            return true;
        });
        doc.applyInput({1, 0}, QStringLiteral("Must be stale"));
        QCOMPARE(doc.workbook()->cellValue(0, 1, 0), Calc::Value(23.0));
        QCOMPARE(doc.workbook()->cellValue(0, 0, 5), Calc::Value(QStringLiteral("Outside")));
        access->setPrompt({});
        QVERIFY(doc.unprotectSheet({}));
        doc.editWorkbook(QStringLiteral("Remove range password"), [](Calc::Workbook &book, qint32 *) {
            auto ranges = book.sheetAt(0).protectedRanges(); Calc::setProtectedRangePassword(&ranges.first(), {}); book.sheetAt(0).setProtectedRanges(ranges); return QString();
        }, false);
        doc.protectSheet(p, {});
        doc.applyInput({1, 0}, QStringLiteral("Everyone"));
        QCOMPARE(doc.workbook()->cellValue(0, 1, 0), Calc::Value(QStringLiteral("Everyone")));
    }
    void managerReferencesArePureLocalReferences()
    {
        Calc::Workbook book; book.addSheet(QStringLiteral("Q1 Data"));
        QString error;
        const auto refs = App::editRangeReferences(book, 0, QStringLiteral("='Q1 Data'!$A$2:$B$4,$E$8"), &error);
        QCOMPARE(refs, (QList<Calc::CellRange>{{{1, 0}, {3, 1}}, {{7, 4}, {7, 4}}}));
        QVERIFY(App::editRangeReferences(book, 0, QStringLiteral("=A:A"), &error).first().bottomRight.row == Calc::Sheet::kMaxRows - 1);
        QVERIFY(App::editRangeReferences(book, 0, QStringLiteral("=Other!A1"), &error).isEmpty());
        QVERIFY(App::editRangeReferences(book, 0, QStringLiteral("=OFFSET(A1,0,0)"), &error).isEmpty());
        QVERIFY(App::editRangeReferences(book, 0, QStringLiteral("=XFE1"), &error).isEmpty());
        QVERIFY(App::editRangeReferences(book, 0, QStringLiteral("='[Book.xlsx]Sheet1'!A1"), &error).isEmpty());
        QCOMPARE(App::editRangeReferences(book, 0, App::editRangeReferenceText(refs), &error), refs);
    }
    void rangeManagerEditsAreValidatedUndoableAndRevisionScoped()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        install(*scene.doc);
        auto *manager = scene.host.review()->editRanges();
        manager->begin();
        const auto command = [&](const char *id, const QVariantMap &draft = QVariantMap{}) { return manager->runCommand(QString::fromLatin1(id), draft); };
        QVERIFY(command(ActionId::kCalcEditRangeModify).isEmpty());
        const auto before = scene.doc->recoverySnapshot();
        QVERIFY(!command(ActionId::kCalcEditRangeSave, {{QStringLiteral("title"), QStringLiteral("Changed")}, {QStringLiteral("refs"), QStringLiteral("=Other!A1")}}).isEmpty());
        QCOMPARE(scene.doc->recoverySnapshot(), before);
        const auto hash = scene.doc->workbook()->sheetAt(0).protectedRanges().first().hashValue;
        QVERIFY(command(ActionId::kCalcEditRangeSave, {{QStringLiteral("title"), QStringLiteral("Changed")}, {QStringLiteral("refs"), QStringLiteral("=$C$2:$C$4")}}).isEmpty());
        QCOMPARE(scene.doc->workbook()->sheetAt(0).protectedRanges().first().hashValue, hash);
        QVERIFY(scene.doc->workbook()->sheetAt(0).protectedRanges().first().contains({1, 2}));
        scene.doc->undoStack()->undo();
        QCOMPARE(scene.doc->recoverySnapshot(), before);
        QVERIFY(command(ActionId::kCalcEditRangesRefresh).isEmpty());
        QVERIFY(command(ActionId::kCalcEditRangeModify).isEmpty());
        scene.doc->applyInput({0, 0}, QStringLiteral("Outside edit"));
        QVERIFY(!command(ActionId::kCalcEditRangeSave, {{QStringLiteral("title"), QStringLiteral("Stale")}, {QStringLiteral("refs"), QStringLiteral("=A1")}}).isEmpty());
        QCOMPARE(scene.doc->workbook()->sheetAt(0).protectedRanges().first().name, QStringLiteral("Regional inputs"));
        QVERIFY(command(ActionId::kCalcEditRangesRefresh).isEmpty());
        QVERIFY(command(ActionId::kCalcEditRangeDelete).isEmpty());
        QVERIFY(scene.doc->workbook()->sheetAt(0).protectedRanges().isEmpty());
        scene.doc->undoStack()->undo();
        QCOMPARE(scene.doc->workbook()->sheetAt(0).protectedRanges().size(), 1);
        Calc::SheetProtection p; scene.doc->protectSheet(p, {});
        QVERIFY(command(ActionId::kCalcEditRangesRefresh).isEmpty());
        QVERIFY(!command(ActionId::kCalcEditRangeNew).isEmpty());
    }
    void aCancelledBatchCannotWritePreviouslyAuthorizedCells()
    {
        App::SpreadsheetDocument doc; install(doc);
        doc.editWorkbook(QStringLiteral("Second range"), [](Calc::Workbook &book, qint32 *) {
            auto ranges = book.sheetAt(0).protectedRanges(); auto second = ranges.first();
            second.name = QStringLiteral("Second"); second.areas = {{{5, 0}, {5, 0}}}; ranges.append(second);
            book.sheetAt(0).setProtectedRanges(ranges); return QString();
        }, false);
        Calc::SheetProtection p; doc.protectSheet(p, {});
        int prompts = 0;
        doc.editAccess()->setPrompt([&](qint32 s, Calc::CellAddr, const QList<int> &choices) {
            if (++prompts > 1) return false;
            return doc.editAccess()->unlock(s, Calc::protectedRangeAccessKey(doc.workbook()->sheetAt(s).protectedRanges().at(choices.first())), QStringLiteral("secret")).isEmpty();
        });
        const auto before = doc.recoverySnapshot();
        doc.applyInputs({{{1, 0}, QStringLiteral("First")}, {{5, 0}, QStringLiteral("Second")}}, QStringLiteral("Batch"));
        QCOMPARE(prompts, 2);
        QCOMPARE(doc.recoverySnapshot(), before);
        doc.clearAreas({{{1, 0}, {1, 0}}}, App::ClearWhat::Formats);
        QCOMPARE(doc.recoverySnapshot(), before);
    }
    void clearingRichFormatsDetachesUndoState()
    {
        App::SpreadsheetDocument doc;
        doc.applyInput({0, 0}, QStringLiteral("Bold plain"));
        auto rich = std::make_shared<Calc::RichText>();
        Calc::RunFont bold; bold.bold = true;
        rich->runs = {{QStringLiteral("Bold"), bold}, {QStringLiteral(" plain"), Calc::RunFont{}}};
        QVERIFY(doc.workbook()->setRichText(0, {0, 0}, rich));
        const auto before = doc.recoverySnapshot();
        doc.clearAreas({{{0, 0}, {0, 0}}}, App::ClearWhat::Formats);
        QVERIFY(!doc.workbook()->sheetAt(0).cellAt({0, 0})->rich);
        doc.undoStack()->undo();
        QCOMPARE(doc.recoverySnapshot(), before);
    }
    void cancelledOrStalePasswordChecksCannotGrantAccess()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        install(*scene.doc);
        Calc::SheetProtection p; scene.doc->protectSheet(p, {});
        auto *manager = scene.host.review()->editRanges();
        manager->begin();
        const auto command = [&](const char *id, const QVariantMap &draft = QVariantMap{}) { return manager->runCommand(QString::fromLatin1(id), draft); };
        QVERIFY(command(ActionId::kCalcEditRangeUnlock).isEmpty());
        QVERIFY(command(ActionId::kCalcEditRangeSubmitPassword, {{QStringLiteral("password"), QStringLiteral("secret")}}).isEmpty());
        QVERIFY(manager->unlockState().value(QStringLiteral("checking")).toBool());
        QVERIFY(command(ActionId::kCalcEditRangeCancelUnlock).isEmpty());
        QTRY_VERIFY(manager->findChildren<QFutureWatcherBase *>().isEmpty());
        QVERIFY(!scene.doc->editAccess()->canEdit(0, {{1, 0}, {1, 0}}));
        QVERIFY(dialogClosed(scene, "editRangeUnlockDialog"));
        QVERIFY(command(ActionId::kCalcEditRangeUnlock).isEmpty());
        QVERIFY(command(ActionId::kCalcEditRangeSubmitPassword, {{QStringLiteral("password"), QStringLiteral("secret")}}).isEmpty());
        scene.doc->editWorkbook(QStringLiteral("Outside edit"), [](Calc::Workbook &book, qint32 *) { book.setCellInput(0, {0, 6}, QStringLiteral("Outside")); return QString(); }, false);
        QTRY_VERIFY(manager->findChildren<QFutureWatcherBase *>().isEmpty());
        QVERIFY(manager->unlockState().value(QStringLiteral("stale")).toBool());
        QVERIFY(!scene.doc->editAccess()->canEdit(0, {{1, 0}, {1, 0}}));
        QVERIFY(command(ActionId::kCalcEditRangeCancelUnlock).isEmpty());
    }
    void managerAndUnlockDialogPixels_data()
    {
        QTest::addColumn<int>("width"); QTest::addColumn<QString>("preset");
        for (const auto &theme : {QStringLiteral("sloom-dark"), QStringLiteral("sloom-light")}) for (int width : {1280, 520})
            QTest::newRow(qPrintable(theme + QString::number(width))) << width << theme;
    }
    void managerAndUnlockDialogPixels()
    {
        QFETCH(int, width); QFETCH(QString, preset);
        Scene scene(QSize(width, 900));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        auto *theme = scene.engine.singletonInstance<QObject *>(QStringLiteral("QindaTK"), QStringLiteral("Theme"));
        bool applied = false;
        QVERIFY(QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied), Q_ARG(QString, preset)));
        QVERIFY(applied);
        auto *manager = scene.host.review()->editRanges();
        trigger(scene, ActionId::kCalcAllowEditRanges);
        QVERIFY(dialogOpened(scene, "editRangesDialog"));
        grab(scene, QStringLiteral("M111-edit-ranges-empty-%1-%2").arg(preset).arg(width));
        QVERIFY(manager->runCommand(QString::fromLatin1(ActionId::kCalcEditRangeNew)).isEmpty());
        QVERIFY(setText(scene, "editRangeTitle", QStringLiteral("Regional inputs")));
        QVERIFY(setText(scene, "editRangeReferences", QStringLiteral("=$A$2:$B$4,$E$8")));
        QVERIFY(scene.item(QStringLiteral("editRangePasswordOption"))->setProperty("currentIndex", 1));
        QVERIFY(setText(scene, "editRangePassword", QStringLiteral("secret")));
        QVERIFY(setText(scene, "editRangeConfirm", QStringLiteral("secret")));
        grab(scene, QStringLiteral("M111-edit-ranges-new-%1-%2").arg(preset).arg(width));
        auto *save = scene.item(QStringLiteral("editRangeSave"));
        QVERIFY(save && save->isVisible() && save->isEnabled());
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, save->mapToScene(QPointF(save->width()/2, save->height()/2)).toPoint());
        QTRY_COMPARE(scene.doc->workbook()->sheetAt(0).protectedRanges().size(), 1);
        QCOMPARE(scene.doc->workbook()->sheetAt(0).protectedRanges().first().name, QStringLiteral("Regional inputs"));
        QVERIFY(answer(scene, "editRangesDialog", true));
        Calc::SheetProtection p; scene.doc->protectSheet(p, QStringLiteral("sheet"));
        bool promptChecked = false;
        QTimer::singleShot(0, manager, [&] {
            const auto finish = [&] { manager->runCommand(QString::fromLatin1(ActionId::kCalcEditRangeCancelUnlock)); };
            if (!dialogOpened(scene, "editRangeUnlockDialog")) { finish(); return; }
            grab(scene, QStringLiteral("M111-edit-range-unlock-%1-%2").arg(preset).arg(width));
            if (!setText(scene, "editRangeUnlockPassword", QStringLiteral("wrong"))) { finish(); return; }
            auto *submit = scene.item(QStringLiteral("editRangeUnlockSubmit"));
            if (!submit || !submit->isEnabled()) { finish(); return; }
            QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, submit->mapToScene(QPointF(submit->width()/2, submit->height()/2)).toPoint());
            if (!QTest::qWaitFor([&] { return !manager->unlockState().value(QStringLiteral("error")).toString().isEmpty(); })) { finish(); return; }
            if (!text(scene, "editRangeUnlockPassword").isEmpty()) { finish(); return; }
            grab(scene, QStringLiteral("M111-edit-range-password-error-%1-%2").arg(preset).arg(width));
            setText(scene, "editRangeUnlockPassword", QStringLiteral("secret"));
            if (!submit || !submit->isEnabled()) { finish(); return; }
            QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, submit->mapToScene(QPointF(submit->width()/2, submit->height()/2)).toPoint());
            promptChecked = true;
        });
        scene.doc->applyInput({1, 0}, QStringLiteral("42"));
        QVERIFY(promptChecked);
        QCOMPARE(scene.doc->workbook()->cellValue(0, 1, 0), Calc::Value(42.0));
        QVERIFY(scene.doc->workbook()->sheetAt(0).protection().enabled);
        trigger(scene, ActionId::kCalcAllowEditRanges);
        QVERIFY(dialogOpened(scene, "editRangesDialog"));
        QVERIFY(text(scene, "editRangeStatus").contains(QStringLiteral("unlocked")));
        grab(scene, QStringLiteral("M111-edit-ranges-unlocked-%1-%2").arg(preset).arg(width));
    }
    void definitionsUndoAndRecoverWithoutPlaintext()
    {
        App::SpreadsheetDocument doc;
        install(doc);
        const auto definition = doc.workbook()->sheetAt(0).protectedRanges().first();
        doc.undoStack()->undo();
        QVERIFY(doc.workbook()->sheetAt(0).protectedRanges().isEmpty());
        doc.undoStack()->redo();
        QVERIFY(doc.workbook()->sheetAt(0).protectedRanges().first() == definition);
        QVERIFY(!App::snapshotToJson(App::takeSnapshot(*doc.workbook(), 0)).contains("secret"));
        App::SpreadsheetDocument recovered;
        QString error;
        QVERIFY2(recovered.loadRecovery(doc.recoverySnapshot(), &error), qPrintable(error));
        QVERIFY(recovered.workbook()->sheetAt(0).protectedRanges().first() == definition);
        QVERIFY(recovered.workbook()->sheetAt(0).protectedRangesInitialized());
    }
    void oldRecoveryHydratesOnceAndKnownDeletionWins()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath(QStringLiteral("inputs.xlsx"));
        App::SpreadsheetDocument original;
        install(original);
        QString error;
        QVERIFY2(original.save(path, &error), qPrintable(error));
        App::SpreadsheetDocument loaded;
        QVERIFY2(loaded.load(path, &error), qPrintable(error));
        loaded.insertRows(2, 2);
        const auto areas = loaded.workbook()->sheetAt(0).protectedRanges().first().areas;
        App::SpreadsheetDocument recovered;
        QVERIFY2(recovered.loadRecovery(oldPayload(loaded), &error), qPrintable(error));
        QCOMPARE(recovered.workbook()->sheetAt(0).protectedRanges().first().areas, areas);
        App::SpreadsheetDocument again;
        QVERIFY2(again.loadRecovery(recovered.recoverySnapshot(), &error), qPrintable(error));
        QCOMPARE(again.workbook()->sheetAt(0).protectedRanges().first().areas, areas);
        recovered.editWorkbook(QStringLiteral("Remove definition"), [](Calc::Workbook &book, qint32 *) {
            book.sheetAt(0).setProtectedRanges({}); return QString();
        }, false);
        QVERIFY2(again.loadRecovery(recovered.recoverySnapshot(), &error), qPrintable(error));
        QVERIFY(again.workbook()->sheetAt(0).protectedRanges().isEmpty());
        QVERIFY(again.workbook()->sheetAt(0).protectedRangesInitialized());
    }
    void copiedSheetsHaveIndependentDefinitions()
    {
        App::SpreadsheetDocument doc;
        install(doc);
        const auto original = doc.workbook()->sheetAt(0).protectedRanges();
        doc.duplicateSheet(0, QStringLiteral("Copy"));
        QCOMPARE(doc.workbook()->sheetCount(), 2);
        QVERIFY(doc.workbook()->sheetAt(1).protectedRanges() == original);
        doc.editWorkbook(QStringLiteral("Change copied definition"), [](Calc::Workbook &book, qint32 *) {
            auto ranges = book.sheetAt(1).protectedRanges();
            ranges.first().areas = {{{10, 0}, {12, 1}}};
            book.sheetAt(1).setProtectedRanges(ranges); return QString();
        }, false);
        QVERIFY(doc.workbook()->sheetAt(0).protectedRanges() == original);
        QVERIFY(doc.workbook()->sheetAt(1).protectedRanges() != original);
        doc.undoStack()->undo();
        QVERIFY(doc.workbook()->sheetAt(1).protectedRanges() == original);
        doc.undoStack()->undo();
        QCOMPARE(doc.workbook()->sheetCount(), 1);
        QVERIFY(doc.workbook()->sheetAt(0).protectedRanges() == original);
    }
    void missingOldSourcePreventsSilentLossOnSave()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath(QStringLiteral("inputs.xlsx"));
        App::SpreadsheetDocument doc;
        install(doc);
        QString error;
        QVERIFY2(doc.save(path, &error), qPrintable(error));
        App::SpreadsheetDocument loaded;
        QVERIFY2(loaded.load(path, &error), qPrintable(error));
        loaded.editWorkbook(QStringLiteral("Damage source fixture"), [](Calc::Workbook &book, qint32 *) {
            book.source.carried = QByteArrayLiteral("Unreadable source"); return QString();
        }, false);
        App::SpreadsheetDocument recovered;
        QVERIFY2(recovered.loadRecovery(oldPayload(loaded), &error), qPrintable(error));
        QVERIFY(!recovered.workbook()->sheetAt(0).protectedRangesInitialized());
        QVERIFY(!recovered.openWarnings().isEmpty());
        recovered.insertRows(0, 1);
        QVERIFY(!recovered.workbook()->sheetAt(0).protectedRangesInitialized());
        recovered.duplicateSheet(0, QStringLiteral("Must not copy"));
        QCOMPARE(recovered.workbook()->sheetCount(), 1);
        const auto destination = dir.filePath(QStringLiteral("keep.xlsx"));
        QFile file(destination);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("Unchanged destination"); file.close();
        QVERIFY(!recovered.save(destination, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArrayLiteral("Unchanged destination"));
    }
};
CALC_TEST_MAIN(CalcProtectedRangesUiTest)
#include "tst_calc_protected_ranges_ui.moc"
