// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "drawing_doc.h"
#include "drawing_geometry.h"
#include "drawing_order.h"
#include "chart_data.h"
#include <QBuffer>
#include <QDir>
#include <poppler-qt6.h>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace Drawing = QindaOffice::Drawing;
namespace {
int pixelsOf(const QImage &image, const QColor &color)
{
    int count = 0;
    for (int y = 0; y < image.height(); ++y) for (int x = 0; x < image.width(); ++x) {
        const auto pixel = image.pixelColor(x, y);
        count += qAbs(pixel.red() - color.red()) < 4 && qAbs(pixel.green() - color.green()) < 4 && qAbs(pixel.blue() - color.blue()) < 4;
    }
    return count;
}
}
class CalcDrawingOrderUiTest : public QObject {
    Q_OBJECT
private slots:
    void paintingHitTestingAndPdfShareTheStack_data()
    {
        QTest::addColumn<int>("width"); QTest::addColumn<bool>("pageMode");
        QTest::newRow("wide") << 1280 << false; QTest::newRow("narrow") << 520 << false;
        QTest::newRow("page-wide") << 1280 << true; QTest::newRow("page-narrow") << 520 << true;
    }
    void paintingHitTestingAndPdfShareTheStack()
    {
        QFETCH(int, width); QFETCH(bool, pageMode); Scene scene(QSize(width, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        auto &book = *scene.doc->workbook(); auto &sheet = book.sheetAt(0);
        const QColor green(QStringLiteral("#13ad47")), red(QStringLiteral("#dd2525"));
        QImage raster(220, 120, QImage::Format_RGB32); raster.fill(green);
        QByteArray bytes; QBuffer buffer(&bytes); QVERIFY(buffer.open(QIODevice::WriteOnly)); QVERIFY(raster.save(&buffer, "PNG"));
        const QRectF frame(100, 80, 220, 120);
        Calc::ImageSpec image; image.bytes = QSharedPointer<const QByteArray>::create(bytes); image.zOrder = 20;
        QVERIFY(Calc::setDrawingFrame(image, sheet, frame)); book.images.append(image);
        auto native = Drawing::Doc::create(QStringLiteral("rect"));
        QVERIFY(native.apply({{QStringLiteral("fillColor"), red}}, nullptr));
        Calc::ShapeSpec shape; shape.part = native.part(); shape.zOrder = 10;
        QVERIFY(Calc::setDrawingFrame(shape, sheet, frame)); book.shapes.append(shape);
        for (int row = 0; row < 3; ++row) {
            book.setCellInput(0, {row, 0}, row == 0 ? QStringLiteral("Label") : QString::number(row));
            book.setCellInput(0, {row, 1}, row == 0 ? QStringLiteral("Value") : QString::number(row * 2));
        }
        auto chart = Calc::makeChart(book, QStringLiteral("column.clustered"), 0, {{0, 0}, {2, 1}}, {true, true, true}, {}, 4, 1);
        chart.zOrder = 5; QVERIFY(Calc::setDrawingFrame(chart, sheet, frame)); book.charts.append(chart);
        scene.doc->setPrintSettings(0, sheet.pageSetup(), Calc::CellRange{{0, 0}, {15, 5}}, {}, {}, QStringLiteral("Print stack"));
        scene.doc->notifyContentChanged();
        if (pageMode) { trigger(scene, ActionId::kCalcViewPageLayout); scene.grid->setZoom(width == 520 ? 0.45 : 0.65); }
        const auto click = [&] {
            const auto point = scene.grid->mapToScene(scene.grid->pictureItemRect(image.id).center()).toPoint();
            QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, point);
        };
        QTRY_VERIFY(pixelsOf(scene.window->grabWindow(), green) > 1000);
        QCOMPARE(pixelsOf(scene.window->grabWindow(), red), 0);
        click(); QCOMPARE(scene.grid->selectedPicture(), image.id);
        QTemporaryDir dir;
        const auto printed = [&](const QString &name) {
            const auto path = dir.filePath(name); if (!scene.host.exportPdf(path)) return QImage();
            std::unique_ptr<Poppler::Document> pdf(Poppler::Document::load(path)); if (!pdf || pdf->numPages() != 1) return QImage();
            std::unique_ptr<Poppler::Page> page(pdf->page(0)); auto output = page ? page->renderToImage(96, 96) : QImage();
            const auto captures = qEnvironmentVariable("QQO_GRAB_DIR");
            if (!captures.isEmpty()) {
                QDir().mkpath(captures);
                output.save(QDir(captures).filePath(QStringLiteral("D156-print-%1-%2-%3.png")
                    .arg(pageMode ? QStringLiteral("page") : QStringLiteral("normal")).arg(width).arg(name)));
            }
            return output;
        };
        const auto greenPage = printed(QStringLiteral("green.pdf")); QVERIFY(!greenPage.isNull());
        QVERIFY(pixelsOf(greenPage, green) > 1000); QCOMPARE(pixelsOf(greenPage, red), 0);
        book.shapes[0].zOrder = Calc::nextDrawingZOrder(book, 0); scene.doc->notifyContentChanged();
        QTRY_VERIFY(pixelsOf(scene.window->grabWindow(), red) > 1000);
        QCOMPARE(pixelsOf(scene.window->grabWindow(), green), 0);
        click(); QCOMPARE(scene.grid->selectedShape(), shape.id); QVERIFY(scene.grid->selectedPicture().isNull());
        const auto redPage = printed(QStringLiteral("red.pdf")); QVERIFY(!redPage.isNull());
        QVERIFY(pixelsOf(redPage, red) > 1000); QCOMPARE(pixelsOf(redPage, green), 0);
        book.charts[0].zOrder = Calc::nextDrawingZOrder(book, 0); scene.doc->notifyContentChanged();
        QTRY_COMPARE(pixelsOf(scene.window->grabWindow(), red), 0);
        click(); QCOMPARE(scene.grid->selectedChart(), 0); QVERIFY(scene.grid->selectedShape().isNull());
        grab(scene, QStringLiteral("D156-mixed-stack-%1-%2").arg(pageMode ? QStringLiteral("page") : QStringLiteral("normal")).arg(width));
    }
};
CALC_TEST_MAIN(CalcDrawingOrderUiTest)
#include "tst_calc_drawing_order_ui.moc"
