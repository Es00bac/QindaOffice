// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_bridge.h"
#include "xlsx_chart_anchor.h"
#include "xlsx_chart_fallback.h"
#include "chart_data.h"
#include "drawing_geometry.h"
#include "chart_doc.h"
#include "chart_ex.h"
#include "chart_snapshot.h"
#include "chart_anchor_fixture.h"
#include "calc_io_schema.h"
#include "xl_chart_support.h"
#include "support/soffice_env.h"
#include <QGuiApplication>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QDir>
#include <QtTest>
using namespace QindaOffice;
using namespace QindaOffice::Calc;
namespace {
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
Workbook bookOf(const QString &kind)
{
    Workbook book; book.addSheet(QStringLiteral("Data"));
    book.setCellInput(0, {0, 0}, QStringLiteral("Region")); book.setCellInput(0, {0, 1}, QStringLiteral("Item")); book.setCellInput(0, {0, 2}, QStringLiteral("Value"));
    for (int i = 1; i <= 6; ++i) {
        book.setCellInput(0, {i, 0}, i < 4 ? QStringLiteral("North") : QStringLiteral("South"));
        book.setCellInput(0, {i, 1}, QStringLiteral("Item %1").arg(i)); book.setCellInput(0, {i, 2}, QString::number(i * 10));
    }
    const bool hierarchy = kind == u"treemap" || kind == u"sunburst";
    const CellRange range{{0, hierarchy ? 0 : 1}, {6, 2}};
    book.charts.append(makeChart(book, kind, 0, range, guessChartLayout(book, 0, range, kind), QStringLiteral("Native %1").arg(kind), 8, 0));
    return book;
}
QString nativePart(const Ooxml::Package &package)
{
    for (const auto &part : package.partNames()) if (package.contentType(part) == u"application/vnd.ms-office.chartex+xml") return part;
    return {};
}
QByteArray snapshot(const Ooxml::Package &package)
{
    const auto part = nativePart(package); const auto tree = package.xml(part);
    const auto relationship = tree ? package.relationship(part, tree->attr(u"fallbackImg")) : std::nullopt;
    return relationship && !relationship->external ? package.data(package.targetPart(part, *relationship)) : QByteArray();
}
int colorCount(const QImage &image)
{
    QSet<QRgb> colors;
    for (int y = 0; y < image.height(); y += 2) for (int x = 0; x < image.width(); x += 2) colors.insert(image.pixel(x, y));
    return int(colors.size());
}
}
class ChartFallbackTest : public QObject {
    Q_OBJECT
private slots:
    void allKindsHaveRealAlternatives_data()
    {
        QTest::addColumn<QString>("kind");
        for (const auto &kind : Chart::chartKinds()) if (kind.extended) QTest::newRow(qPrintable(kind.id)) << kind.id;
    }
    void allKindsHaveRealAlternatives()
    {
        QFETCH(QString, kind); auto book = bookOf(kind); QTemporaryDir dir; QString error; QStringList warnings;
        const auto path = dir.filePath(QStringLiteral("native.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error, &warnings), qPrintable(error)); QVERIFY(warnings.isEmpty()); QQO_VERIFY_XLSX_SCHEMA(path);
        const auto package = Ooxml::Package::load(path, &error); QVERIFY(package);
        QVERIFY2(XlChartSupport::brokenRelationships(*package).isEmpty(), qPrintable(XlChartSupport::brokenRelationships(*package)));
        const auto image = QImage::fromData(snapshot(*package), "PNG"); QVERIFY(!image.isNull()); QVERIFY(image.width() <= 4096); QVERIFY(image.height() <= 4096);
        QVERIFY2(colorCount(image) > 20, qPrintable(kind));
        if (const auto grabs = qEnvironmentVariable("QQO_GRAB_DIR"); !grabs.isEmpty()) { QDir().mkpath(grabs); QVERIFY(image.save(grabs + u'/' + kind + QStringLiteral(".png"))); }
        const auto drawingRel = package->firstOfType(QStringLiteral("xl/worksheets/sheet1.xml"), QindaOffice::Test::officeRel("drawing")); QVERIFY(drawingRel);
        const auto drawingPart = package->targetPart(QStringLiteral("xl/worksheets/sheet1.xml"), *drawingRel);
        auto drawing = package->xml(drawingPart); QVERIFY(drawing);
        const auto view = IO::findChartAnchor(*drawing->elements().first()); QVERIFY(view); QCOMPARE(view.chart->ns, Chart::Ex::ns());
        const auto nativeId = view.frame->descendant(xdr, u"cNvPr")->attr(u"id");
        const auto *fallback = drawing->descendant(Ooxml::Ns::MC, u"Fallback"); QVERIFY(fallback);
        const auto *pic = fallback->child(xdr, u"pic"); QVERIFY(pic); QCOMPARE(pic->descendant(xdr, u"cNvPr")->attr(u"id"), nativeId);
        const auto *blip = pic->descendant(Ooxml::Ns::A, u"blip"); QVERIFY(blip);
        const auto bitmap = package->relationship(drawingPart, blip->attribute(Ooxml::Ns::R, u"embed")); QVERIFY(bitmap);
        QCOMPARE(package->data(package->targetPart(drawingPart, *bitmap)), snapshot(*package));
        QindaOffice::Test::detail::preprocess(*drawing, {}); // an ECMA-only reader chooses the picture
        QVERIFY(!drawing->descendant(Chart::Ex::ns(), u"chart")); QVERIFY(drawing->descendant(xdr, u"pic"));
        Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error)); QCOMPARE(back.charts.size(), 1); QCOMPARE(back.images.size(), 0);
    }
    void refreshesPixelsWithoutAccumulatingOldImages()
    {
        auto book = bookOf(QStringLiteral("waterfall")); QTemporaryDir dir; QByteArray previous; QString error;
        for (int pass = 0; pass < 4; ++pass) {
            const auto path = dir.filePath(QStringLiteral("edit%1.xlsx").arg(pass));
            Chart::Doc edit(*book.charts[0].part->tree); QVERIFY(edit.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Saved revision %1").arg(pass)));
            setChartTree(book.charts[0], edit.tree()); book.setCellInput(0, {2, 2}, QString::number(20 + pass * 30));
            QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
            const auto package = Ooxml::Package::load(path, &error); QVERIFY(package);
            const auto png = snapshot(*package); QVERIFY(!png.isEmpty()); QVERIFY(png != previous); previous = png;
            int count = 0; for (const auto &part : package->partNames()) if (part.startsWith(u"xl/media/qindaChartFallback_")) ++count;
            QCOMPARE(count, 1); QVERIFY(XlChartSupport::brokenRelationships(*package).isEmpty());
            Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error)); book = std::move(back);
        }
    }
    void producerAlternativesUseUpdatedPixels()
    {
        const auto fixture = ChartAnchorFixture::fixture(); QTemporaryDir dir; QString error;
        const auto input = dir.filePath(QStringLiteral("source.xlsx")); QFile file(input); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(fixture.build()); file.close();
        Workbook book; QVERIFY2(IO::readXlsxFile(input, &book, &error), qPrintable(error));
        const auto path = dir.filePath(QStringLiteral("updated.xlsx")); QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        const auto package = Ooxml::Package::load(path, &error); QVERIFY(package); QVERIFY(!snapshot(*package).isEmpty());
        const auto png = snapshot(*package); int alternatives = 0;
        for (const auto &part : package->partNames()) {
            if (package->contentType(part) != u"application/vnd.openxmlformats-officedocument.drawing+xml") continue;
            auto drawing = package->xml(part); QVERIFY(drawing); QindaOffice::Test::detail::preprocess(*drawing, {});
            const auto check = [&](const auto &self, const Ooxml::XmlElement &node) -> void {
                if (node.is(Ooxml::Ns::A, u"blip")) {
                    const auto image = package->relationship(part, node.attribute(Ooxml::Ns::R, u"embed")); QVERIFY(image);
                    QCOMPARE(package->data(package->targetPart(part, *image)), png); ++alternatives;
                }
                for (const auto *child : node.elements()) self(self, *child);
            };
            check(check, *drawing);
        }
        QCOMPARE(alternatives, 7);
        Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error)); QCOMPARE(back.charts.size(), 7); QCOMPARE(back.images.size(), 0);
    }
    void unknownFeaturesRetainTheirOriginalImage()
    {
        auto book = bookOf(QStringLiteral("histogram")); QTemporaryDir dir; QString error;
        const auto path = dir.filePath(QStringLiteral("native.xlsx")); QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error));
        const auto source = Ooxml::Package::load(path, &error); QVERIFY(source); const auto old = snapshot(*source);
        QHash<QString, QByteArray> parts; for (const auto &part : source->partNames()) parts.insert(part, source->data(part));
        const auto part = nativePart(*source); auto chart = source->xml(part); chart->setAttribute({}, QStringLiteral("featureList"), QStringLiteral("future-feature"));
        QVERIFY(Chart::Ex::setTitle(*chart, QStringLiteral("Unrecognized feature cannot be faithfully redrawn")));
        const auto changed = Ooxml::serializeDocument(*chart); parts[part] = changed;
        QStringList warnings; QVERIFY2(IO::writeChartFallbacks(&parts, &warnings, &error), qPrintable(error));
        QVERIFY(warnings.join(u' ').contains(QStringLiteral("unsupported native feature"))); QCOMPARE(parts.value(part), changed);
        const auto id = chart->attr(u"fallbackImg"); const auto rel = source->relationship(part, id); QVERIFY(rel);
        QCOMPARE(parts.value(source->targetPart(part, *rel)), old);
    }
    void twoCellFramesUseSavedWorksheetDimensions()
    {
        auto book = bookOf(QStringLiteral("histogram"));
        auto &sheet = book.sheetAt(0); sheet.setColumnWidth(0, 140); sheet.setColumnWidth(1, 33); sheet.setRowHeight(0, 45);
        auto &chart = book.charts[0]; chart.placement = DrawingAnchor::Placement::MoveAndSize;
        QVERIFY(setDrawingFrame(chart, sheet, {15, 5, 789, 205}));
        QTemporaryDir dir; QString error; const auto path = dir.filePath(QStringLiteral("geometry.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); const auto package = Ooxml::Package::load(path, &error); QVERIFY(package);
        const auto image = QImage::fromData(snapshot(*package)); QCOMPARE(image.size(), QSize(1578, 410));
    }
    void legacyPictureViewRendersInLibreOffice()
    {
        if (QStandardPaths::findExecutable(QStringLiteral("soffice")).isEmpty() || QStandardPaths::findExecutable(QStringLiteral("pdftoppm")).isEmpty())
            QSKIP("LibreOffice and pdftoppm are required for the older-reader rendering gate");
        auto book = bookOf(QStringLiteral("funnel")); QTemporaryDir dir; QString error;
        const auto path = dir.filePath(QStringLiteral("native.xlsx")); QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error));
        const auto source = Ooxml::Package::load(path, &error); QVERIFY(source); Ooxml::PackageWriter legacy;
        for (const auto &part : source->partNames()) {
            if (part == u"[Content_Types].xml" || part.endsWith(u".rels")) continue;
            auto bytes = source->data(part);
            if (source->contentType(part) == u"application/vnd.openxmlformats-officedocument.drawing+xml") {
                auto tree = source->xml(part); QVERIFY(tree); QindaOffice::Test::detail::preprocess(*tree, {}); bytes = Ooxml::serializeDocument(*tree);
            }
            legacy.addPart(part, bytes, source->contentType(part));
        }
        auto owners = source->partNames(); owners.append(QString());
        for (const auto &owner : owners) for (const auto &rel : source->relationships(owner))
            legacy.addRelationshipWithId(owner, rel.id, rel.type, rel.external ? rel.target : source->targetPart(owner, rel), rel.external);
        const auto older = dir.filePath(QStringLiteral("legacy.xlsx")); QVERIFY2(legacy.save(older, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(older);
        const auto output = dir.filePath(QStringLiteral("pdf")); QDir().mkpath(output);
        QProcess office; QindaOffice::Test::startSoffice(office, {QStringLiteral("-env:UserInstallation=file://") + dir.filePath(QStringLiteral("profile")),
            QStringLiteral("--headless"), QStringLiteral("--convert-to"), QStringLiteral("pdf"), QStringLiteral("--outdir"), output, older});
        QVERIFY2(office.waitForFinished(180000), qPrintable(office.errorString())); QCOMPARE(office.exitCode(), 0);
        const auto pdf = output + QStringLiteral("/legacy.pdf"); QVERIFY2(QFile::exists(pdf), office.readAllStandardError().constData());
        QProcess raster; const auto prefix = output + QStringLiteral("/legacy");
        raster.start(QStringLiteral("pdftoppm"), {QStringLiteral("-f"), QStringLiteral("1"), QStringLiteral("-singlefile"), QStringLiteral("-scale-to"), QStringLiteral("1000"), QStringLiteral("-png"), pdf, prefix});
        QVERIFY(raster.waitForFinished(60000)); QCOMPARE(raster.exitCode(), 0); const QImage image(prefix + QStringLiteral(".png")); QVERIFY(!image.isNull());
        int colored = 0; for (int y = 0; y < image.height(); ++y) for (int x = 0; x < image.width(); ++x) if (image.pixelColor(x, y).saturation() > 80) ++colored;
        QVERIFY2(colored > 2000, qPrintable(QString::number(colored)));
        if (const auto grabs = qEnvironmentVariable("QQO_GRAB_DIR"); !grabs.isEmpty()) { QDir().mkpath(grabs); QVERIFY(image.save(grabs + QStringLiteral("/legacy-view.png"))); }
    }
    void boundedRasterAndCoreOnlyContract()
    {
        const auto book = bookOf(QStringLiteral("histogram")); const auto model = chartModel(book.charts[0], book);
        QString error; const auto image = QImage::fromData(Chart::snapshotPng(model, {12000, 6000}, {}, &error)); QVERIFY(!image.isNull()); QCOMPARE(image.size(), QSize(4096, 2048));
        QVERIFY(Chart::snapshotPng(model, {-1, 100}, {}, &error).isEmpty()); QVERIFY(!error.isEmpty());
        QProcess process; process.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--core-only")});
        QVERIFY(process.waitForFinished(30000)); QCOMPARE(process.exitStatus(), QProcess::NormalExit); QCOMPARE(process.exitCode(), 0);
    }
};
int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    if (argc == 2 && QByteArray(argv[1]) == "--core-only") {
        QCoreApplication app(argc, argv); const auto book = bookOf(QStringLiteral("histogram"));
        QTemporaryDir dir; QString error; QStringList warnings;
        if (!IO::writeXlsxFile(book, dir.filePath(QStringLiteral("headless.xlsx")), &error, &warnings)) return 1;
        return warnings.join(u' ').contains(QStringLiteral("GUI font service")) ? 0 : 2;
    }
    QGuiApplication app(argc, argv); ChartFallbackTest test; return QTest::qExec(&test, argc, argv);
}
#include "tst_calc_io_chart_fallbacks.moc"
