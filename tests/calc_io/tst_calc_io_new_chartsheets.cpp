// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_bridge.h"
#include "xlsx_carry.h"
#include "xlsx_manifest.h"
#include "calc_io_schema.h"
#include "chart_data.h"
#include "sheet.h"
#include "workbook.h"

#include <QBuffer>
#include <QImage>
#include <QTemporaryDir>

using namespace QindaOffice::Calc;
namespace Ooxml = QindaOffice::Ooxml;
namespace {
const QString mainNs = QStringLiteral("http://schemas.openxmlformats.org/spreadsheetml/2006/main");
const QString relNs = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships");
const QString drawNs = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString artNs = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/main");

void fill(Workbook &book)
{
    book.addSheet(QStringLiteral("Data"));
    book.addSheet(QStringLiteral("Graph"));
    book.setCellValue(0, {0, 0}, QStringLiteral("Category"));
    book.setCellValue(0, {0, 1}, QStringLiteral("Value"));
    book.setCellValue(0, {1, 0}, QStringLiteral("A"));
    book.setCellValue(0, {1, 1}, 10.0);
    book.setCellValue(0, {2, 0}, QStringLiteral("B"));
    book.setCellValue(0, {2, 1}, 20.0);
}

ChartSpec chartOf(const Workbook &book)
{
    auto chart = makeChart(book, QStringLiteral("column.clustered"), 0, {{0, 0}, {2, 1}},
                           {true, true, true}, QStringLiteral("Sample"), 0, 0);
    chart.sheet = 1;
    return chart;
}

QString related(const Ooxml::Package &package, const QString &owner, const QString &kind)
{
    for (const auto &relationship : package.relationships(owner))
        if (!relationship.external && relationship.type.endsWith(QLatin1Char('/') + kind))
            return package.targetPart(owner, relationship);
    return {};
}

QString graphSheet(const Ooxml::Package &package)
{
    const QString owner = package.mainPart();
    const auto book = package.xml(owner);
    const auto *sheets = book ? book->child(mainNs, u"sheets") : nullptr;
    if (!sheets) return {};
    for (const auto *sheet : sheets->elements(mainNs, u"sheet")) {
        if (sheet->attr(u"name") != u"Graph") continue;
        const auto rel = package.relationship(owner, sheet->attribute(relNs, u"id"));
        if (rel) return package.targetPart(owner, *rel);
    }
    return {};
}

QByteArray picture(Workbook &book)
{
    QImage image(8, 8, QImage::Format_RGB32);
    image.fill(Qt::red);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    ImageSpec spec;
    spec.bytes = QSharedPointer<const QByteArray>::create(bytes);
    spec.sheet = 1;
    spec.placement = ImageSpec::Placement::Free;
    spec.absoluteX = 70;
    spec.absoluteY = 45;
    spec.widthPx = 64;
    spec.heightPx = 64;
    spec.info.name = QStringLiteral("Retained picture");
    book.images.append(spec);
    return bytes;
}
}

class CalcIoNewChartSheetsTest : public QObject {
    Q_OBJECT
private slots:
    void newWorkbookChartSheetRoundTrip()
    {
        Workbook book;
        fill(book);
        book.sheetAt(1).setChartSheet(true);
        book.charts.append(chartOf(book));
        const QByteArray image = picture(book);
        QVERIFY(book.source.carried.isEmpty());
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("new-chart-sheet.xlsx"));
        QString error;
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        const auto package = Ooxml::Package::load(path, &error);
        QVERIFY2(package, qPrintable(error));
        const QString sheet = graphSheet(*package);
        QVERIFY(package->contentType(sheet).endsWith(QStringLiteral("chartsheet+xml")));
        const QString drawing = related(*package, sheet, QStringLiteral("drawing"));
        QVERIFY(!drawing.isEmpty());
        QCOMPARE(package->data(related(*package, drawing, QStringLiteral("image"))), image);
        QVERIFY(!related(*package, drawing, QStringLiteral("chart")).isEmpty());
        Workbook read;
        QVERIFY2(IO::readXlsxFile(path, &read, &error), qPrintable(error));
        QVERIFY(read.sheetAt(1).isChartSheet());
        QCOMPARE(read.charts.size(), 1);
        QCOMPARE(chartModel(read.charts.first(), read).series.first().values, (QList<double>{10.0, 20.0}));
    }

    void generatedObjectsAndRelationshipsSurviveConversion()
    {
        Workbook book;
        fill(book);
        const QByteArray image = picture(book);
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("prepared.xlsx"));
        QString error;
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error));
        const auto original = Ooxml::Package::load(path, &error);
        QVERIFY2(original, qPrintable(error));
        QHash<QString, QByteArray> parts;
        for (const auto &name : original->partNames()) parts.insert(name, original->data(name));
        const QString placeholder = graphSheet(*original);
        const QString drawing = related(*original, placeholder, QStringLiteral("drawing"));
        auto root = original->xml(drawing);
        QVERIFY(root);
        auto *nonvisual = root->child(drawNs, u"absoluteAnchor")->child(drawNs, u"pic")
            ->child(drawNs, u"nvPicPr")->child(drawNs, u"cNvPr");
        nonvisual->setAttribute({}, QStringLiteral("id"), QStringLiteral("2"));
        auto hyperlink = std::make_shared<Ooxml::XmlElement>(artNs, QStringLiteral("hlinkClick"));
        hyperlink->setAttribute(relNs, QStringLiteral("id"), QStringLiteral("rIdRetained"));
        nonvisual->appendElement(hyperlink);
        const auto shape = Ooxml::parseXml(QByteArrayLiteral(
            "<xdr:absoluteAnchor xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" "
            "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"><xdr:pos x=\"100\" y=\"200\"/>"
            "<xdr:ext cx=\"500000\" cy=\"200000\"/><xdr:sp><xdr:nvSpPr><xdr:cNvPr id=\"3\" name=\"Retained text\"/>"
            "<xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></xdr:spPr>"
            "<xdr:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:t>Keep me</a:t></a:r></a:p></xdr:txBody>"
            "</xdr:sp><xdr:clientData/></xdr:absoluteAnchor>"));
        QVERIFY(shape);
        root->appendElement(shape);
        parts[drawing] = Ooxml::serializeDocument(*root);
        const QString relPart = Ooxml::relationshipsPartFor(drawing);
        auto relationships = Ooxml::parseXml(parts.value(relPart));
        QVERIFY(relationships);
        auto external = std::make_shared<Ooxml::XmlElement>(relationships->ns, QStringLiteral("Relationship"));
        external->setAttribute({}, QStringLiteral("Id"), QStringLiteral("rIdRetained"));
        external->setAttribute({}, QStringLiteral("Type"), relNs + QStringLiteral("/hyperlink"));
        external->setAttribute({}, QStringLiteral("Target"), QStringLiteral("https://example.invalid/retained"));
        external->setAttribute({}, QStringLiteral("TargetMode"), QStringLiteral("External"));
        relationships->appendElement(external);
        parts[relPart] = Ooxml::serializeDocument(*relationships);

        IO::PatchManifest manifest;
        IO::PatchManifest::SheetPatch patch;
        patch.sheetPart = placeholder;
        patch.chartSheet = true;
        patch.chartSheetNew = true;
        patch.chartSheetPartXml = Ooxml::serializeDocument(*chartTree(chartOf(book), book));
        manifest.sheets.append(patch);
        int drawingCount = 1;
        QVERIFY2(IO::applyCarry(&parts, manifest, {}, &drawingCount, &error), qPrintable(error));
        QList<std::pair<QString, QByteArray>> entries;
        for (const auto &[name, bytes] : parts.asKeyValueRange()) entries.append({name, bytes});
        const auto package = Ooxml::Package::fromEntries(entries, &error);
        QVERIFY2(package, qPrintable(error));
        if (QindaOffice::Test::schemaValidationAvailable()) {
            const auto errors = QindaOffice::Test::validateSpreadsheetPackage(*package);
            QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QLatin1Char('\n'))));
        }
        QCOMPARE(related(*package, graphSheet(*package), QStringLiteral("drawing")), drawing);
        const auto merged = package->xml(drawing);
        QCOMPARE(merged->elements(drawNs, u"absoluteAnchor").size(), 3);
        QVERIFY(merged->elements().first()->child(drawNs, u"graphicFrame")); // background before pictures/shapes
        QVERIFY(package->data(drawing).contains("Keep me"));
        QSet<QString> ids;
        const auto visit = [&](auto &&self, const Ooxml::XmlElement &element) -> void {
            if (element.name == u"cNvPr") ids.insert(element.attr(u"id"));
            for (const auto &child : element.children) if (child.element) self(self, *child.element);
        };
        visit(visit, *merged);
        QCOMPARE(ids, (QSet<QString>{QStringLiteral("2"), QStringLiteral("3"), QStringLiteral("4")}));
        QCOMPARE(package->data(related(*package, drawing, QStringLiteral("image"))), image);
        const auto link = package->relationship(drawing, QStringLiteral("rIdRetained"));
        QVERIFY(link && link->external);
        QCOMPARE(link->target, QStringLiteral("https://example.invalid/retained"));
        QVERIFY(!related(*package, drawing, QStringLiteral("chart")).isEmpty());
    }
};
QTEST_GUILESS_MAIN(CalcIoNewChartSheetsTest)
#include "tst_calc_io_new_chartsheets.moc"
