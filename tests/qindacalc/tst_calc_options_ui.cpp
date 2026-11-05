// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "qindacalc/src/calc_options.h"
#include "qindacalc/src/calc_header_assets.h"
#include "qindacalc/src/calc_templates.h"
#include "qindacalc/src/calc_spelling.h"
#include <QFile>
#include <QDir>
#include <QWheelEvent>
#include <QSettings>
#include <QScopeGuard>
#include <QUndoStack>
#include <algorithm>
using namespace CalcTest;
using namespace CalcTest::M78;
using namespace QindaOffice::Apps::QindaCalc;
namespace Calc = QindaOffice::Calc;
class CalcOptionsUiTest : public QObject {
    Q_OBJECT
    QVariantMap original;
private slots:
    void initTestCase() { original = CalcOptions::instance().snapshot(); }
    void init() { QTest::failOnWarning(QRegularExpression(QStringLiteral(".*CalcOptionsDialog.*(TypeError|ReferenceError).*"))); }
    void cleanup() { QVERIFY(CalcOptions::instance().apply(original).isEmpty()); }
    void headerAssetCacheTracksItsPackageOwner()
    {
        Calc::Workbook book; book.addSheet(QStringLiteral("First")); book.addSheet(QStringLiteral("Second"));
        auto source = book.sheetAt(0).source(); source.part = QStringLiteral("xl/worksheets/sheet1.xml"); book.sheetAt(0).setSource(source);
        source.part = QStringLiteral("xl/worksheets/sheet2.xml"); book.sheetAt(1).setSource(source);
        book.source.carried = QByteArrayLiteral("First immutable package"); int reads = 0;
        HeaderAssetsCache cache([&](const Calc::Workbook &owner, qint32 sheet) {
            ++reads; Calc::IO::LegacyPrintAssets assets;
            assets.pictures.insert(QStringLiteral("CH"), {owner.source.carried + QByteArray::number(sheet), {}, {}}); return assets;
        });
        QCOMPARE(cache.get(book, 0).pictures.value(QStringLiteral("CH")).bytes, QByteArrayLiteral("First immutable package0"));
        for (int frame = 0; frame < 100; ++frame) static_cast<void>(cache.get(book, 0));
        QCOMPARE(reads, 1);
        book.setCellInput(0, {0, 0}, QStringLiteral("Changed cell")); static_cast<void>(cache.get(book, 0)); QCOMPARE(reads, 1);
        book.source.carried = QByteArray(book.source.carried.constData(), book.source.carried.size());
        static_cast<void>(cache.get(book, 0)); QCOMPARE(reads, 1);
        QCOMPARE(cache.get(book, 1).pictures.value(QStringLiteral("CH")).bytes, QByteArrayLiteral("First immutable package1")); QCOMPARE(reads, 2);
        book.source.carried = QByteArrayLiteral("New immutable package");
        QCOMPARE(cache.get(book, 1).pictures.value(QStringLiteral("CH")).bytes, QByteArrayLiteral("New immutable package1")); QCOMPARE(reads, 3);
        book.source.carried.clear(); QVERIFY(cache.get(book, 1).pictures.isEmpty()); QCOMPARE(reads, 3);
    }
    void optionsAreAtomicAndPersistAcrossInstances()
    {
        QTemporaryDir directory; const auto path = directory.filePath(QStringLiteral("options.json"));
        CalcOptions options(path); const auto before = options.snapshot();
        QVERIFY(!options.apply({{QStringLiteral("enterMoves"), false}, {QStringLiteral("decimalPlaces"), 301}}).isEmpty());
        QCOMPARE(options.snapshot(), before); QVERIFY(!QFile::exists(path));
        QVERIFY(options.apply({{QStringLiteral("enterDirection"), QStringLiteral("right")},
            {QStringLiteral("fixedDecimal"), true}, {QStringLiteral("decimalPlaces"), 2},
            {QStringLiteral("personalTemplateFolder"), directory.path()}}).isEmpty());
        CalcOptions opened(path); QCOMPARE(opened.enterDirection(), QStringLiteral("right"));
        QCOMPARE(opened.correctedInput(QStringLiteral("123")), QStringLiteral("1.23"));
        QCOMPARE(opened.correctedInput(QStringLiteral("123.")), QStringLiteral("123."));
        QCOMPARE(opened.correctedInput(QStringLiteral("'123")), QStringLiteral("'123"));
        QCOMPARE(opened.personalTemplateFolder(), directory.path());
        const auto saved = opened.snapshot();
        QVERIFY(!opened.apply({{QStringLiteral("replacements"), QVariantList{
            QVariantMap{{QStringLiteral("from"), QStringLiteral("teh")}, {QStringLiteral("to"), QStringLiteral("the")}},
            QVariantMap{{QStringLiteral("from"), QStringLiteral("TEH")}, {QStringLiteral("to"), QStringLiteral("bad")}}}}}).isEmpty());
        QCOMPARE(opened.snapshot(), saved);
    }
    void legacyBooleanPreferencesAndWriteFailuresStayHonest()
    {
        QSettings legacy; const auto key = QStringLiteral("calc/proofing/ignoreUppercase");
        const bool existed = legacy.contains(key); const auto previous = legacy.value(key);
        const auto restore = qScopeGuard([&] { if (existed) legacy.setValue(key, previous); else legacy.remove(key); });
        legacy.setValue(key, QStringLiteral("false")); legacy.sync();
        QTemporaryDir directory; CalcOptions options(directory.filePath(QStringLiteral("migrated.json")));
        const auto values = options.snapshot(); QCOMPARE(values.value(QStringLiteral("proofUppercase")).metaType().id(), QMetaType::Bool);
        QVERIFY(!values.value(QStringLiteral("proofUppercase")).toBool());
        QVERIFY(options.apply({{QStringLiteral("enterMoves"), false}}).isEmpty());
        QFile blocker(directory.filePath(QStringLiteral("parent-file"))); QVERIFY(blocker.open(QIODevice::WriteOnly)); blocker.write("Keep this"); blocker.close();
        CalcOptions blocked(blocker.fileName() + QStringLiteral("/options.json")); const auto before = blocked.snapshot();
        QSignalSpy refused(&blocked, &CalcOptions::saveFailed);
        QVERIFY(!blocked.apply({{QStringLiteral("enterMoves"), false}}).isEmpty()); QCOMPARE(refused.count(), 1); QCOMPARE(blocked.snapshot(), before);
        QVERIFY(blocker.open(QIODevice::ReadOnly)); QCOMPARE(blocker.readAll(), QByteArrayLiteral("Keep this"));
    }
    void stagedDialogCancelsAndAppliesToEveryWindow()
    {
        Scene first, second; QVERIFY2(first.ready(), qPrintable(first.error)); QVERIFY2(second.ready(), qPrintable(second.error));
        trigger(first, ActionId::kCalcOptions); QVERIFY(dialogOpened(first, "calcOptionsDialog"));
        auto *dialog = popup(first, "calcOptionsDialog"); auto draft = dialog->property("draft").toMap();
        draft[QStringLiteral("view.formulaBar")] = false; draft[QStringLiteral("quickAnalysis")] = false;
        dialog->setProperty("draft", draft); dialog->setProperty("page", 2);
        auto *from = first.item(QStringLiteral("autoCorrectFrom")), *to = first.item(QStringLiteral("autoCorrectTo"));
        QVERIFY(from && to); QTRY_VERIFY(from->isVisible());
        from->setProperty("text", QStringLiteral("adress")); to->setProperty("text", QStringLiteral("address"));
        auto *add = first.item(QStringLiteral("autoCorrectAdd")); QVERIFY(add && add->isEnabled());
        QVERIFY(QMetaObject::invokeMethod(add, "clicked")); draft = dialog->property("draft").toMap();
        QCOMPARE(from->property("text").toString(), QStringLiteral("adress"));
        QVERIFY(QMetaObject::invokeMethod(dialog, "reject"));
        QCOMPARE(CalcOptions::instance().correctedInput(QStringLiteral("adress")), QStringLiteral("adress"));
        QVERIFY(CalcOptions::instance().formulaBar()); QVERIFY(CalcOptions::instance().quickAnalysis());
        QTRY_VERIFY(!dialog->property("opened").toBool());
        trigger(first, ActionId::kCalcOptions); QVERIFY(dialogOpened(first, "calcOptionsDialog"));
        dialog->setProperty("draft", draft); QVERIFY(QMetaObject::invokeMethod(dialog, "accept"));
        QTRY_VERIFY(!first.item(QStringLiteral("formulaBar"))->isVisible());
        QTRY_VERIFY(!second.item(QStringLiteral("formulaBar"))->isVisible());
        QVERIFY(!second.host.viewTools()->quickAnalysis());
        QCOMPARE(CalcOptions::instance().correctedInput(QStringLiteral("adress")), QStringLiteral("address"));
        QVERIFY(second.host.actions()->entry(QString::fromLatin1(ActionId::kCalcQuickAnalysis)));
    }
    void invalidNumberDraftStaysVisibleAndCancelCanReopen()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        trigger(scene, ActionId::kCalcOptions); QVERIFY(dialogOpened(scene, "calcOptionsDialog"));
        auto *dialog = popup(scene, "calcOptionsDialog"); auto values = dialog->property("draft").toMap();
        values[QStringLiteral("fixedDecimal")] = true; QVERIFY(dialog->setProperty("draft", values));
        auto *field = scene.item(QStringLiteral("calcOption_decimalPlaces")); QVERIFY(field);
        auto *input = field->findChild<QQuickItem *>(QStringLiteral("numberInput")); QVERIFY(input);
        input->forceActiveFocus(); QTRY_VERIFY(input->hasActiveFocus()); input->setProperty("text", QStringLiteral("invalid"));
        QTest::keyClick(scene.window, Qt::Key_Return); QTRY_VERIFY(field->property("inputInvalid").toBool());
        QVERIFY(!dialog->property("primaryEnabled").toBool()); QVERIFY(dialog->property("opened").toBool());
        QVERIFY(!CalcOptions::instance().snapshot().value(QStringLiteral("fixedDecimal")).toBool());
        QVERIFY(QMetaObject::invokeMethod(dialog, "reject")); QTRY_VERIFY(!dialog->property("opened").toBool());
        trigger(scene, ActionId::kCalcOptions); QVERIFY(dialogOpened(scene, "calcOptionsDialog"));
        QVERIFY(!field->property("inputInvalid").toBool()); QVERIFY(dialog->property("primaryEnabled").toBool());
    }
    void directEditingOptionsRouteInputAndEnterCorrectly()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QVERIFY(CalcOptions::instance().apply({{QStringLiteral("inCellEditing"), false},
            {QStringLiteral("enterDirection"), QStringLiteral("right")}, {QStringLiteral("view.formulaBar"), false}}).isEmpty());
        scene.grid->setCursorCell(2, 2); scene.grid->forceActiveFocus(); QTest::keyClick(scene.window, Qt::Key_F2);
        auto *formula = scene.item(QStringLiteral("formulaField")); QVERIFY(formula); QTRY_VERIFY(formula->hasActiveFocus());
        QVERIFY(scene.item(QStringLiteral("formulaBar"))->isVisible()); QVERIFY(!scene.grid->isEditing());
        formula->setProperty("text", QStringLiteral("teh")); QTest::keyClick(scene.window, Qt::Key_Return);
        QCOMPARE(scene.doc->inputTextAt({2, 2}), QStringLiteral("the")); QCOMPARE(scene.grid->cursorCell(), (Calc::CellAddr{2, 3}));
        scene.grid->forceActiveFocus(); QTest::keyClick(scene.window, Qt::Key_Return, Qt::ShiftModifier);
        QCOMPARE(scene.grid->cursorCell(), (Calc::CellAddr{2, 2}));
        QVERIFY(CalcOptions::instance().apply({{QStringLiteral("enterMoves"), false}, {QStringLiteral("fixedDecimal"), true}}).isEmpty());
        QVERIFY(scene.host.viewTools()->applyFormulaEntry(QStringLiteral("123")));
        QCOMPARE(scene.doc->workbook()->cellValue(0, 2, 2), Calc::Value(1.23)); QCOMPARE(scene.grid->cursorCell(), (Calc::CellAddr{2, 2}));
        scene.doc->undoStack()->undo(); QCOMPARE(scene.doc->inputTextAt({2, 2}), QStringLiteral("the"));
        QVERIFY(CalcOptions::instance().apply({{QStringLiteral("wheelZoom"), true}}).isEmpty());
        const auto point = scene.grid->mapToScene(QPointF(scene.grid->width() / 2, scene.grid->height() / 2));
        QWheelEvent wheel(point, scene.window->mapToGlobal(point.toPoint()), {}, {0, 120}, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        const auto before = scene.grid->zoom(); QCoreApplication::sendEvent(scene.window, &wheel); QVERIFY(scene.grid->zoom() > before);
    }
    void personalFolderRefreshesStableTemplateCommands()
    {
        QTemporaryDir firstFolder, secondFolder;
        for (const auto &folder : {firstFolder.path(), secondFolder.path()}) {
            QFile file(folder + QStringLiteral("/Personal_Budget.csv")); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("Value\n21\n");
        }
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(CalcOptions::instance().apply({{QStringLiteral("personalTemplateFolder"), firstFolder.path()}}).isEmpty());
        const auto firstEntries = scene.host.templates()->entries();
        QVERIFY(std::any_of(firstEntries.cbegin(), firstEntries.cend(), [&](const auto &entry) { return entry.toMap().value(QStringLiteral("path")).toString().startsWith(firstFolder.path()); }));
        QCOMPARE(scene.host.templates()->directory().toLocalFile(), firstFolder.path());
        QString firstId; for (const auto &id : scene.host.templateActionIds()) if (id.startsWith(QLatin1String("calcTemplate_Personal_Budget"))) firstId = id;
        QVERIFY(!firstId.isEmpty());
        QVERIFY(CalcOptions::instance().apply({{QStringLiteral("personalTemplateFolder"), secondFolder.path()}}).isEmpty());
        QVERIFY(!scene.host.templateActionIds().contains(firstId)); QVERIFY(!scene.host.actions()->entry(firstId)->isEnabled());
        QString nextId; for (const auto &id : scene.host.templateActionIds()) if (id.startsWith(QLatin1String("calcTemplate_Personal_Budget"))) nextId = id;
        QVERIFY(!nextId.isEmpty()); QVERIFY(nextId != firstId);
        QVERIFY(CalcOptions::instance().apply({{QStringLiteral("personalTemplateFolder"), firstFolder.path()}}).isEmpty());
        QVERIFY(scene.host.templateActionIds().contains(firstId));
    }
    void optionPagesAtBothWidths()
    {
        for (int width : {1280, 520}) {
            Scene scene(QSize(width, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(QTest::qWaitForWindowExposed(scene.window));
            auto *ribbon = scene.item(QStringLiteral("officeRibbon")); QVERIFY(ribbon);
            QVERIFY(ribbon->setProperty("currentTabId", QStringLiteral("file")));
            grab(scene, QStringLiteral("M113_options_file_%1").arg(width));
            trigger(scene, ActionId::kCalcOptions); QVERIFY(dialogOpened(scene, "calcOptionsDialog"));
            auto *dialog = popup(scene, "calcOptionsDialog");
            QCOMPARE(scene.item(QStringLiteral("autoCorrectFrom"))->property("text").toString(), QStringLiteral("teh"));
            QCOMPARE(scene.item(QStringLiteral("autoCorrectTo"))->property("text").toString(), QStringLiteral("the"));
            for (int page = 0; page < 4; ++page) {
                QVERIFY(dialog->setProperty("page", page)); grab(scene, QStringLiteral("M113_options_%1_%2").arg(page).arg(width));
            }
        }
    }
};
CALC_TEST_MAIN(CalcOptionsUiTest)
#include "tst_calc_options_ui.moc"
