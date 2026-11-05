// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_test_support.h"
#include "selector_paint.h"
#include "selector_edit.h"
#include "pivot_compute.h"
#include "pivot_cache.h"
#include "pivot_source_filters.h"
#include "drawing_geometry.h"
#include "drawing_order.h"
#include "drawing_doc.h"
#include "functions/functions.h"
#include "standard_actions.h"
#include "support/quick_dump.h"
#include <poppler-qt6.h>
#include <QClipboard>
#include <QMimeData>
#include <QImage>
using namespace CalcTest;
using namespace QindaOffice::Calc;
namespace ActionId = QindaOffice::Quick::ActionId;
namespace {
PivotRef setup(Scene &scene)
{
    auto &book = *scene.doc->workbook();
    const QStringList headers{QStringLiteral("Region"), QStringLiteral("Product"), QStringLiteral("Date"), QStringLiteral("Sales")};
    for (int c = 0; c < headers.size(); ++c) book.setCellValue(0, {0, c}, headers.at(c));
    CellStyle date; date.numberFormat = QStringLiteral("yyyy-mm-dd"); const auto style = book.addStyle(date);
    const QStringList regions{QStringLiteral("East"), QStringLiteral("West"), QStringLiteral("East"), QStringLiteral("North")};
    for (int row = 1; row <= 4; ++row) {
        book.setCellValue(0, {row, 0}, regions.at(row - 1));
        book.setCellValue(0, {row, 1}, row == 1 || row == 4 ? QStringLiteral("Apple") : QStringLiteral("Pear"));
        book.setCellValue(0, {row, 2}, serialFromDate(QDate(2024, row, 10))); book.sheetAt(0).setStyleIdAt({row, 2}, style);
        book.setCellValue(0, {row, 3}, row * 10.0);
    }
    book.addSheet(QStringLiteral("Report")); QString error;
    const auto ref = createPivotTable(book, {book.sheetName(0), {{0, 0}, {4, 3}}, {}}, 1, {1, 0}, &error);
    if (!ref.isValid()) return ref;
    if (!scene.doc->changePivot(ref, [](auto &pivot, const auto &cache) { pivotPlaceField(pivot, cache, 0, PivotArea::Rows); pivotPlaceField(pivot, cache, 3, PivotArea::Values); }, QStringLiteral("Layout report"))) return {};
    scene.doc->setActiveSheet(1); scene.doc->notifyContentChanged(); scene.grid->setCursorCell(1, 0); return ref;
}
QObject *dialog(Scene &scene, const char *name) { return scene.window->findChild<QObject *>(QString::fromLatin1(name)); }
void trigger(Scene &scene, const char *name) { scene.host.actions()->trigger(QString::fromLatin1(name)); }
}
class CalcSelectorsUiTest : public QObject {
    Q_OBJECT
private slots:
    void insertFilterEditAndRecover_data()
    {
        QTest::addColumn<int>("width"); QTest::newRow("wide") << 1280; QTest::newRow("narrow") << 520;
    }
    void insertFilterEditAndRecover()
    {
        QFETCH(int, width); Scene scene(QSize(width, 960)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window)); const auto ref = setup(scene); QVERIFY(ref.isValid());
        trigger(scene, ActionId::kCalcInsertSlicer); auto *insert = dialog(scene, "selectorInsertDialog"); QVERIFY(insert);
        QTRY_VERIFY(insert->property("opened").toBool());
        auto *field = scene.item(QStringLiteral("selectorInsertField_0")); QVERIFY(field); QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, field->mapToScene(QPointF(field->width() / 2, field->height() / 2)).toPoint());
        QTest::qWait(150); QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_selector_insert_%1").arg(width));
        QVERIFY(QMetaObject::invokeMethod(insert, "accept")); QTRY_VERIFY(!insert->property("visible").toBool());
        auto &book = *scene.doc->workbook(); QCOMPARE(book.selectorViews.size(), 1); const auto viewId = book.selectorViews.first().id;
        QCOMPARE(scene.grid->selectedSelector(), viewId);
        QTRY_VERIFY(scene.grid->width() > width - 80);
        QVERIFY(scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcPivotFieldList))->isChecked());
        const auto rectangle = scene.grid->selectorItemRect(viewId); QVERIFY(rectangle.right() <= scene.grid->width());
        const auto layout = selectorPresentation(book, book.selectorViews.first());
        SelectorHit east; bool found = false; for (const auto &hit : layout.hits) if (hit.value == Value(QStringLiteral("East"))) { east = hit; found = true; }
        QVERIFY(found);
        const auto point = scene.grid->mapToScene(rectangle.topLeft() + QPointF(east.rect.center().x() * rectangle.width() / layout.size.width(), east.rect.center().y() * rectangle.height() / layout.size.height())).toPoint();
        const int undo = scene.doc->undoStack()->count(); QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, point);
        QCOMPARE(pivotOf(book, ref)->result->valuesAt(0, 0)->first(), Value(40.0)); QCOMPARE(scene.doc->undoStack()->count(), undo + 1);
        scene.doc->undoStack()->undo(); QCOMPARE(pivotOf(book, ref)->result->valuesAt(0, 0)->first(), Value(100.0));
        scene.doc->undoStack()->redo(); QCOMPARE(pivotOf(book, ref)->result->valuesAt(0, 0)->first(), Value(40.0));
        scene.grid->selectSelector(viewId); trigger(scene, ActionId::kCalcSelectorSettings);
        auto *settings = dialog(scene, "selectorSettingsDialog"); QVERIFY(settings); QTRY_VERIFY(settings->property("opened").toBool());
        scene.item(QStringLiteral("selectorCaption"))->setProperty("text", QStringLiteral("Regional sales"));
        QTest::qWait(150); QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_selector_settings_%1").arg(width));
        QVERIFY(QMetaObject::invokeMethod(settings, "accept")); QTRY_VERIFY(!settings->property("visible").toBool());
        QCOMPARE(book.selectorViews.first().caption, QStringLiteral("Regional sales"));
        trigger(scene, ActionId::kCalcSelectorConnections); auto *connections = dialog(scene, "selectorConnectionsDialog"); QVERIFY(connections);
        QTRY_VERIFY(connections->property("opened").toBool()); QTest::qWait(150);
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_selector_connections_%1").arg(width));
        QVERIFY(QMetaObject::invokeMethod(connections, "accept")); QTRY_VERIFY(!connections->property("visible").toBool());
        scene.item(QStringLiteral("officeRibbon"))->setProperty("currentTabId", QStringLiteral("selectorTools")); QTest::qWait(150);
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_slicer_%1").arg(width));
        SpreadsheetDocument recovered; QString error; QVERIFY2(recovered.loadRecovery(scene.doc->recoverySnapshot(), &error), qPrintable(error));
        QCOMPARE(recovered.workbook()->selectorViews.first().id, viewId); QCOMPARE(recovered.workbook()->selectorCaches.first().pivotIds, book.selectorCaches.first().pivotIds);
        QCOMPARE(pivotOf(*recovered.workbook(), ref)->result->valuesAt(0, 0)->first(), Value(40.0));
        QTemporaryDir files; const auto path = files.filePath(QStringLiteral("selectors.xlsx")); QVERIFY2(scene.doc->save(path, &error), qPrintable(error));
        SpreadsheetDocument reopened; QVERIFY2(reopened.load(path, &error), qPrintable(error)); QCOMPARE(reopened.workbook()->selectorViews.size(), 1);
        QCOMPARE(reopened.workbook()->selectorViews.first().caption, QStringLiteral("Regional sales"));
    }
    void selectedSelectorNeverTransfersLatentCells()
    {
        Scene scene(QSize(1280, 960)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window)); const auto ref = setup(scene); QVERIFY(ref.isValid());
        auto *tools = scene.host.selectorTools(); QVERIFY(tools->insert(tools->insertState(false), {QStringLiteral("Region")}).isEmpty());
        const auto id = scene.doc->workbook()->selectorViews.first().id;
        scene.doc->applyInput({12, 7}, QStringLiteral("Keep")); scene.grid->selectSelector({}); scene.grid->setCursorCell(12, 7); scene.grid->setCursorCell(13, 8, true);
        QVERIFY(scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcQuickAnalysis))->isEnabled()); scene.grid->selectSelector(id);
        QGuiApplication::clipboard()->setText(QStringLiteral("999")); QCoreApplication::processEvents();
        for (const auto *action : {ActionId::kEditCopy, ActionId::kEditCut, ActionId::kEditPaste, ActionId::kCalcPasteSpecial, ActionId::kCalcQuickAnalysis})
            QVERIFY2(!scene.host.actions()->entry(QString::fromLatin1(action))->isEnabled(), action);
        const auto before = scene.doc->recoverySnapshot(); const int undo = scene.doc->undoStack()->count();
        for (const auto *action : {ActionId::kEditCopy, ActionId::kEditCut, ActionId::kEditPaste, ActionId::kCalcClearAll}) trigger(scene, action);
        QVERIFY(!scene.host.editing()->pasteWith(QindaOffice::CalcTransfer::PasteOptions{}).isEmpty());
        QCOMPARE(scene.doc->recoverySnapshot(), before); QCOMPARE(scene.doc->undoStack()->count(), undo);
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("999"));
        scene.grid->forceActiveFocus(); QTest::keyClick(scene.window, Qt::Key_7);
        QCOMPARE(scene.doc->recoverySnapshot(), before);
        trigger(scene, ActionId::kCalcClearContents);
        QVERIFY(scene.doc->workbook()->selectorViews.isEmpty()); QCOMPARE(scene.doc->workbook()->cellValue(1, 12, 7), Value(QStringLiteral("Keep")));
        scene.doc->undoStack()->undo(); QCOMPARE(scene.doc->workbook()->selectorViews.first().id, id); scene.grid->selectSelector(id);
        QImage image(30, 20, QImage::Format_RGB32); image.fill(Qt::red); auto *mime = new QMimeData; mime->setImageData(image); QGuiApplication::clipboard()->setMimeData(mime);
        QCoreApplication::processEvents(); trigger(scene, ActionId::kEditPaste);
        QCOMPARE(scene.doc->workbook()->images.size(), 1); QVERIFY(scene.grid->selectedSelector().isNull());
        QCOMPARE(scene.doc->workbook()->cellValue(1, 12, 7), Value(QStringLiteral("Keep")));
    }

    void movementStackAndSheetCopy_data()
    {
        QTest::addColumn<bool>("pageMode"); QTest::newRow("normal") << false; QTest::newRow("page-layout") << true;
    }
    void movementStackAndSheetCopy()
    {
        QFETCH(bool, pageMode); Scene scene(QSize(pageMode ? 520 : 1280, 960)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window)); const auto ref = setup(scene); QVERIFY(ref.isValid());
        auto *tools = scene.host.selectorTools(); QVERIFY(tools->insert(tools->insertState(false), {QStringLiteral("Region")}).isEmpty());
        auto &book = *scene.doc->workbook(); const auto id = book.selectorViews.first().id;
        QVERIFY(tools->applySettings({{QStringLiteral("x"), 40}, {QStringLiteral("y"), 160}, {QStringLiteral("width"), 240}}).isEmpty());
        if (pageMode) { trigger(scene, ActionId::kCalcViewPageLayout); scene.grid->setZoom(0.65); }
        QTest::qWait(100);
        const auto before = drawingFrame(book.selectorViews.first(), book.sheetAt(1));
        const auto caption = selectorPresentation(book, book.selectorViews.first()).captionRect.center();
        const auto frame = scene.grid->selectorItemRect(id); const auto zoom = scene.grid->renderZoom();
        const auto press = scene.grid->mapToScene(frame.topLeft() + caption * zoom).toPoint();
        const int undo = scene.doc->undoStack()->count();
        QTest::mousePress(scene.window, Qt::LeftButton, Qt::NoModifier, press);
        QTest::mouseMove(scene.window, press + QPoint(26, 13));
        QTest::mouseRelease(scene.window, Qt::LeftButton, Qt::NoModifier, press + QPoint(26, 13));
        const auto moved = drawingFrame(book.selectorViews.first(), book.sheetAt(1));
        QVERIFY(qAbs(moved.x() - before.x() - 26 / zoom) < 1); QVERIFY(qAbs(moved.y() - before.y() - 13 / zoom) < 1);
        QCOMPARE(scene.doc->undoStack()->count(), undo + 1); scene.doc->undoStack()->undo();
        QCOMPARE(drawingFrame(book.selectorViews.first(), book.sheetAt(1)), before);
        auto native = QindaOffice::Drawing::Doc::create(QStringLiteral("rect"));
        QVERIFY(native.apply({{QStringLiteral("fillColor"), QColor(Qt::red)}}, nullptr));
        ShapeSpec shape; shape.sheet = 1; shape.part = native.part(); shape.zOrder = nextDrawingZOrder(book, 1);
        QVERIFY(setDrawingFrame(shape, book.sheetAt(1), before)); book.shapes.append(shape); scene.doc->notifyContentChanged(); scene.grid->selectSelector({});
        QTest::qWait(100); // Closing selector context can restore the field pane and repaginate.
        auto point = scene.grid->selectorItemRect(id).intersected(QRectF(0, 0, scene.grid->width(), scene.grid->height())).center();
        QVERIFY(scene.grid->selectorAt(point.x(), point.y()).isNull());
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, scene.grid->mapToScene(point).toPoint());
        QCOMPARE(scene.grid->selectedShape(), shape.id);
        book.selectorViews[0].zOrder = nextDrawingZOrder(book, 1); scene.doc->notifyContentChanged(); scene.grid->selectShape({});
        QTest::qWait(100);
        point = scene.grid->selectorItemRect(id).intersected(QRectF(0, 0, scene.grid->width(), scene.grid->height())).center();
        QCOMPARE(scene.grid->selectorAt(point.x(), point.y()), id);
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, scene.grid->mapToScene(point).toPoint());
        QCOMPARE(scene.grid->selectedSelector(), id); QVERIFY(scene.grid->selectedShape().isNull());
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_selector_stack_%1").arg(pageMode ? QStringLiteral("page") : QStringLiteral("normal")));
        const auto pivotId = pivotOf(book, ref)->id; const auto cacheId = book.selectorViews.first().cache;
        scene.doc->duplicateSheet(1, QStringLiteral("Report copy")); QCOMPARE(book.selectorViews.size(), 2);
        const auto copiedId = book.selectorViews.last().id; QVERIFY(copiedId != id); QCOMPARE(book.selectorViews.last().sheet, 2);
        QCOMPARE(book.selectorViews.last().cache, cacheId); const auto copiedPivot = book.sheetAt(2).pivots().first().id; QVERIFY(copiedPivot != pivotId);
        QVERIFY(selectorCacheOf(book, cacheId)->pivotIds.contains(copiedPivot));
        scene.doc->setActiveSheet(2); scene.grid->selectSelector(copiedId);
        QVERIFY(tools->chooseItems({pivotSourceItemKey(Value(QStringLiteral("East")))}).isEmpty());
        QCOMPARE(pivotOf(book, ref)->result->valuesAt(0, 0)->first(), Value(40.0));
        QCOMPARE(book.sheetAt(2).pivots().first().result->valuesAt(0, 0)->first(), Value(40.0));
    }

    void timelineRangePrintAndProtection_data()
    {
        QTest::addColumn<int>("width"); QTest::newRow("wide") << 1280; QTest::newRow("narrow") << 520;
    }
    void timelineRangePrintAndProtection()
    {
        QFETCH(int, width); Scene scene(QSize(width, 960)); QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        const auto ref = setup(scene); QVERIFY(ref.isValid()); auto &book = *scene.doc->workbook();
        auto *tools = scene.host.selectorTools();
        const auto source = tools->insertState(true); QVERIFY2(source.value(QStringLiteral("problem")).toString().isEmpty(), qPrintable(source.value(QStringLiteral("problem")).toString()));
        QVERIFY2(tools->insert(source, {QStringLiteral("Date")}).isEmpty(), "Timeline creation failed");
        const auto id = book.selectorViews.first().id;
        QVERIFY(tools->applySettings({{QStringLiteral("x"), 30}, {QStringLiteral("y"), 190}, {QStringLiteral("width"), qMin(460.0, scene.grid->width() - 85)}, {QStringLiteral("height"), 150}}).isEmpty());
        QVERIFY(tools->setDates(QStringLiteral("2024-01-01"), QStringLiteral("2024-03-31")).isEmpty());
        QCOMPARE(pivotOf(book, ref)->result->valuesAt(0, 0)->first(), Value(60.0));
        QTest::qWait(150); QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_timeline_%1").arg(width));
        QTemporaryDir files; const auto path = files.filePath(QStringLiteral("timeline.pdf")); QVERIFY(scene.host.exportPdf(path));
        std::unique_ptr<Poppler::Document> pdf(Poppler::Document::load(path)); QVERIFY(pdf); QVERIFY(pdf->numPages() >= 1);
        std::unique_ptr<Poppler::Page> page(pdf->page(0)); QVERIFY(page); const auto text = page->text(QRectF());
        QVERIFY2(text.contains(QStringLiteral("Date")) && text.contains(QStringLiteral("2024")), qPrintable(text));
        const auto recovery = scene.doc->recoverySnapshot();
        auto protection = book.sheetAt(ref.sheet).protection(); protection.enabled = true; protection.pivotTables = true;
        book.sheetAt(ref.sheet).setProtection(protection); scene.doc->notifyContentChanged(); scene.grid->selectSelector(id);
        const int before = scene.doc->undoStack()->count(); QVERIFY(!tools->clear().isEmpty()); QCOMPARE(scene.doc->undoStack()->count(), before);
        QCOMPARE(pivotOf(book, ref)->result->valuesAt(0, 0)->first(), Value(60.0));
        QString error; QVERIFY(scene.doc->loadRecovery(recovery, &error)); scene.grid->selectSelector(id);
        QVERIFY(tools->clear().isEmpty()); QCOMPARE(pivotOf(*scene.doc->workbook(), ref)->result->valuesAt(0, 0)->first(), Value(100.0));
    }
};
CALC_TEST_MAIN(CalcSelectorsUiTest)
#include "tst_calc_selectors_ui.moc"
