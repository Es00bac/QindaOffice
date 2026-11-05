// SPDX-License-Identifier: GPL-3.0-or-later
#include "shape_package.h"
#include "shape_fixture.h"
#include "drawing_doc.h"
#include "drawing_geometry.h"
#include "xlsx_theme.h"
#include "xlsx_bridge.h"
#include "calc_io_schema.h"
#include <QtTest>
using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;
namespace Ooxml = QindaOffice::Ooxml;
namespace Drawing = QindaOffice::Drawing;
using namespace QindaOffice::Test::ShapeFixture;

class ShapePackageTest : public QObject {
    Q_OBJECT
private slots:
    void independentRichShapeRetainsAssetsAndMetadata()
    {
        QTemporaryDir dir; Workbook source; QString error;
        QVERIFY2(IO::readXlsxFile(saveInput(dir), &source, &error), qPrintable(error));
        source.setCellInput(0, {0, 0}, QStringLiteral("PRIVATE CELL"));
        source.source.title = QStringLiteral("PRIVATE TITLE");
        auto shape = source.shapes.first(); const auto original = Ooxml::serializeDocument(*shape.part->tree);
        auto part = std::make_shared<Drawing::Part>(*shape.part);
        part->assets.insert(QStringLiteral("unused"), {QStringLiteral("image"), QStringLiteral("image/png"), QByteArrayLiteral("PRIVATE UNUSED ASSET"), {}, false});
        shape.part = part;
        shape.info.initialized = false; // legacy shape still has its native alt text
        const auto bytes = IO::shapePackage(source, shape, &error); QVERIFY2(!bytes.isEmpty(), qPrintable(error));
        QCOMPARE(Ooxml::serializeDocument(*shape.part->tree), original);
        const auto package = Ooxml::Package::fromData(bytes, &error); QVERIFY2(package, qPrintable(error));
        for (const auto &name : package->partNames()) {
            QVERIFY(!name.contains(u"workbook")); QVERIFY(!name.contains(u"worksheet"));
            QVERIFY(!package->data(name).contains("PRIVATE"));
        }
        const auto fragment = package->data(QStringLiteral("shape.xml"));
        QVERIFY(fragment.contains("lang=\"fr-FR\"")); QVERIFY(fragment.contains("noMove=\"1\""));
        auto imported = IO::shapeFromPackage(bytes, &error); QVERIFY2(imported.has_value(), qPrintable(error));
        QVERIFY(imported->id != shape.id); QCOMPARE(imported->info.description, QStringLiteral("Keep description"));
        QCOMPARE(imported->placement, shape.placement); QCOMPARE(imported->rotation, 30.0);
        QVERIFY(!imported->locked); QVERIFY(imported->printable); QVERIFY(Drawing::Doc(imported->part).hasLock(u"noMove"));
        QCOMPARE(Drawing::Doc(imported->part).plainText(), QStringLiteral("Keep format"));
        const auto look = Drawing::Doc(imported->part).read();
        QVERIFY(look.text.first().runs.first().bold); QVERIFY(look.text.first().runs.last().italic);
        QCOMPARE(imported->part->assets.size(), 2); QVERIFY(imported->sourceSheet.isEmpty()); QCOMPARE(imported->sourceObject, -1);
        Workbook target; target.addSheet(QStringLiteral("Destination")); target.source.title = QStringLiteral("Destination title");
        target.setCellInput(0, {0, 0}, QStringLiteral("Keep destination cell"));
        QVERIFY(setDrawingFrame(*imported, target.sheetAt(0), QRectF(300, 200, imported->widthPx, imported->heightPx)));
        target.shapes.append(*imported);
        const auto output = dir.filePath(QStringLiteral("pasted.xlsx"));
        QVERIFY2(IO::writeXlsxFile(target, output, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(output);
        Workbook back; QVERIFY2(IO::readXlsxFile(output, &back, &error), qPrintable(error));
        QCOMPARE(back.shapes.size(), 1); QVERIFY(back.images.isEmpty());
        QCOMPARE(back.source.title, target.source.title); QCOMPARE(back.cellValue(0, 0, 0), target.cellValue(0, 0, 0));
        QCOMPARE(Drawing::Doc(back.shapes.first().part).plainText(), QStringLiteral("Keep format"));
        QCOMPARE(back.shapes.first().part->assets.size(), 2);
        QVERIFY2(IO::writeXlsxFile(back, output, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(output);
    }
    void themeTextDefaultsAreFrozenIncludingTransparency()
    {
        Workbook source; source.addSheet(QStringLiteral("Source"));
        auto theme = Ooxml::parseXml(IO::defaultThemeXml()); QVERIFY(theme);
        auto *elements = theme->child(a, u"themeElements"); QVERIFY(elements);
        elements->child(a, u"fontScheme")->child(a, u"minorFont")->child(a, u"latin")->setAttribute({}, QStringLiteral("typeface"), QStringLiteral("Source Font"));
        elements->child(a, u"clrScheme")->child(a, u"accent1")->child(a, u"srgbClr")->setAttribute({}, QStringLiteral("val"), QStringLiteral("123456"));
        source.source.themeXml = Ooxml::serializeDocument(*theme);
        Drawing::Doc doc = Drawing::Doc::create(QStringLiteral("rect"), true); QString error;
        QVERIFY(doc.apply({{QStringLiteral("text"), QStringLiteral("Native text")}}, nullptr, &error));
        auto part = std::make_shared<Drawing::Part>(*doc.part()); part->tree = doc.part()->tree->clone();
        auto style = std::make_shared<Ooxml::XmlElement>(xdr, QStringLiteral("style"));
        for (const auto name : {u"lnRef", u"fillRef", u"effectRef"})
            style->appendElement(a, QString::fromUtf16(name)).setAttribute({}, QStringLiteral("idx"), QStringLiteral("0"))
                .appendElement(a, QStringLiteral("schemeClr")).setAttribute({}, QStringLiteral("val"), QStringLiteral("accent1"));
        auto *ref = &style->appendElement(a, QStringLiteral("fontRef"));
        ref->setAttribute({}, QStringLiteral("idx"), QStringLiteral("minor"));
        part->tree->insertElementBefore(style, {u"txBody", u"extLst"});
        ref->appendElement(a, QStringLiteral("schemeClr")).setAttribute({}, QStringLiteral("val"), QStringLiteral("accent1"))
            .appendElement(a, QStringLiteral("alpha")).setAttribute({}, QStringLiteral("val"), QStringLiteral("50000"));
        ShapeSpec shape; shape.part = part; shape.widthPx = 200; shape.heightPx = 100;
        const auto bytes = IO::shapePackage(source, shape, &error); QVERIFY2(!bytes.isEmpty(), qPrintable(error));
        const auto package = Ooxml::Package::fromData(bytes); QVERIFY(package);
        const auto anchor = package->xml(QStringLiteral("shape.xml")); QVERIFY(anchor);
        const auto *defaults = anchor->descendant(a, u"defRPr"); QVERIFY(defaults);
        QCOMPARE(defaults->child(a, u"latin")->attr(u"typeface"), QStringLiteral("Source Font"));
        const auto *color = defaults->child(a, u"solidFill")->child(a, u"srgbClr"); QVERIFY(color);
        QCOMPARE(color->attr(u"val"), QStringLiteral("123456"));
        QVERIFY(qAbs(color->child(a, u"alpha")->attr(u"val").toInt() - 50000) < 200);
    }
    void connectionsAreDetachedAndMalformedFragmentsRefused()
    {
        QTemporaryDir dir; Workbook source; QString error;
        QVERIFY(IO::readXlsxFile(saveInput(dir), &source, &error));
        const auto bytes = IO::shapePackage(source, source.shapes.last(), &error); QVERIFY2(!bytes.isEmpty(), qPrintable(error));
        const auto imported = IO::shapeFromPackage(bytes, &error); QVERIFY2(imported.has_value(), qPrintable(error));
        QVERIFY(!imported->part->tree->descendant(a, u"stCxn")); QVERIFY(!imported->part->tree->descendant(a, u"endCxn"));
        QCOMPARE(imported->heightPx, 0.0); QVERIFY(imported->widthPx > 0);
        const auto package = Ooxml::Package::fromData(bytes); QVERIFY(package);
        auto anchor = package->xml(QStringLiteral("shape.xml"));
        anchor->appendElement(anchor->child(xdr, u"cxnSp")->clone());
        Ooxml::PackageWriter writer;
        writer.addXmlPart(QStringLiteral("shape.xml"), *anchor, package->contentType(QStringLiteral("shape.xml")));
        writer.addPart(QStringLiteral("shape.json"), package->data(QStringLiteral("shape.json")), QStringLiteral("application/json"));
        QVERIFY(!IO::shapeFromPackage(writer.toZip(), &error)); QVERIFY(!error.isEmpty());
        auto broken = source.shapes.first(); auto part = std::make_shared<Drawing::Part>(*broken.part);
        part->assets.remove(QStringLiteral("photo")); broken.part = part;
        QVERIFY(IO::shapePackage(source, broken, &error).isEmpty()); QVERIFY(!error.isEmpty());
        QVERIFY(!IO::shapeFromPackage(QByteArrayLiteral("not a shape"), &error));
    }
};
QTEST_GUILESS_MAIN(ShapePackageTest)
#include "tst_calc_shape_package.moc"
