// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "qindacalc/src/calc_templates.h"
#include "qindacalc/src/calc_links.h"
#include "qindacalc/src/calc_macros.h"
#include "office_application.h"
#include "recovery_journal.h"
#include "xlsx_bridge.h"
#include "calc_io/calc_io_schema.h"
#include "drawing_doc.h"
#include <QDir>
#include <QFile>
#include <QUndoStack>
#include <QStandardPaths>
using namespace CalcTest;
using namespace CalcTest::M78;
using namespace QindaOffice;
using namespace QindaOffice::Apps::QindaCalc;
namespace {
struct Windows {
    QTemporaryDir state;
    QByteArray previousState = qgetenv("XDG_STATE_HOME");
    QQmlApplicationEngine engine;
    Quick::OfficeApplication app;
    Windows()
    {
        qputenv("XDG_STATE_HOME", state.path().toUtf8());
        engine.addImportPath(QStringLiteral(QQO_QINDATK_QML_ROOT));
        app.setHostFactory([] { return new CalcHost; });
        app.setWindowComponent(&engine, QUrl(QStringLiteral("qrc:/qt/qml/QindaOffice/Calc/CalcWindow.qml")));
        app.journal()->setDebounceInterval(1);
    }
    ~Windows()
    {
        static_cast<void>(QTest::qWaitFor([this] {
            for (auto *host : app.hosts()) if (host->isLoading()) return false;
            return true;
        }, 30000));
        for (auto *host : app.hosts()) delete host;
        qputenv("XDG_STATE_HOME", previousState);
    }
    CalcHost *fresh() { return qobject_cast<CalcHost *>(app.newWindow()); }
};
Calc::Workbook sample()
{
    Calc::Workbook book; book.addSheet(QStringLiteral("Sheet1"));
    book.setCellInput(0, {0, 0}, QStringLiteral("21")); book.setCellInput(0, {1, 0}, QStringLiteral("=A1*2"));
    book.source.title = QStringLiteral("Template fixture"); return book;
}
QByteArray bytes(const QString &path)
{
    QFile file(path); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}
}
class CalcTemplatesUiTest : public QObject {
    Q_OBJECT
private slots:
    void init() { QTest::failOnWarning(QRegularExpression(QStringLiteral(".*(CalcTemplateDialogs|TemplateGalleryDialog).*(TypeError|ReferenceError).*"))); }
    void templateRequestCreatesIndependentUntitledWindowAndRecovery()
    {
        QTemporaryDir directory; const auto source = directory.filePath(QStringLiteral("estimate.xltx")); QString error;
        QVERIFY2(Calc::IO::writeXlsxFile(sample(), source, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(source);
        const auto original = bytes(source); QVERIFY(!original.isEmpty());
        Windows windows; auto *origin = windows.fresh(); QVERIFY(origin);
        origin->spreadsheetDocument()->applyInput({0, 0}, QStringLiteral("Keep my unsaved work"));
        QVERIFY(origin->templates()->open(QUrl::fromLocalFile(source)).isEmpty());
        QCOMPARE(windows.app.windowCount(), 2);
        auto *copy = qobject_cast<CalcHost *>(windows.app.hosts().last()); QVERIFY(copy && copy != origin);
        QVERIFY(origin->window() && copy->window() && origin->window() != copy->window());
        auto *doc = copy->spreadsheetDocument();
        QVERIFY(doc->canonicalPath().isEmpty()); QVERIFY(doc->isDirty()); QVERIFY(!copy->isPristineUntitled());
        QCOMPARE(doc->workbook()->cellValue(0, 1, 0), Calc::Value(42.0));
        QCOMPARE(origin->spreadsheetDocument()->workbook()->cellValue(0, 0, 0), Calc::Value(QStringLiteral("Keep my unsaved work")));
        doc->applyInput({0, 0}, QStringLiteral("50")); doc->undoStack()->undo();
        QCOMPARE(doc->workbook()->cellValue(0, 0, 0), Calc::Value(21.0)); QVERIFY(doc->isDirty()); QVERIFY(!copy->isPristineUntitled());
        QTRY_VERIFY(windows.app.journal()->pendingKeys().size() >= 2);
        for (const auto &key : windows.app.journal()->pendingKeys()) {
            const auto entry = windows.app.journal()->entry(key); QVERIFY(entry);
            QVERIFY(entry->untitled); QVERIFY(entry->path.isEmpty());
        }
        // Observe the save request without launching a native picker in this
        // lifecycle test; the same host then receives the chosen local path.
        QObject::disconnect(copy, &Quick::DocumentHost::saveAsDialogRequested, nullptr, nullptr);
        QSignalSpy saveAs(copy, &Quick::DocumentHost::saveAsDialogRequested);
        copy->actions()->trigger(QString::fromLatin1(ActionId::kFileSave)); QCOMPARE(saveAs.count(), 1);
        const auto saved = directory.filePath(QStringLiteral("my-estimate.xlsx"));
        copy->saveAsPathChosen(QUrl::fromLocalFile(saved), QStringLiteral("Excel Workbook (*.xlsx)"));
        QCOMPARE(doc->canonicalPath(), QFileInfo(saved).canonicalFilePath()); QVERIFY(!doc->isDirty());
        QCOMPARE(bytes(source), original); QQO_VERIFY_XLSX_SCHEMA(saved);
    }
    void ordinaryOpenCreatesCopiesAndDoesNotReuseAnAsyncLoad()
    {
        QTemporaryDir directory; QString error;
        const auto ordinary = directory.filePath(QStringLiteral("ordinary.xlsx")), source = directory.filePath(QStringLiteral("source.xltx"));
        auto book = sample(); book.setCellInput(0, {0, 0}, QStringLiteral("7"));
        QVERIFY2(Calc::IO::writeXlsxFile(book, ordinary, &error), qPrintable(error));
        QVERIFY2(Calc::IO::writeXlsxFile(sample(), source, &error), qPrintable(error));
        Windows windows; auto *busy = windows.fresh(); QVERIFY(busy);
        QVERIFY(windows.app.openPaths({ordinary}, &error, busy)); QVERIFY(busy->isLoading());
        QVERIFY(!busy->isPristineUntitled());
        QVERIFY2(windows.app.openPaths({source, source}, &error, busy), qPrintable(error));
        QCOMPARE(windows.app.windowCount(), 3);
        QTRY_VERIFY(!busy->isLoading()); QCOMPARE(busy->spreadsheetDocument()->workbook()->cellValue(0, 0, 0), Calc::Value(7.0));
        for (auto *host : windows.app.hosts()) if (host != busy) {
            QVERIFY(host->document()->canonicalPath().isEmpty()); QVERIFY(host->isDirty());
            auto *calc = qobject_cast<CalcHost *>(host); QVERIFY(calc);
            QCOMPARE(calc->spreadsheetDocument()->workbook()->cellValue(0, 0, 0), Calc::Value(21.0));
        }
    }
    void failedTemplateLeavesOriginAndReportsTheError()
    {
        QTemporaryDir directory; const auto source = directory.filePath(QStringLiteral("broken.xltx"));
        { QFile file(source); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("not a workbook"); }
        Windows windows; auto *origin = windows.fresh(); QVERIFY(origin);
        origin->spreadsheetDocument()->applyInput({0, 0}, QStringLiteral("Keep this"));
        QSignalSpy failures(origin, &Quick::DocumentHost::messageRequested);
        QVERIFY(origin->templates()->open(QUrl::fromLocalFile(source)).isEmpty());
        QCOMPARE(failures.count(), 1); QVERIFY(!failures.first().at(1).toString().isEmpty());
        QTRY_COMPARE(windows.app.windowCount(), 1);
        QCOMPARE(origin->spreadsheetDocument()->workbook()->cellValue(0, 0, 0), Calc::Value(QStringLiteral("Keep this")));
        QVERIFY(origin->isDirty());
    }
    void localDataSourcesAnchorWithoutFetchingAndOpaqueTargetsStay()
    {
        auto book = sample(); Calc::ExternalLink local; local.target = QStringLiteral("data/source.xlsx");
        local.sheetNames = {QStringLiteral("Data")}; local.caches = {{0, false, {{Calc::CellAddr{0, 0}.key(), Calc::Value(11.0)}}}};
        auto remote = local; remote.target = QStringLiteral("sftp://example.invalid/data.xlsx");
        auto startup = local; startup.targetType = QStringLiteral("http://schemas.microsoft.com/office/2006/relationships/xlExternalLinkPath/xlStartup");
        auto dde = local; dde.kind = Calc::ExternalLink::Kind::Dde;
        book.externalLinks = {local, remote, startup, dde};
        Calc::TextQuery query; query.id = 1; query.sourceFile = QStringLiteral("source.csv"); book.textQueries = {query};
        Calc::Hyperlink link; link.range = {{0, 0}, {0, 0}}; link.address = QStringLiteral("notes/readme.html"); book.sheetAt(0).setHyperlinks({link});
        QTemporaryDir directory; const auto path = directory.filePath(QStringLiteral("estimate.xltx"));
        CalcTemplates::anchorSources(book, path);
        QCOMPARE(CalcLinks::sourcePath(book.externalLinks.first(), {}), directory.filePath(QStringLiteral("data/source.xlsx")));
        QVERIFY(book.externalLinks.first().modified); QCOMPARE(book.externalLinks.first().caches, local.caches);
        QCOMPARE(book.externalLinks.at(1), remote); QCOMPARE(book.externalLinks.at(2), startup); QCOMPARE(book.externalLinks.at(3), dde);
        QCOMPARE(book.textQueries.first().sourceFile, directory.filePath(QStringLiteral("source.csv")));
        QCOMPARE(book.sheetAt(0).hyperlinks().first(), link);
    }
    void exportingTemplateKeepsCurrentPathHistoryAndSourceReferences()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        QTemporaryDir directory; const auto current = directory.filePath(QStringLiteral("current.xlsx")); QString error;
        scene.doc->applyInput({0, 0}, QStringLiteral("12")); QVERIFY2(scene.doc->save(current, &error), qPrintable(error));
        scene.doc->applyInput({1, 0}, QStringLiteral("=A1+1"));
        Calc::ExternalLink link; link.target = QStringLiteral("data.xlsx"); link.sheetNames = {QStringLiteral("Data")};
        scene.doc->workbook()->externalLinks = {link};
        const auto beforeFile = bytes(current); const int undo = scene.doc->undoStack()->index();
        const auto source = directory.filePath(QStringLiteral("sub/estimate.xltx")); QVERIFY(QDir().mkpath(QFileInfo(source).absolutePath()));
        const auto result = scene.host.templates()->save(QUrl::fromLocalFile(source)); QVERIFY2(result.isEmpty(), qPrintable(result));
        QCOMPARE(scene.doc->canonicalPath(), QFileInfo(current).canonicalFilePath()); QVERIFY(scene.doc->isDirty());
        QCOMPARE(scene.doc->undoStack()->index(), undo); QCOMPARE(scene.doc->workbook()->externalLinks.first(), link); QCOMPARE(bytes(current), beforeFile);
        QQO_VERIFY_XLSX_SCHEMA(source);
        Calc::Workbook opened; QVERIFY2(Calc::IO::readXlsxFile(source, &opened, &error), qPrintable(error));
        QCOMPARE(CalcLinks::sourcePath(opened.externalLinks.first(), source), directory.filePath(QStringLiteral("data.xlsx")));
        QCOMPARE(opened.cellValue(0, 1, 0), Calc::Value(13.0));
    }
    void exportFlushesCellAndNativeShapeDrafts()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window)); QTemporaryDir directory;
        scene.grid->setCursorCell(2, 2); scene.grid->startEditor();
        auto *cellEditor = scene.item(QStringLiteral("cellEditor")); QVERIFY(cellEditor);
        cellEditor->setProperty("text", QStringLiteral("Pending cell"));
        const auto path = directory.filePath(QStringLiteral("draft.xltx"));
        auto result = scene.host.templates()->save(QUrl::fromLocalFile(path)); QVERIFY2(result.isEmpty(), qPrintable(result));
        QVERIFY(!scene.grid->isEditing()); QCOMPARE(scene.doc->workbook()->cellValue(0, 2, 2), Calc::Value(QStringLiteral("Pending cell")));
        auto *shapes = scene.host.shapeTools(); QVERIFY(shapes->insert(QStringLiteral("rect"), true).isEmpty());
        QVERIFY(shapes->beginText());
        auto *editor = scene.item(QStringLiteral("calcShapeTextEditor")); QVERIFY(editor);
        editor->setProperty("text", QStringLiteral("Pending shape"));
        QVERIFY(shapes->textEditing());
        result = scene.host.templates()->save(QUrl::fromLocalFile(path)); QVERIFY2(result.isEmpty(), qPrintable(result));
        QVERIFY(!shapes->textEditing());
        Calc::Workbook opened; QString error; QVERIFY2(Calc::IO::readXlsxFile(path, &opened, &error), qPrintable(error));
        QCOMPARE(opened.cellValue(0, 2, 2), Calc::Value(QStringLiteral("Pending cell")));
        QCOMPARE(Drawing::Doc(opened.shapes.first().part).plainText(), QStringLiteral("Pending shape"));
        QQO_VERIFY_XLSX_SCHEMA(path);
        // A refused commit aborts output before creating a file.
        const auto refusal = QObject::connect(&scene.host, &CalcHost::flushEditorsRequested, scene.doc,
            [doc = scene.doc] { emit doc->editRefused(QStringLiteral("Test edit refusal")); });
        const auto refused = directory.filePath(QStringLiteral("refused.xltx"));
        QVERIFY(!scene.host.templates()->save(QUrl::fromLocalFile(refused)).isEmpty()); QVERIFY(!QFile::exists(refused));
        QObject::disconnect(refusal);
    }
    void refusedEntryKeepsDraftAndPreventsAllOutput()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        scene.grid->setCursorCell(0, 0);
        scene.host.setValidationRule({{QStringLiteral("kind"), 0}, {QStringLiteral("min"), 1.0}, {QStringLiteral("max"), 10.0}});
        scene.grid->startEditor(); auto *editor = scene.item(QStringLiteral("cellEditor")); QVERIFY(editor);
        editor->setProperty("text", QStringLiteral("42"));
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("refused.xltx"));
        QVERIFY(!scene.host.templates()->save(QUrl::fromLocalFile(path)).isEmpty()); QVERIFY(!QFile::exists(path));
        QVERIFY(scene.grid->isEditing()); QCOMPARE(editor->property("text").toString(), QStringLiteral("42"));
        QVERIFY(scene.host.createPrintJob() == nullptr); QVERIFY(scene.grid->isEditing());
        QVERIFY(scene.doc->inputTextAt({0, 0}).isEmpty());
        editor->setProperty("text", QStringLiteral("7"));
        const auto pdf = dir.filePath(QStringLiteral("accepted.pdf")); QVERIFY(scene.host.exportPdf(pdf));
        QVERIFY(QFileInfo(pdf).size() > 0); QVERIFY(!scene.grid->isEditing());
        QCOMPARE(scene.doc->inputTextAt({0, 0}), QStringLiteral("7"));
    }
    void macroTemplateCopyPreservesProjectWithoutEnablingIt()
    {
        auto book = sample(); book.source.codeName = QStringLiteral("ThisWorkbook");
        auto sheetSource = book.sheetAt(0).source(); sheetSource.codeName = QStringLiteral("Sheet1"); book.sheetAt(0).setSource(sheetSource);
        book.vba.state = Calc::WorkbookVba::State::Editable; book.vba.edited = true;
        book.vba.modules = {
            {QStringLiteral("ThisWorkbook"), Calc::VbaModuleSource::Kind::Document,
             QStringLiteral("Attribute VB_Name = \"ThisWorkbook\"\nPrivate Sub Workbook_Open()\nRange(\"A1\").Value = 999\nEnd Sub\n")},
            {QStringLiteral("Sheet1"), Calc::VbaModuleSource::Kind::Document, QStringLiteral("Attribute VB_Name = \"Sheet1\"\n")}};
        QTemporaryDir directory; const auto source = directory.filePath(QStringLiteral("macro.xltm")); QString error;
        QVERIFY2(Calc::IO::writeXlsxFile(book, source, &error), qPrintable(error));
        Windows windows; auto *copy = qobject_cast<CalcHost *>(windows.app.newTemplateWindow(source, &error)); QVERIFY2(copy, qPrintable(error));
        QVERIFY(copy->templates()->hasMacros()); QVERIFY(!copy->macros()->enabled());
        QCOMPARE(copy->spreadsheetDocument()->workbook()->cellValue(0, 0, 0), Calc::Value(21.0));
        const auto macroFree = directory.filePath(QStringLiteral("lost.xltx"));
        QVERIFY(!copy->templates()->save(QUrl::fromLocalFile(macroFree)).isEmpty()); QVERIFY(!QFile::exists(macroFree));
        const auto saved = directory.filePath(QStringLiteral("copy.xltm"));
        const auto result = copy->templates()->save(QUrl::fromLocalFile(saved)); QVERIFY2(result.isEmpty(), qPrintable(result));
        QQO_VERIFY_XLSX_SCHEMA(saved);
        const auto before = Ooxml::Package::load(source), after = Ooxml::Package::load(saved); QVERIFY(before && after);
        QCOMPARE(after->data(QStringLiteral("xl/vbaProject.bin")), before->data(QStringLiteral("xl/vbaProject.bin")));
        QVERIFY(copy->spreadsheetDocument()->canonicalPath().isEmpty()); QVERIFY(copy->isDirty());
    }
    void textStartersStillCreateIndependentWorkbooks()
    {
        QTemporaryDir directory; const auto path = directory.filePath(QStringLiteral("starter.csv"));
        const QByteArray text("Name,Amount\nExample,21\nDouble,=B2*2\n");
        { QFile file(path); QVERIFY(file.open(QIODevice::WriteOnly)); QCOMPARE(file.write(text), text.size()); }
        Windows windows; auto *origin = windows.fresh(); QVERIFY(origin);
        QVERIFY(origin->templates()->open(QUrl::fromLocalFile(path)).isEmpty());
        QCOMPARE(windows.app.windowCount(), 2);
        auto *copy = qobject_cast<CalcHost *>(windows.app.hosts().last()); QVERIFY(copy && copy != origin);
        QVERIFY(copy->document()->canonicalPath().isEmpty()); QVERIFY(copy->isDirty());
        QCOMPARE(copy->spreadsheetDocument()->workbook()->cellValue(0, 2, 1), Calc::Value(42.0));
        QCOMPARE(bytes(path), text); QVERIFY(origin->isPristineUntitled());
    }
    void collidingTemplateNamesKeepDistinctStableCommands()
    {
        const auto folder = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/qindaoffice/templates/QindaCalc");
        QVERIFY(QDir().mkpath(folder));
        const QStringList paths{folder + QStringLiteral("/Native-Estimate.xltx"), folder + QStringLiteral("/Native_Estimate.xltx")};
        QString error;
        for (const auto &path : paths) QVERIFY2(Calc::IO::writeXlsxFile(sample(), path, &error), qPrintable(error));
        CalcHost first, second;
        const auto ids = first.templateActionIds().filter(QStringLiteral("calcTemplate_Native_Estimate"));
        QCOMPARE(ids.size(), 2); QVERIFY(ids.first() != ids.last());
        QCOMPARE(ids, second.templateActionIds().filter(QStringLiteral("calcTemplate_Native_Estimate")));
        QSignalSpy requested(&first, &Quick::DocumentHost::newTemplateWindowRequested);
        for (const auto &id : ids) first.actions()->trigger(id);
        QCOMPARE(requested.size(), 2);
        QStringList reached;
        for (const auto &arguments : requested) reached.append(arguments.first().toString());
        reached.sort(); auto expected = paths; expected.sort(); QCOMPARE(reached, expected);
        for (const auto &path : paths) QVERIFY(QFile::remove(path));
    }
    void galleryAndFileRibbonAtBothWidths()
    {
        const auto folder = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/qindaoffice/templates/QindaCalc");
        QVERIFY(QDir().mkpath(folder)); const auto path = folder + QStringLiteral("/Estimate.xltx"); QString error;
        QVERIFY2(Calc::IO::writeXlsxFile(sample(), path, &error), qPrintable(error));
        for (int width : {1280, 520}) {
            Scene scene(QSize(width, 900)); QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(QTest::qWaitForWindowExposed(scene.window));
            auto *ribbon = scene.item(QStringLiteral("officeRibbon")); QVERIFY(ribbon); ribbon->setProperty("currentTabId", QStringLiteral("file"));
            grab(scene, QStringLiteral("M113_templates_file_%1").arg(width));
            trigger(scene, ActionId::kCalcNewFromTemplate); QVERIFY(dialogOpened(scene, "templateGalleryDialog"));
            grab(scene, QStringLiteral("M113_templates_gallery_%1").arg(width));
            QSignalSpy requested(&scene.host, &Quick::DocumentHost::newTemplateWindowRequested);
            QVERIFY(answer(scene, "templateGalleryDialog", true)); QCOMPARE(requested.count(), 1);
            QCOMPARE(requested.first().first().toString(), path);
            QVERIFY(scene.host.templateActionIds().contains(QStringLiteral("calcTemplate_Estimate")));
            QVERIFY(scene.host.isPristineUntitled());
        }
        QVERIFY(QFile::remove(path));
    }
};
CALC_TEST_MAIN(CalcTemplatesUiTest)
#include "tst_calc_templates_ui.moc"
