// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "qindacalc/src/calc_options.h"
#include "qindacalc/src/calc_recovery.h"
#include "qindacalc/src/calc_undo.h"
#include "custom_view.h"
#include "xlsx_bridge.h"
#include "calc_io/calc_io_schema.h"
#include <QPainter>
#include <QRegularExpression>
#include <QUndoStack>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
using namespace QindaOffice::Apps::QindaCalc;
namespace {
QImage render(SpreadsheetItem *grid)
{
    QImage image(qCeil(grid->width()), qCeil(grid->height()), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent); QPainter painter(&image); static_cast<QQuickPaintedItem *>(grid)->paint(&painter); return image;
}
int ink(const QImage &image, const QRectF &box)
{
    int count = 0;
    for (int y = qCeil(box.top()) + 3; y < qFloor(box.bottom()) - 3; ++y)
        for (int x = qCeil(box.left()) + 3; x < qFloor(box.right()) - 3; ++x)
            if (image.rect().contains(x, y) && image.pixelColor(x, y).lightness() < 150) ++count;
    return count;
}
}
class CalcDisplayUiTest : public QObject {
    Q_OBJECT
private slots:
    void init()
    {
        CalcOptions::instance().setFormulaBar(true);
        CalcOptions::instance().setStatistics({QStringLiteral("average"), QStringLiteral("count"), QStringLiteral("sum")});
    }
    void worksheetTogglesPaintHitTestAndUndo()
    {
        Scene scene(QSize(1280, 900)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 2, 2, QStringLiteral("0")); scene.grid->setCursorCell(0, 0);
        const QRectF box = scene.grid->rangeItemRect(2, 2, 2, 2);
        QVERIFY(ink(render(scene.grid), box) > 0);
        trigger(scene, ActionId::kCalcViewZeros);
        QVERIFY(!scene.doc->workbook()->sheetAt(0).display().zeros);
        QCOMPARE(ink(render(scene.grid), box), 0);
        QCOMPARE(cell(scene, 0, 2, 2), Calc::Value(0.0));
        scene.doc->undoStack()->undo(); QVERIFY(ink(render(scene.grid), box) > 0);
        const QImage withLines = render(scene.grid);
        trigger(scene, ActionId::kCalcViewGridlines);
        const QImage withoutLines = render(scene.grid);
        QVERIFY(withLines != withoutLines);
        QVERIFY(!scene.doc->workbook()->sheetAt(0).pageSetup().gridLines); // printing is independent
        trigger(scene, ActionId::kCalcViewHeadings);
        QCOMPARE(scene.grid->headerWidth(), 0.0); QCOMPARE(scene.grid->headerHeight(), 0.0);
        const QPoint click = scene.grid->mapToScene(scene.grid->rangeItemRect(4, 3, 4, 3).center()).toPoint();
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, click);
        QCOMPARE(scene.grid->cursorCell(), (Calc::CellAddr{4, 3}));
        scene.doc->undoStack()->undo(); QVERIFY(scene.grid->headerWidth() > 0);
    }
    void displaySurvivesXlsxRecoveryAndCustomViews()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        for (const char *id : {ActionId::kCalcViewGridlines, ActionId::kCalcViewHeadings, ActionId::kCalcViewZeros}) trigger(scene, id);
        auto &book = *scene.doc->workbook();
        const auto expected = book.sheetAt(0).display();
        QVERIFY(!expected.gridLines && !expected.headings && !expected.zeros);
        const QString view = Calc::addCustomView(book, QStringLiteral("Clean"), false, false, 0, {});
        book.sheetAt(0).setDisplay({}); QVERIFY(Calc::showCustomView(book, view, nullptr));
        QCOMPARE(book.sheetAt(0).display(), expected);
        WorkbookSnapshot recovered; QString error;
        QVERIFY2(snapshotFromJson(snapshotToJson(takeSnapshot(book, 0)), &recovered, &error), qPrintable(error));
        QCOMPARE(recovered.sheets.first().display, expected);
        QTemporaryDir dir; const QString path = dir.filePath(QStringLiteral("views.xlsx"));
        QVERIFY2(Calc::IO::writeXlsxFile(book, path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        Calc::Workbook opened; QVERIFY2(Calc::IO::readXlsxFile(path, &opened, &error), qPrintable(error));
        QCOMPARE(opened.sheetAt(0).display(), expected);
        opened.sheetAt(0).setDisplay({}); QVERIFY(Calc::showCustomView(opened, view, nullptr));
        QCOMPARE(opened.sheetAt(0).display(), expected);
    }
    void pageLayoutEditsAcrossPagesAndKeepsIndependentZooms()
    {
        Scene scene(QSize(1280, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("First")); type(scene, 99, 9, QStringLiteral("Last"));
        scene.grid->setCursorCell(0, 0); scene.grid->setZoom(1.25); const int steps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcViewPageLayout); QVERIFY(scene.grid->pageLayout());
        QCOMPARE(scene.grid->zoom(), 1.0); QCOMPARE(scene.doc->undoStack()->count(), steps);
        QVERIFY(scene.item(QStringLiteral("pageHorizontalRuler"))->isVisible());
        const auto a1 = scene.grid->rangeItemRect(0, 0, 0, 0);
        QVERIFY(a1.x() > scene.grid->headerWidth()); QVERIFY(a1.y() > scene.grid->headerHeight());
        // An offscreen endpoint must include intervening paper margins, not
        // extrapolate a continuous grid from the first visible page.
        QVERIFY(scene.grid->rangeItemRect(0, 0, 99, 2).height() > 2200);
        scene.grid->setSelectionAreas({{{0, 0}, {99, 2}}}); trigger(scene, ActionId::kCalcZoomSelection);
        const auto fitted = scene.grid->rangeItemRect(0, 0, 99, 2);
        QVERIFY(fitted.width() <= scene.grid->viewportWidth() + 1); QVERIFY(fitted.height() <= scene.grid->viewportHeight() + 1);
        scene.grid->setZoom(1);
        scene.grid->setCursorCell(50, 2);
        const auto box = scene.grid->rangeItemRect(50, 2, 50, 2);
        const auto click = scene.grid->mapToScene(box.center()).toPoint();
        QTest::mouseDClick(scene.window, Qt::LeftButton, Qt::NoModifier, click);
        QCOMPARE(scene.grid->cursorCell(), (Calc::CellAddr{50, 2})); QVERIFY(scene.grid->isEditing());
        auto *editor = scene.item(QStringLiteral("cellEditor")); QVERIFY(editor); editor->setProperty("text", QStringLiteral("Edited on page two"));
        QVERIFY(scene.host.prepareDocumentOutput());
        QCOMPARE(cell(scene, 0, 50, 2), Calc::Value(QStringLiteral("Edited on page two")));
        scene.grid->setZoom(0.75); trigger(scene, ActionId::kCalcViewNormal); QCOMPARE(scene.grid->zoom(), 1.25);
        QVERIFY(!scene.grid->pageLayout()); trigger(scene, ActionId::kCalcViewPageLayout); QCOMPARE(scene.grid->zoom(), 0.75);
        scene.doc->undoStack()->undo(); QVERIFY(scene.grid->pageLayout()); QCOMPARE(scene.grid->zoom(), 0.75);
        QVERIFY(Calc::isBlank(cell(scene, 0, 50, 2))); QVERIFY(scene.doc->isDirty());
        trigger(scene, ActionId::kCalcViewRuler); QVERIFY(!scene.item(QStringLiteral("pageHorizontalRuler"))->isVisible());
        const double margin = scene.doc->workbook()->sheetAt(0).pageSetup().marginLeft;
        scene.host.viewTools()->setPageMargin(QStringLiteral("left"), margin + 0.1);
        QCOMPARE(scene.doc->workbook()->sheetAt(0).pageSetup().marginLeft, margin + 0.1);
        scene.doc->undoStack()->undo(); QCOMPARE(scene.doc->workbook()->sheetAt(0).pageSetup().marginLeft, margin);
    }
    void pageLayoutRulersDoNotReenterVisibilityBindings_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("wide") << 1280;
        QTest::newRow("narrow") << 520;
    }
    void pageLayoutRulersDoNotReenterVisibilityBindings()
    {
        QFETCH(int, width);
        QTest::failOnWarning(QRegularExpression(QStringLiteral(".*Binding loop detected.*")));
        Scene scene(QSize(width, 900)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        auto *horizontal = scene.item(QStringLiteral("pageHorizontalRuler"));
        auto *vertical = scene.item(QStringLiteral("pageVerticalRuler"));
        QVERIFY(horizontal && vertical);
        const QPointF normalOffset(scene.grid->x(), scene.grid->y());
        for (int pass = 0; pass < 3; ++pass) {
            trigger(scene, ActionId::kCalcViewPageLayout);
            QTRY_VERIFY(horizontal->isVisible() && vertical->isVisible());
            QVERIFY(scene.grid->x() > normalOffset.x());
            QVERIFY(scene.grid->y() > normalOffset.y());
            scene.grid->setCursorCell(pass * 20, pass * 3);
            scene.grid->setZoom(0.6 + pass * 0.1);
            trigger(scene, ActionId::kCalcViewRuler);
            QTRY_VERIFY(!horizontal->isVisible() && !vertical->isVisible());
            QCOMPARE(QPointF(scene.grid->x(), scene.grid->y()), normalOffset);
            trigger(scene, ActionId::kCalcViewRuler);
            QTRY_VERIFY(horizontal->isVisible() && vertical->isVisible());
            trigger(scene, ActionId::kCalcViewNormal);
            QTRY_VERIFY(!horizontal->isVisible() && !vertical->isVisible());
            QCOMPARE(QPointF(scene.grid->x(), scene.grid->y()), normalOffset);
        }
    }
    void nativeWindowAndModeSettingsReopenAndRecover()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("Persisted")); trigger(scene, ActionId::kCalcViewPageLayout);
        scene.grid->setZoom(0.65); trigger(scene, ActionId::kCalcViewRuler); trigger(scene, ActionId::kCalcViewWhiteSpace);
        trigger(scene, ActionId::kCalcViewHorizontalScroll); trigger(scene, ActionId::kCalcViewVerticalScroll); trigger(scene, ActionId::kCalcViewSheetTabs);
        const auto &book = *scene.doc->workbook(); const auto expected = book.sheetAt(0).display();
        QVERIFY(!scene.host.viewTools()->horizontalScroll()); QVERIFY(!scene.host.viewTools()->verticalScroll()); QVERIFY(!scene.host.viewTools()->sheetTabs());
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("page-view.xlsx")); QString error;
        QVERIFY2(Calc::IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Calc::Workbook opened; QVERIFY2(Calc::IO::readXlsxFile(path, &opened, &error), qPrintable(error));
        QCOMPARE(opened.sheetAt(0).display(), expected); QCOMPARE(opened.source.view, book.source.view);
        WorkbookSnapshot recovered; QVERIFY2(snapshotFromJson(snapshotToJson(takeSnapshot(book, 0)), &recovered, &error), qPrintable(error));
        QCOMPARE(recovered.sheets.first().display, expected); QCOMPARE(recovered.source.view, book.source.view);
        const auto view = Calc::addCustomView(opened, QStringLiteral("Pages"), false, false, 0, {});
        opened.sheetAt(0).setDisplay({}); opened.source.view = {};
        QVERIFY(Calc::showCustomView(opened, view, nullptr));
        QCOMPARE(opened.sheetAt(0).display().mode, Calc::SheetViewMode::PageLayout);
        QVERIFY(!opened.sheetAt(0).display().ruler); QCOMPARE(opened.source.view, book.source.view);
        Scene reopened; QVERIFY2(reopened.ready(), qPrintable(reopened.error));
        QVERIFY(reopened.host.loadPath(path)); QTRY_VERIFY(!reopened.host.isLoading());
        QVERIFY(reopened.grid->pageLayout()); QCOMPARE(reopened.grid->zoom(), 0.65);
    }
    void pageLayoutCapturesBothWidths()
    {
        for (int width : {1280, 520}) {
            Scene scene(QSize(width, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(QTest::qWaitForWindowExposed(scene.window));
            type(scene, 0, 0, QStringLiteral("Quarterly forecast")); type(scene, 1, 0, QStringLiteral("Revenue")); type(scene, 1, 1, QStringLiteral("12500"));
            auto &sheet = scene.doc->workbook()->sheetAt(0); auto setup = sheet.pageSetup();
            setup.oddHeader = QStringLiteral("&CForecast 2026"); setup.oddFooter = QStringLiteral("&CPage &P of &N"); sheet.setPageSetup(setup);
            scene.grid->setCursorCell(0, 0); trigger(scene, ActionId::kCalcViewPageLayout); scene.grid->setZoom(width == 520 ? 0.45 : 0.65);
            scene.item(QStringLiteral("officeRibbon"))->setProperty("currentTabId", QStringLiteral("view"));
            grab(scene, QStringLiteral("M113_page_layout_%1").arg(width));
        }
    }
    void formulaBarPreferenceIsSharedAndPersists()
    {
        Scene first; Scene second;
        QVERIFY2(first.ready(), qPrintable(first.error)); QVERIFY2(second.ready(), qPrintable(second.error));
        const int undo = first.doc->undoStack()->index();
        trigger(first, ActionId::kCalcViewFormulaBar);
        QTRY_VERIFY(!first.item(QStringLiteral("formulaBar"))->isVisible());
        QTRY_VERIFY(!second.item(QStringLiteral("formulaBar"))->isVisible());
        QCOMPARE(first.doc->undoStack()->index(), undo);
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("options.json"));
        CalcOptions written(path); written.setFormulaBar(false); written.setStatistics({QStringLiteral("minimum"), QStringLiteral("unknown")});
        CalcOptions read(path); QVERIFY(!read.formulaBar()); QCOMPARE(read.statistics(), QStringList{QStringLiteral("minimum")});
    }
    void statisticsAreSparseDeduplicatedAndConfigurable()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("4")); type(scene, 1, 0, QStringLiteral("-2"));
        type(scene, 2, 0, QStringLiteral("9")); type(scene, 3, 0, QStringLiteral("Text"));
        type(scene, 4, 0, QStringLiteral("TRUE")); type(scene, 5, 0, QStringLiteral("=1/0"));
        scene.grid->setSelectionAreas({{{0, 0}, {2, 0}}, {{1, 0}, {5, 0}}});
        auto stats = scene.host.viewTools()->selectionStatistics();
        QCOMPARE(stats.value(QStringLiteral("count")).toInt(), 6);
        QCOMPARE(stats.value(QStringLiteral("numbers")).toInt(), 3);
        QCOMPARE(stats.value(QStringLiteral("sum")).toDouble(), 11.0);
        QCOMPARE(stats.value(QStringLiteral("minimum")).toDouble(), -2.0);
        QCOMPARE(stats.value(QStringLiteral("maximum")).toDouble(), 9.0);
        auto &sheet = scene.doc->workbook()->sheetAt(0);
        auto outline = sheet.outline();
        outline.setLine(Calc::OutlineAxis::Rows, 2, {.hidden = true, .filtered = true});
        sheet.setOutline(outline);
        QCOMPARE(scene.host.viewTools()->selectionStatistics().value(QStringLiteral("sum")).toDouble(), 2.0);
        outline.setLine(Calc::OutlineAxis::Rows, 2, {.hidden = true});
        sheet.setOutline(outline);
        QCOMPARE(scene.host.viewTools()->selectionStatistics().value(QStringLiteral("sum")).toDouble(), 11.0);
        trigger(scene, ActionId::kCalcStatusMinimum); QVERIFY(scene.host.statusInfo().contains(QStringLiteral("Minimum: -2")));
        trigger(scene, ActionId::kCalcStatusSum); QVERIFY(!scene.host.statusInfo().contains(QStringLiteral("Sum:")));
        QVERIFY(scene.grid->setSelectionState({{{0, 0}, {Calc::Sheet::kMaxRows - 1, 1}}}, {0, 0}));
        stats = scene.host.viewTools()->selectionStatistics();
        QCOMPARE(stats.value(QStringLiteral("count")).toInt(), 6);
        QCOMPARE(stats.value(QStringLiteral("sum")).toDouble(), 11.0);
    }
    void zoomFitsSelectionAndBounds()
    {
        Scene scene(QSize(1280, 900)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 100, 30, QStringLiteral("Extent"));
        scene.grid->setSelectionAreas({{{5, 3}, {20, 10}}});
        trigger(scene, ActionId::kCalcZoomSelection);
        QRectF selected = scene.grid->rangeItemRect(5, 3, 20, 10);
        QVERIFY(selected.left() >= scene.grid->headerWidth() - 1);
        QVERIFY(selected.top() >= scene.grid->headerHeight() - 1);
        QVERIFY(selected.right() <= scene.grid->width() + 1);
        QVERIFY(selected.bottom() <= scene.grid->height() + 1);
        scene.doc->setFreeze(2, 1); trigger(scene, ActionId::kCalcZoomSelection);
        selected = scene.grid->rangeItemRect(5, 3, 20, 10);
        QVERIFY(selected.right() <= scene.grid->width() + 1); QVERIFY(selected.bottom() <= scene.grid->height() + 1);
        scene.doc->setFreeze(0, 0);
        scene.grid->setSplitX(scene.grid->viewportWidth() / 2);
        scene.grid->setSplitY(scene.grid->viewportHeight() / 2);
        trigger(scene, ActionId::kCalcZoomSelection);
        selected = scene.grid->rangeItemRect(5, 3, 20, 10);
        QVERIFY(selected.right() <= scene.grid->splitBarX() + 1);
        QVERIFY(selected.bottom() <= scene.grid->splitBarY() + 1);
        scene.grid->setZoom(0.01); QCOMPARE(scene.grid->zoom(), 0.1);
        scene.grid->setZoom(10); QCOMPARE(scene.grid->zoom(), 4.0);
    }
    void viewRibbonAtBothWidths()
    {
        for (int width : {1280, 520}) {
            Scene scene(QSize(width, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error));
            QVERIFY(QTest::qWaitForWindowExposed(scene.window));
            auto *ribbon = scene.item(QStringLiteral("officeRibbon")); QVERIFY(ribbon);
            QVERIFY(ribbon->setProperty("currentTabId", QStringLiteral("view")));
            grab(scene, QStringLiteral("M113_views_%1").arg(width));
        }
    }
};
CALC_TEST_MAIN(CalcDisplayUiTest)
#include "tst_calc_display_ui.moc"
