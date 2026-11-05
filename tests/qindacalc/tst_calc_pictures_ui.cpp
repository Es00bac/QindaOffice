// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "calc_recovery.h"
#include "image_geometry.h"
#include "drawing_doc.h"
#include "page_layout.h"
#include <QBuffer>
#include <QPainter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUndoStack>
#include <poppler-qt6.h>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace App = QindaOffice::Apps::QindaCalc;

namespace {
Calc::ImageSpec picture()
{
    QImage image(160, 100, QImage::Format_RGB32); image.fill(QColor("#0a8844"));
    QPainter p(&image); p.fillRect(80, 0, 80, 50, QColor("#2050dd"));
    p.fillRect(0, 50, 80, 50, QColor("#dd3030")); p.fillRect(80, 50, 80, 50, QColor("#edbf20")); p.end();
    QByteArray bytes; QBuffer buffer(&bytes); buffer.open(QIODevice::WriteOnly); image.save(&buffer, "PNG");
    Calc::ImageSpec spec; spec.bytes = QSharedPointer<const QByteArray>::create(bytes);
    spec.anchorRow = 3; spec.anchorCol = 1; spec.offsetX = 12.5; spec.offsetY = 9.25;
    spec.widthPx = 160; spec.heightPx = 100;
    return spec;
}
QImage pageImage(Poppler::Document &document, int index)
{
    std::unique_ptr<Poppler::Page> page(document.page(index));
    return page->renderToImage(96, 96).convertToFormat(QImage::Format_RGB32);
}
}

class CalcPicturesUiTest : public QObject {
    Q_OBJECT
private slots:
    void nativeShapesPrintAcrossBreaksWithoutCoveringTitles()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("Repeated title")); QString error;
        const auto id = scene.doc->insertShape(QStringLiteral("rect"), false, 2, 1, &error); QVERIFY(!id.isNull());
        QVERIFY2(scene.doc->updateShape(id, {{QStringLiteral("width"), 550}, {QStringLiteral("height"), 650},
            {QStringLiteral("rotation"), 8}, {QStringLiteral("text"), QStringLiteral("Native shape label")},
            // Installed Qt/Carlito loses its ti ligature in PDF ToUnicode even
            // with plain QPainter::drawText (recorded in verification.md).
            {QStringLiteral("fontFamily"), QStringLiteral("Sans Serif")},
            {QStringLiteral("alignment"), int(Qt::AlignLeft)}, {QStringLiteral("verticalAlignment"), 0},
            {QStringLiteral("fillColor"), QColor("#31a35d")}}, &error), qPrintable(error));
        auto setup = scene.doc->workbook()->sheetAt(0).pageSetup(); setup.rowBreaks = {20}; setup.colBreaks = {4};
        const auto settings = [&] {
            scene.doc->setPrintSettings(0, setup, Calc::CellRange{{0, 0}, {39, 7}},
                Calc::CellRange{{0, 0}, {0, Calc::Sheet::kMaxCols - 1}},
                Calc::CellRange{{0, 0}, {Calc::Sheet::kMaxRows - 1, 0}}, QStringLiteral("Print settings"));
        };
        settings(); QTemporaryDir dir;
        const auto colorPath = dir.filePath(QStringLiteral("shapes.pdf")); QVERIFY(scene.host.exportPdf(colorPath));
        std::unique_ptr<Poppler::Document> color(Poppler::Document::load(colorPath)); QVERIFY(color); QCOMPARE(color->numPages(), 4);
        scene.doc->workbook()->shapes[0].printable = false;
        const auto plainPath = dir.filePath(QStringLiteral("plain.pdf")); QVERIFY(scene.host.exportPdf(plainPath));
        std::unique_ptr<Poppler::Document> plain(Poppler::Document::load(plainPath)); QVERIFY(plain); QCOMPARE(plain->numPages(), 4);
        const auto layout = Calc::layoutPrintPages(*scene.doc->workbook(), 0); QString allText;
        for (int i = 0; i < 4; ++i) {
            const auto image = pageImage(*color, i), baseline = pageImage(*plain, i); QVERIFY(image != baseline);
            std::unique_ptr<Poppler::Page> page(color->page(i)); allText += page->text(QRectF(), Poppler::Page::RawOrderLayout);
            const auto &area = layout.pages[i];
            const int top = int((layout.contentTopPt + (area.titleRows ? 15 * layout.scale : 0)) * 96 / 72) - 1;
            const int left = int((layout.contentLeftPt + (area.titleCols ? 72 * layout.scale : 0)) * 96 / 72) - 1;
            QCOMPARE(image.copy(0, 0, image.width(), top), baseline.copy(0, 0, baseline.width(), top));
            QCOMPARE(image.copy(0, 0, left, image.height()), baseline.copy(0, 0, left, baseline.height()));
            const auto grabs = qEnvironmentVariable("QQO_GRAB_DIR");
            if (!grabs.isEmpty()) { QDir().mkpath(grabs); QVERIFY(image.save(grabs + QStringLiteral("/D153-shape-print-%1.png").arg(i + 1))); }
        }
        QVERIFY2(allText.contains(QStringLiteral("Native shape label")), qPrintable(allText));
        scene.doc->workbook()->shapes[0].printable = true; scene.doc->workbook()->shapes[0].hidden = true;
        const auto hiddenPath = dir.filePath(QStringLiteral("hidden.pdf")); QVERIFY(scene.host.exportPdf(hiddenPath));
        std::unique_ptr<Poppler::Document> hidden(Poppler::Document::load(hiddenPath)); QVERIFY(hidden);
        QCOMPARE(pageImage(*hidden, 0), pageImage(*plain, 0));
        scene.doc->workbook()->shapes[0].hidden = false; setup.blackAndWhite = true; settings();
        const auto monoPath = dir.filePath(QStringLiteral("mono.pdf")); QVERIFY(scene.host.exportPdf(monoPath));
        std::unique_ptr<Poppler::Document> mono(Poppler::Document::load(monoPath)); QVERIFY(mono);
        const auto image = pageImage(*mono, 0);
        for (int y = 0; y < image.height(); ++y) for (int x = 0; x < image.width(); ++x) {
            const auto pixel = image.pixel(x, y); QCOMPARE(qRed(pixel), qGreen(pixel)); QCOMPARE(qRed(pixel), qBlue(pixel));
        }
    }
    void zoomCropRotationAndRecovery_data()
    {
        QTest::addColumn<int>("width"); QTest::newRow("wide") << 1280; QTest::newRow("narrow") << 520;
    }
    void zoomCropRotationAndRecovery()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 900)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        auto spec = picture(); spec.cropLeft = 0.5; spec.flipV = true; spec.rotation = 90;
        spec.locked = false; spec.printable = false; spec.info.name = QStringLiteral("Cropped and rotated");
        spec.lockAspect = false; spec.placement = Calc::ImageSpec::Placement::MoveAndSize;
        QVERIFY(Calc::setImageFrame(spec, scene.doc->workbook()->sheetAt(0), QRectF(108.5, 69.25, 160, 100)));
        spec.sourceFrame = QRectF(1, 2, 3, 4);
        scene.doc->workbook()->images.append(spec);
        scene.grid->setCursorCell(3, 1); scene.grid->setZoom(1.5); scene.grid->refreshAll();
        QTest::qWait(200);
        const QPointF anchor = scene.grid->mapToScene(scene.grid->cursorItemRect().topLeft());
        const QPointF center = anchor + QPointF((12.5 + 80) * 1.5, (9.25 + 50) * 1.5);
        const QImage grabImage = scene.window->grabWindow(); QVERIFY(!grabImage.isNull());
        // Crop right half (blue/yellow), flip vertically, then rotate clockwise:
        // blue on the left, yellow on the right; offset and zoom both matter.
        QCOMPARE(grabImage.pixelColor((center - QPointF(35, 0)).toPoint()), QColor("#2050dd"));
        QCOMPARE(grabImage.pixelColor((center + QPointF(35, 0)).toPoint()), QColor("#edbf20"));
        grab(scene, QStringLiteral("M109-picture-%1").arg(width));
        const QByteArray recovery = scene.doc->recoverySnapshot();
        SpreadsheetDocument restored; QString error; QVERIFY2(restored.loadRecovery(recovery, &error), qPrintable(error));
        QCOMPARE(restored.workbook()->images.size(), 1);
        const auto &back = restored.workbook()->images.first();
        QCOMPARE(back.id, spec.id); QCOMPARE(back.offsetX, spec.offsetX); QCOMPARE(back.offsetY, spec.offsetY);
        QCOMPARE(back.cropLeft, 0.5); QCOMPARE(back.rotation, 90.0); QVERIFY(back.flipV);
        QVERIFY(!back.printable); QVERIFY(!back.locked); QCOMPARE(back.sourceFrame, spec.sourceFrame);
        QVERIFY(!back.lockAspect); QCOMPARE(back.placement, spec.placement);
        QCOMPARE(back.endRow, spec.endRow); QCOMPARE(back.endCol, spec.endCol);
        QCOMPARE(back.endOffsetX, spec.endOffsetX); QCOMPARE(back.endOffsetY, spec.endOffsetY);
        QCOMPARE(back.absoluteX, spec.absoluteX); QCOMPARE(back.absoluteY, spec.absoluteY);
        QCOMPARE(*back.bytes, *spec.bytes);
        // Version-one payloads from before D-150 contain no geometry extension.
        auto old = QJsonDocument::fromJson(App::snapshotToJson(App::takeSnapshot(*scene.doc->workbook(), 0))).object();
        auto images = old.value(QStringLiteral("images")).toArray(); QVERIFY(!images.isEmpty());
        const auto full = images[0].toObject(); QJsonObject item;
        for (const char *key : {"bytes", "format", "sheet", "row", "col", "w", "h", "info", "sourceSheet", "sourceObject"})
            item.insert(QString::fromLatin1(key), full.value(QString::fromLatin1(key)));
        images[0] = item; old.insert(QStringLiteral("images"), images);
        SpreadsheetDocument legacy;
        QVERIFY2(legacy.loadRecovery(QJsonDocument(old).toJson(), &error), qPrintable(error));
        const auto &oldPicture = legacy.workbook()->images.first();
        QCOMPARE(oldPicture.placement, Calc::ImageSpec::Placement::Move);
        QCOMPARE(oldPicture.offsetX, 0.0); QCOMPARE(oldPicture.rotation, 0.0); QCOMPARE(oldPicture.cropLeft, 0.0);
        QVERIFY(oldPicture.printable); QVERIFY(oldPicture.locked); QVERIFY(oldPicture.lockAspect);
    }

    void picturesPrintAcrossBreaksAndRespectPrintFlags()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("Title stays clear"));
        auto spec = picture(); spec.widthPx = 550; spec.heightPx = 650;
        spec.anchorCol = 1; spec.anchorRow = 2; spec.rotation = 8;
        scene.doc->workbook()->images.append(spec);
        auto setup = scene.doc->workbook()->sheetAt(0).pageSetup();
        setup.rowBreaks = {20}; setup.colBreaks = {4};
        scene.doc->setPrintSettings(0, setup, Calc::CellRange{{0, 0}, {39, 7}},
            Calc::CellRange{{0, 0}, {0, Calc::Sheet::kMaxCols - 1}},
            Calc::CellRange{{0, 0}, {Calc::Sheet::kMaxRows - 1, 0}}, QStringLiteral("Print settings"));
        QTemporaryDir dir; const auto printed = dir.filePath(QStringLiteral("pictures.pdf"));
        QVERIFY(scene.host.exportPdf(printed));
        std::unique_ptr<Poppler::Document> with(Poppler::Document::load(printed)); QVERIFY(with); QCOMPARE(with->numPages(), 4);
        scene.doc->workbook()->images[0].printable = false;
        const auto plain = dir.filePath(QStringLiteral("plain.pdf")); QVERIFY(scene.host.exportPdf(plain));
        std::unique_ptr<Poppler::Document> without(Poppler::Document::load(plain)); QVERIFY(without); QCOMPARE(without->numPages(), 4);
        const auto layout = Calc::layoutPrintPages(*scene.doc->workbook(), 0);
        for (int i = 0; i < 4; ++i) {
            const QImage image = pageImage(*with, i), baseline = pageImage(*without, i);
            QVERIFY(image != baseline);
            // A first-page title is part of its body; only REPEATED titles
            // occupy a separate protected strip on subsequent pages.
            const auto &page = layout.pages.at(i);
            const int titleBottom = int((layout.contentTopPt + (page.titleRows ? 15 * layout.scale : 0)) * 96 / 72) - 1;
            QCOMPARE(image.copy(0, 0, image.width(), titleBottom), baseline.copy(0, 0, baseline.width(), titleBottom));
            const int titleRight = int((layout.contentLeftPt + (page.titleCols ? 72 * layout.scale : 0)) * 96 / 72) - 1;
            QCOMPARE(image.copy(0, 0, titleRight, image.height()), baseline.copy(0, 0, titleRight, baseline.height()));
            const QString grabs = qEnvironmentVariable("QQO_GRAB_DIR");
            if (!grabs.isEmpty()) { QDir().mkpath(grabs); QVERIFY(image.save(grabs + QStringLiteral("/M109-picture-print-%1.png").arg(i + 1))); }
        }
        scene.doc->workbook()->images[0].printable = true;
        scene.doc->workbook()->images[0].hidden = true;
        const auto hidden = dir.filePath(QStringLiteral("hidden.pdf")); QVERIFY(scene.host.exportPdf(hidden));
        std::unique_ptr<Poppler::Document> invisible(Poppler::Document::load(hidden)); QVERIFY(invisible);
        QCOMPARE(pageImage(*invisible, 0), pageImage(*without, 0));
        scene.doc->workbook()->images[0].hidden = false;
        setup.blackAndWhite = true;
        scene.doc->setPrintSettings(0, setup, Calc::CellRange{{0, 0}, {39, 7}}, {}, {}, QStringLiteral("Monochrome"));
        const auto monoPath = dir.filePath(QStringLiteral("mono.pdf")); QVERIFY(scene.host.exportPdf(monoPath));
        std::unique_ptr<Poppler::Document> mono(Poppler::Document::load(monoPath)); QVERIFY(mono);
        const QImage monochrome = pageImage(*mono, 0);
        for (int y = 0; y < monochrome.height(); y += 3)
            for (int x = 0; x < monochrome.width(); x += 3) {
                const auto color = monochrome.pixelColor(x, y); QCOMPARE(color.red(), color.green()); QCOMPARE(color.green(), color.blue());
            }
        QImage transparent(40, 20, QImage::Format_ARGB32); transparent.fill(Qt::transparent);
        QByteArray bytes; QBuffer buffer(&bytes); buffer.open(QIODevice::WriteOnly); QVERIFY(transparent.save(&buffer, "PNG"));
        scene.doc->workbook()->images[0].bytes = QSharedPointer<const QByteArray>::create(bytes);
        const auto transparentPath = dir.filePath(QStringLiteral("transparent.pdf")); QVERIFY(scene.host.exportPdf(transparentPath));
        std::unique_ptr<Poppler::Document> transparentPdf(Poppler::Document::load(transparentPath)); QVERIFY(transparentPdf);
        QCOMPARE(pageImage(*transparentPdf, 0), pageImage(*without, 0));
    }
};
CALC_TEST_MAIN(CalcPicturesUiTest)
#include "tst_calc_pictures_ui.moc"
