// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "qindacalc/src/calc_recovery.h"
#include "qindacalc/src/calc_undo.h"
#include "qindacalc/src/calc_workbook_tools.h"
#include "qindacalc/src/calc_macros.h"
#include "xlsx_bridge.h"
#include "xlsx_theme.h"
#include "calc_io/calc_io_schema.h"
#include <QPainter>
#include <QFontDatabase>
#include <QSignalBlocker>
#include <QUndoStack>
#include <poppler-qt6.h>
using namespace CalcTest;
using namespace CalcTest::M78;
using namespace QindaOffice::Apps::QindaCalc;
namespace Calc = QindaOffice::Calc;
namespace {
QImage render(SpreadsheetItem *grid)
{
    QImage image(qCeil(grid->width()), qCeil(grid->height()), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent); QPainter painter(&image); static_cast<QQuickPaintedItem *>(grid)->paint(&painter); return image;
}
QImage page(const QString &path)
{
    const auto document = Poppler::Document::load(path);
    return document && document->numPages() ? document->page(0)->renderToImage() : QImage();
}
QString setBackground(Scene &scene, const QString &path)
{
    auto *tools = scene.host.workbookTools();
    // Suppress only the native file picker; the command still captures the
    // worksheet identity exactly as a user's menu activation does.
    { const QSignalBlocker blocked(tools); trigger(scene, ActionId::kCalcBackground); }
    return tools->chooseBackground(QUrl::fromLocalFile(path));
}
}
class CalcWorkbookUiTest : public QObject {
    Q_OBJECT
private slots:
    void init() { QTest::failOnWarning(QRegularExpression(QStringLiteral(".*(DocumentThemeDialog|WorkbookPropertiesDialog|CalcWorkbookDialogs).*(TypeError|ReferenceError).*"))); }
    void propertiesDialogStagesOneUndoStepAndSaves()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        trigger(scene, ActionId::kCalcProperties); QVERIFY(dialogOpened(scene, "workbookPropertiesDialog"));
        QVERIFY(setText(scene, "workbookProperty_title", QStringLiteral("Cancelled")));
        QVERIFY(QMetaObject::invokeMethod(scene.item(QStringLiteral("workbookProperty_title")), "textEdited"));
        QVERIFY(answer(scene, "workbookPropertiesDialog", false)); QVERIFY(scene.doc->workbook()->source.title.isEmpty());
        trigger(scene, ActionId::kCalcProperties); QVERIFY(dialogOpened(scene, "workbookPropertiesDialog"));
        const int steps = scene.doc->undoStack()->count();
        QVERIFY(setText(scene, "workbookProperty_title", QStringLiteral("Forecast")));
        QVERIFY(QMetaObject::invokeMethod(scene.item(QStringLiteral("workbookProperty_title")), "textEdited"));
        QVERIFY(answer(scene, "workbookPropertiesDialog", true));
        QCOMPARE(scene.doc->workbook()->source.title, QStringLiteral("Forecast")); QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        scene.doc->undoStack()->undo(); QVERIFY(scene.doc->workbook()->source.title.isEmpty()); scene.doc->undoStack()->redo();
        QTemporaryDir directory; const auto path = directory.filePath(QStringLiteral("properties.xlsx")); QString error;
        QVERIFY2(Calc::IO::writeXlsxFile(*scene.doc->workbook(), path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Calc::Workbook opened; QVERIFY2(Calc::IO::readXlsxFile(path, &opened, &error), qPrintable(error));
        QCOMPARE(opened.source.title, QStringLiteral("Forecast"));
        WorkbookSnapshot recovered; QVERIFY2(snapshotFromJson(snapshotToJson(takeSnapshot(*scene.doc->workbook(), 0)), &recovered, &error), qPrintable(error));
        QCOMPARE(recovered.source.title, QStringLiteral("Forecast"));
    }
    void explicitFontChoicesBreakThemeLinksEvenWhenTheNameMatches()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(scene.host.workbookTools()->useOfficeTheme().isEmpty());
        const auto family = scene.host.workbookTools()->themeState().value(QStringLiteral("minor")).toString();
        auto &book = *scene.doc->workbook();
        Calc::CellStyle themed; themed.fontFamily = family; themed.fontTraits.scheme = QStringLiteral("minor");
        const int style = book.addStyle(themed);
        for (int col = 0; col < 4; ++col) { book.setCellValue(0, {0, col}, QStringLiteral("Sample")); book.sheetAt(0).setStyleIdAt({0, col}, style); }
        scene.grid->setCursorCell(0, 0); scene.host.applyFontFamily(family);
        scene.grid->setCursorCell(0, 1); QVERIFY(scene.host.formatCells()->apply({{QStringLiteral("fontFamily"), family}}).isEmpty());
        QVERIFY(scene.doc->editWorkbook(QStringLiteral("Install font fixture"), [&](Calc::Workbook &value, qint32 *) {
            value.vba.state = Calc::WorkbookVba::State::Editable; value.vba.edited = true;
            value.vba.modules = {{QStringLiteral("Module1"), Calc::VbaModuleSource::Kind::Standard,
                QStringLiteral("Sub ChooseFace()\nRange(\"D1\").Font.Name = \"%1\"\nEnd Sub\n").arg(family)}};
            return QString();
        }, false));
        scene.host.macros()->enableContent(false);
        QVERIFY(scene.host.macros()->runMacro(QStringLiteral("ChooseFace")).isEmpty());
        const auto nextFace = family + QStringLiteral(" Alternate");
        QVERIFY(scene.host.workbookTools()->applyTheme({{QStringLiteral("minor"), nextFace}}).isEmpty());
        for (int col : {0, 1, 3}) {
            const auto *format = book.style(book.sheetAt(0).styleIdAt({0, col})); QVERIFY(format);
            QCOMPARE(format->fontFamily, family); QVERIFY(format->fontTraits.scheme.isEmpty());
        }
        const auto *linked = book.style(book.sheetAt(0).styleIdAt({0, 2})); QVERIFY(linked);
        QCOMPARE(linked->fontFamily, nextFace); QCOMPARE(linked->fontTraits.scheme, QStringLiteral("minor"));
        QTemporaryDir directory; const auto path = directory.filePath(QStringLiteral("explicit-fonts.xlsm")); QString error;
        QVERIFY2(Calc::IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Calc::Workbook reopened; QVERIFY2(Calc::IO::readXlsxFile(path, &reopened, &error), qPrintable(error));
        for (int col : {0, 1, 3}) {
            const auto *format = reopened.style(reopened.sheetAt(0).styleIdAt({0, col})); QVERIFY(format);
            QCOMPARE(format->fontFamily, family); QVERIFY(format->fontTraits.scheme.isEmpty());
        }
    }
    void themeChangesDocumentFontUndoAndRecovery()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        const auto configured = scene.grid->configuredCellFont();
        const auto source = scene.doc->workbook()->source;
        const QString family = QFontDatabase::families().last();
        auto *tools = scene.host.workbookTools();
        const auto error = tools->applyTheme({{QStringLiteral("name"), QStringLiteral("Editorial")},
            {QStringLiteral("minor"), family}, {QStringLiteral("colors"), QVariantMap{{QStringLiteral("accent1"), QStringLiteral("#23a456")}}}});
        QVERIFY2(error.isEmpty(), qPrintable(error)); QCOMPARE(scene.grid->cellFont().family(), family);
        QCOMPARE(scene.grid->configuredCellFont(), configured); QVERIFY(!scene.doc->workbook()->source.themeResources.isEmpty());
        const auto changed = scene.doc->workbook()->source;
        scene.doc->undoStack()->undo(); QCOMPARE(scene.doc->workbook()->source, source);
        scene.doc->undoStack()->redo(); QCOMPARE(scene.doc->workbook()->source, changed);
        WorkbookSnapshot recovered; QString problem;
        QVERIFY2(snapshotFromJson(snapshotToJson(takeSnapshot(*scene.doc->workbook(), 0)), &recovered, &problem), qPrintable(problem));
        QCOMPARE(recovered.source.themeResources, changed.themeResources);
        QCOMPARE(recovered.source.themeXml, changed.themeXml);
        QTemporaryDir directory; const auto path = directory.filePath(QStringLiteral("editorial.thmx"));
        QVERIFY(tools->exportTheme(QUrl::fromLocalFile(path)).isEmpty());
        QVERIFY(tools->useOfficeTheme().isEmpty()); QVERIFY(tools->importTheme(QUrl::fromLocalFile(path)).isEmpty());
        QCOMPARE(tools->themeName(), QStringLiteral("Editorial")); QCOMPARE(scene.grid->cellFont().family(), family);
        QVERIFY(tools->useOfficeEffects().isEmpty());
        QCOMPARE(tools->themeName(), QStringLiteral("Editorial")); QCOMPARE(scene.grid->cellFont().family(), family);
    }
    void backgroundsTileSaveUndoAndNeverPrint()
    {
        Scene scene(QSize(1280, 900)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window)); type(scene, 2, 2, QStringLiteral("Printed data"));
        QTemporaryDir directory; const auto originalPdf = directory.filePath(QStringLiteral("plain.pdf"));
        QVERIFY(scene.host.exportPdf(originalPdf)); const auto paper = page(originalPdf); QVERIFY(!paper.isNull());
        QImage texture(7, 5, QImage::Format_RGB32); texture.fill(QColor(QStringLiteral("#15b74c")));
        const auto image = directory.filePath(QStringLiteral("background.png")); QVERIFY(texture.save(image));
        const auto error = setBackground(scene, image); QVERIFY2(error.isEmpty(), qPrintable(error));
        const auto expected = scene.doc->workbook()->sheetAt(0).background(); QVERIFY(!expected.data.isEmpty());
        const auto box = scene.grid->rangeItemRect(5, 4, 5, 4);
        QCOMPARE(render(scene.grid).pixelColor(box.center().toPoint()), QColor(QStringLiteral("#15b74c")));
        const auto backgroundPdf = directory.filePath(QStringLiteral("background.pdf")); QVERIFY(scene.host.exportPdf(backgroundPdf));
        QCOMPARE(page(backgroundPdf), paper);
        scene.doc->undoStack()->undo(); QVERIFY(scene.doc->workbook()->sheetAt(0).background().data.isEmpty());
        scene.doc->undoStack()->redo(); QCOMPARE(scene.doc->workbook()->sheetAt(0).background(), expected);
        WorkbookSnapshot recovered; QString problem;
        QVERIFY2(snapshotFromJson(snapshotToJson(takeSnapshot(*scene.doc->workbook(), 0)), &recovered, &problem), qPrintable(problem));
        QCOMPARE(recovered.sheets.first().background, expected);
        QVERIFY(scene.host.workbookTools()->removeBackground().isEmpty());
        QVERIFY(scene.doc->workbook()->sheetAt(0).background().data.isEmpty());
        scene.doc->undoStack()->undo(); QCOMPARE(scene.doc->workbook()->sheetAt(0).background(), expected);
    }
    void backgroundChooserPinsSheetAndHonorsObjectProtection()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        scene.doc->workbook()->addSheet(QStringLiteral("Second"));
        auto *tools = scene.host.workbookTools();
        { const QSignalBlocker blocked(tools); trigger(scene, ActionId::kCalcBackground); }
        scene.host.setActiveSheet(1);
        QTemporaryDir directory; const auto path = directory.filePath(QStringLiteral("background.png"));
        QImage image(2, 2, QImage::Format_RGB32); image.fill(Qt::green); QVERIFY(image.save(path));
        const auto result = tools->chooseBackground(QUrl::fromLocalFile(path)); QVERIFY2(result.isEmpty(), qPrintable(result));
        QVERIFY(!scene.doc->workbook()->sheetAt(0).background().data.isEmpty());
        QVERIFY(scene.doc->workbook()->sheetAt(1).background().data.isEmpty());
        scene.host.setActiveSheet(0);
        auto protection = scene.doc->workbook()->sheetAt(0).protection(); protection.objects = true;
        scene.doc->workbook()->sheetAt(0).setProtection(protection);
        const int steps = scene.doc->undoStack()->count();
        QVERIFY(!tools->removeBackground().isEmpty());
        QVERIFY(!tools->chooseBackground(QUrl::fromLocalFile(path)).isEmpty());
        QCOMPARE(scene.doc->undoStack()->count(), steps);
        QVERIFY(!scene.doc->workbook()->sheetAt(0).background().data.isEmpty());
    }
    void unreadableImportedBackgroundReportsAndRetainsOriginalBytes()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        const Calc::SheetBackground bad{QByteArrayLiteral("unreadable original image"), QStringLiteral("image/png"), QStringLiteral("png"), true};
        scene.doc->workbook()->sheetAt(0).setBackground(bad);
        QSignalSpy errors(scene.grid, &SpreadsheetItem::backgroundDecodeFailed);
        static_cast<void>(render(scene.grid));
        QCOMPARE(errors.count(), 1); QVERIFY(scene.host.statusMessage().contains(QStringLiteral("preserved")));
        static_cast<void>(render(scene.grid)); QCOMPARE(errors.count(), 1);
        QCOMPARE(scene.doc->workbook()->sheetAt(0).background(), bad);
    }
    void displayGeometryPreservesEditorDraft()
    {
        Scene scene(QSize(1280, 900)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window)); scene.grid->forceActiveFocus();
        QTest::keyClick(scene.window, Qt::Key_F2); QTRY_VERIFY(scene.grid->isEditing());
        QVERIFY(setText(scene, "cellEditor", QStringLiteral("Unsaved draft")));
        const auto old = scene.grid->editorRect(); trigger(scene, ActionId::kCalcViewHeadings);
        QCOMPARE(text(scene, "cellEditor"), QStringLiteral("Unsaved draft")); QVERIFY(scene.grid->editorRect() != old);
        scene.grid->setZoom(1.6); QCOMPARE(text(scene, "cellEditor"), QStringLiteral("Unsaved draft"));
        scene.grid->setSplitX(scene.grid->viewportWidth() / 2); QCOMPARE(text(scene, "cellEditor"), QStringLiteral("Unsaved draft"));
        scene.grid->cancelEditor(); QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 0, 0)));
    }
    void missingCurrentFontRemainsHonestInRibbon()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        const auto family = QStringLiteral("QindaCalc unavailable font fixture");
        QVERIFY(!QFontDatabase::families().contains(family));
        scene.host.applyFontFamily(family);
        auto *combo = scene.item(QStringLiteral("cellFontFamilyCombo")); QVERIFY(combo);
        QTRY_COMPARE(combo->property("currentText").toString(), family);
        QCOMPARE(scene.host.cellFontFamily(), family);
        scene.doc->undoStack()->undo();
        QTRY_COMPARE(combo->property("currentText").toString(), scene.host.cellFontFamily());
    }
    void dialogsAndLayoutRibbonAtBothWidths()
    {
        for (int width : {1280, 520}) {
            Scene scene(QSize(width, 1100)); QVERIFY2(scene.ready(), qPrintable(scene.error));
            QVERIFY(QTest::qWaitForWindowExposed(scene.window));
            auto *ribbon = scene.item(QStringLiteral("officeRibbon")); QVERIFY(ribbon);
            QVERIFY(ribbon->setProperty("currentTabId", QStringLiteral("file")));
            grab(scene, QStringLiteral("M113_file_%1").arg(width));
            QVERIFY(ribbon->setProperty("currentTabId", QStringLiteral("pageLayout")));
            grab(scene, QStringLiteral("M113_layout_%1").arg(width));
            trigger(scene, ActionId::kCalcProperties); QVERIFY(dialogOpened(scene, "workbookPropertiesDialog"));
            grab(scene, QStringLiteral("M113_properties_%1").arg(width)); QVERIFY(answer(scene, "workbookPropertiesDialog", false));
            trigger(scene, ActionId::kCalcThemeColors); QVERIFY(dialogOpened(scene, "documentThemeDialog"));
            grab(scene, QStringLiteral("M113_theme_colors_%1").arg(width)); QVERIFY(answer(scene, "documentThemeDialog", false));
            trigger(scene, ActionId::kCalcThemeFonts); QVERIFY(dialogOpened(scene, "documentThemeDialog"));
            grab(scene, QStringLiteral("M113_theme_fonts_%1").arg(width)); QVERIFY(answer(scene, "documentThemeDialog", false));
        }
    }
};
CALC_TEST_MAIN(CalcWorkbookUiTest)
#include "tst_calc_workbook_ui.moc"
