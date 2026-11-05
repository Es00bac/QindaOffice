// SPDX-License-Identifier: GPL-3.0-or-later
#include "picture_package.h"
#include "xlsx_theme.h"
#include "xlsx_bridge.h"
#include "image_geometry.h"
#include "picture_fixture.h"
#include "calc_io_schema.h"
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>
using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;
using namespace QindaOffice::Test::PictureFixture;
namespace Ooxml = QindaOffice::Ooxml;

class PicturePackageTest : public QObject {
    Q_OBJECT
private slots:
    void sourceThemeStylesBecomeIndependentOfDestinationTheme()
    {
        auto source = fixture();
        source.themeXml = "<a:theme xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" name=\"Source\"><a:themeElements><a:clrScheme name=\"Source\"><a:accent1><a:srgbClr val=\"123456\"/></a:accent1><a:accent2><a:srgbClr val=\"ABCDEF\"/></a:accent2></a:clrScheme><a:fmtScheme name=\"Source\"><a:fillStyleLst><a:blipFill><a:blip r:embed=\"photo\"/><a:stretch><a:fillRect/></a:stretch></a:blipFill></a:fillStyleLst><a:lnStyleLst><a:ln w=\"12700\"><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill><a:prstDash val=\"dash\"/></a:ln></a:lnStyleLst><a:effectStyleLst><a:effectStyle><a:effectLst><a:outerShdw blurRad=\"10000\" dist=\"20000\" dir=\"2700000\"><a:schemeClr val=\"phClr\"/></a:outerShdw></a:effectLst></a:effectStyle></a:effectStyleLst></a:fmtScheme></a:themeElements></a:theme>";
        const QString a = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/main");
        const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
        auto tree = Ooxml::parseXml(source.parts[0].data); QVERIFY(tree);
        auto *pic = tree->children.first().element->child(xdr, u"pic"); QVERIFY(pic);
        auto *shape = pic->child(xdr, u"spPr");
        shape->removeChildren(a, u"ln"); shape->removeChildren(a, u"effectLst");
        shape->appendElement(a, QStringLiteral("ln")).setAttribute({}, QStringLiteral("w"), QStringLiteral("25400"));
        const auto style = Ooxml::parseXml("<xdr:style xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"><a:lnRef idx=\"1\"><a:schemeClr val=\"accent1\"/></a:lnRef><a:fillRef idx=\"1\"><a:schemeClr val=\"accent2\"/></a:fillRef><a:effectRef idx=\"1\"><a:schemeClr val=\"accent2\"/></a:effectRef><a:fontRef idx=\"minor\"><a:schemeClr val=\"accent1\"/></a:fontRef></xdr:style>");
        pic->appendElement(style); source.parts[0].data = Ooxml::serializeDocument(*tree);
        // Deliberately reuse the drawing's relationship id for DIFFERENT media.
        const auto themePicture = picture(Qt::green);
        source.parts.append({QStringLiteral("xl/theme/theme1.xml"), source.themeXml, QStringLiteral("application/vnd.openxmlformats-officedocument.theme+xml"),
            {{QStringLiteral("photo"), officeRel("image"), QStringLiteral("theme/assets/fill.png")}}});
        source.parts.append({QStringLiteral("theme/assets/fill.png"), themePicture, QStringLiteral("image/png"), {}});
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("source.xlsx")); QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly)); file.write(source.build()); file.close();
        Workbook book; QString error; QVERIFY2(IO::readXlsxFile(path, &book, &error), qPrintable(error));
        const auto capsule = IO::picturePackage(book, book.images.first(), &error); QVERIFY2(!capsule.isEmpty(), qPrintable(error));
        const auto package = Ooxml::Package::fromData(capsule, &error); QVERIFY(package);
        const auto drawing = package->xml(QStringLiteral("picture.xml")); QVERIFY(drawing);
        const auto *paint = drawing->child(xdr, u"pic")->child(xdr, u"spPr");
        QCOMPARE(paint->child(a, u"ln")->attr(u"w"), QStringLiteral("25400"));
        QCOMPARE(paint->child(a, u"ln")->descendant(a, u"srgbClr")->attr(u"val"), QStringLiteral("123456"));
        QCOMPARE(paint->child(a, u"ln")->child(a, u"prstDash")->attr(u"val"), QStringLiteral("dash"));
        QCOMPARE(paint->child(a, u"effectLst")->descendant(a, u"srgbClr")->attr(u"val"), QStringLiteral("ABCDEF"));
        const auto *blip = paint->child(a, u"blipFill")->child(a, u"blip");
        const auto relation = package->relationship(QStringLiteral("picture.xml"), blip->attribute(QString::fromUtf16(Ooxml::Ns::R), u"embed"));
        QVERIFY(relation); QCOMPARE(package->data(package->targetPart(QStringLiteral("picture.xml"), *relation)), themePicture);
        Workbook target; target.addSheet(QStringLiteral("Target"));
        auto prepared = IO::preparePictureImport(capsule, target.source, &error); QVERIFY2(prepared.has_value(), qPrintable(error));
        QVERIFY(setImageFrame(prepared->image, target.sheetAt(0), QRectF(100, 100, 200, 100)));
        target.source = prepared->source; target.images.append(prepared->image);
        QVERIFY2(IO::writeXlsxFile(target, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
    }

    void explicitThemeOwnerOverridesOldDrawingResources()
    {
        auto source = fixture();
        const QString a = QString::fromUtf16(Ooxml::Ns::A), r = QString::fromUtf16(Ooxml::Ns::R);
        const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
        auto tree = Ooxml::parseXml(source.parts[0].data); auto *pic = tree->children.first().element->child(xdr, u"pic");
        auto *shape = pic->child(xdr, u"spPr");
        for (const auto name : {u"solidFill", u"noFill", u"blipFill"}) shape->removeChildren(a, name);
        auto &style = pic->appendElement(xdr, QStringLiteral("style"));
        for (const auto name : {u"lnRef", u"fillRef", u"effectRef"})
            style.appendElement(a, QString::fromUtf16(name)).setAttribute({}, QStringLiteral("idx"), QStringView(name) == u"fillRef" ? QStringLiteral("1") : QStringLiteral("0"))
                .appendElement(a, QStringLiteral("schemeClr")).setAttribute({}, QStringLiteral("val"), QStringLiteral("accent1"));
        style.appendElement(a, QStringLiteral("fontRef")).setAttribute({}, QStringLiteral("idx"), QStringLiteral("minor"))
            .appendElement(a, QStringLiteral("schemeClr")).setAttribute({}, QStringLiteral("val"), QStringLiteral("dk1"));
        source.parts[0].data = Ooxml::serializeDocument(*tree);
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("picture.xlsx"));
        QFile file(path); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(source.build()); file.close();
        Workbook book; QString error; QVERIFY2(IO::readXlsxFile(path, &book, &error), qPrintable(error));
        const auto theme = Ooxml::parseXml(IO::defaultThemeXml());
        auto *fills = theme->child(a, u"themeElements")->child(a, u"fmtScheme")->child(a, u"fillStyleLst");
        auto fill = std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("blipFill"));
        fill->appendElement(a, QStringLiteral("blip")).setAttribute(r, QStringLiteral("embed"), QStringLiteral("photo"));
        fill->appendElement(a, QStringLiteral("stretch")).appendElement(a, QStringLiteral("fillRect"));
        fills->children[0].element = fill;
        Ooxml::PackageWriter resources; const auto part = QStringLiteral("theme.xml");
        resources.addXmlPart(part, *theme, QStringLiteral("application/vnd.openxmlformats-officedocument.theme+xml"));
        const auto changed = picture(Qt::red); resources.addPart(QStringLiteral("texture.png"), changed, QStringLiteral("image/png"));
        resources.addRelationshipWithId(part, QStringLiteral("photo"), officeRel("image"), QStringLiteral("texture.png"));
        const auto package = Ooxml::Package::fromEntries(resources.entries()); QVERIFY(package);
        QVERIFY2(IO::setDocumentTheme(book, Ooxml::serializeDocument(*theme), {package, part}, &error), qPrintable(error));
        const auto bytes = IO::picturePackage(book, book.images.first(), &error); QVERIFY2(!bytes.isEmpty(), qPrintable(error));
        const auto result = Ooxml::Package::fromData(bytes); QVERIFY(result);
        const auto root = result->xml(QStringLiteral("picture.xml"));
        const auto *paint = root->child(xdr, u"pic")->child(xdr, u"spPr")->child(a, u"blipFill"); QVERIFY(paint);
        const auto relation = result->relationship(QStringLiteral("picture.xml"), paint->child(a, u"blip")->attribute(r, u"embed")); QVERIFY(relation);
        QCOMPARE(result->data(result->targetPart(QStringLiteral("picture.xml"), *relation)), changed);
    }

    void selectedPictureOnlySurvivesAnotherWorkbook()
    {
        auto source = fixture();
        source.sheets[0].sheetData = "<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>PRIVATE CELL</t></is></c></row>";
        source.parts.append({QStringLiteral("private/data.xml"), QByteArrayLiteral("<secret>PRIVATE CUSTOM DATA</secret>"), QStringLiteral("application/xml"), {}});
        source.workbookRels.append({QStringLiteral("private"), officeRel("customXml"), QStringLiteral("private/data.xml")});
        QTemporaryDir dir; const QString input = dir.filePath(QStringLiteral("source.xlsx"));
        QFile file(input); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(source.build()); file.close();
        Workbook book; QString error; QVERIFY2(IO::readXlsxFile(input, &book, &error), qPrintable(error));
        auto spec = book.images[1];
        spec.cropLeft = 0.1; spec.rotation = 30; spec.info.description = QStringLiteral("Current alt text"); spec.info.edited = true;
        const auto capsule = IO::picturePackage(book, spec, &error); QVERIFY2(!capsule.isEmpty(), qPrintable(error));
        const auto package = Ooxml::Package::fromData(capsule, &error); QVERIFY(package);
        for (const auto &part : package->partNames()) {
            QVERIFY(!part.contains(u"workbook")); QVERIFY(!part.contains(u"sheet")); QVERIFY(!part.contains(u"private"));
            QVERIFY(!package->data(part).contains("PRIVATE CELL")); QVERIFY(!package->data(part).contains("PRIVATE CUSTOM DATA"));
        }
        const auto drawing = package->data(QStringLiteral("picture.xml"));
        QVERIFY(drawing.contains("outerShdw")); QVERIFY(drawing.contains("noCrop=\"1\"")); QVERIFY(drawing.contains("value=\"kept\""));
        QCOMPARE(drawing.count("<xdr:pic>"), 1);
        Workbook destination; destination.addSheet(QStringLiteral("Destination"));
        destination.source.title = QStringLiteral("Keep destination title");
        auto prepared = IO::preparePictureImport(capsule, destination.source, &error); QVERIFY2(prepared.has_value(), qPrintable(error));
        QCOMPARE(prepared->image.cropLeft, 0.1); QCOMPARE(prepared->image.rotation, 30.0);
        QCOMPARE(prepared->image.info.description, QStringLiteral("Current alt text"));
        QCOMPARE(*prepared->image.bytes, *spec.bytes);
        QCOMPARE(prepared->source.title, destination.source.title);
        const auto size = imageFrame(spec, book.sheetAt(0)).size();
        QVERIFY(setImageFrame(prepared->image, destination.sheetAt(0), QRectF(QPointF(170, 90), size)));
        destination.source = prepared->source; destination.images.append(prepared->image);
        destination.setCellInput(0, {0, 0}, QStringLiteral("Destination data"));
        const QString output = dir.filePath(QStringLiteral("destination.xlsx"));
        QVERIFY2(IO::writeXlsxFile(destination, output, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(output);
        Workbook back; QVERIFY2(IO::readXlsxFile(output, &back, &error), qPrintable(error));
        QCOMPARE(back.sheetCount(), 1); QCOMPARE(back.images.size(), 1);
        QCOMPARE(back.cellValue(0, 0, 0), Value(QStringLiteral("Destination data")));
        QCOMPARE(back.source.title, QStringLiteral("Keep destination title"));
        QCOMPARE(back.images[0].info.description, QStringLiteral("Current alt text"));
        QCOMPARE(back.images[0].rotation, 30.0); QCOMPARE(back.images[0].cropLeft, 0.1);
        const auto saved = Ooxml::Package::load(output, &error); QVERIFY(saved);
        const auto savedDrawing = saved->data(QStringLiteral("xl/drawings/drawing1.xml"));
        QVERIFY(savedDrawing.contains("outerShdw")); QVERIFY(savedDrawing.contains("value=\"kept\""));
        for (const auto &part : saved->partNames()) QVERIFY(!saved->data(part).contains("PRIVATE CUSTOM DATA"));
        // Import a second copy into a workbook already carrying its first copy.
        auto second = IO::preparePictureImport(capsule, back.source, &error); QVERIFY2(second.has_value(), qPrintable(error));
        QVERIFY(second->image.sourceSheet != back.images[0].sourceSheet);
        QVERIFY(setImageFrame(second->image, back.sheetAt(0), QRectF(QPointF(400, 250), size)));
        back.source = second->source; back.images.append(second->image);
        QVERIFY2(IO::writeXlsxFile(back, output, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(output);
        Workbook twice; QVERIFY2(IO::readXlsxFile(output, &twice, &error), qPrintable(error)); QCOMPARE(twice.images.size(), 2);
    }

    void rejectsDocumentReferencesWithoutChangingDestination()
    {
        auto source = fixture();
        source.parts[0].rels[1].external = false;
        source.parts[0].rels[1].target = QStringLiteral("xl/worksheets/sheet1.xml");
        QTemporaryDir dir; const QString path = dir.filePath(QStringLiteral("source.xlsx"));
        QFile file(path); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(source.build()); file.close();
        Workbook book; QString error; QVERIFY2(IO::readXlsxFile(path, &book, &error), qPrintable(error));
        QVERIFY(IO::picturePackage(book, book.images.first(), &error).isEmpty()); QVERIFY(!error.isEmpty());
        WorkbookSource destination; destination.title = QStringLiteral("Untouched"); const auto before = destination;
        QVERIFY(!IO::preparePictureImport(QByteArrayLiteral("not a picture package"), destination, &error));
        QVERIFY(destination == before);
    }
};
QTEST_GUILESS_MAIN(PicturePackageTest)
#include "tst_calc_picture_package.moc"
