// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_bridge.h"
#include "xlsx_inventory.h"
#include "xlsx_drawing_info.h"
#include "xlsx_accessibility_edit.h"
#include "calc_io_schema.h"
#include "m69_fixtures.h"
#include "chart_data.h"
#include "structure.h"
#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QtTest>
using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;
namespace Ooxml = QindaOffice::Ooxml;
namespace {
QByteArray picture()
{
    QImage image(2, 2, QImage::Format_RGB32);
    image.fill(Qt::white);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}
Workbook nativeBook()
{
    Workbook book;
    book.addSheet(QStringLiteral("Data"));
    book.setCellInput(0, {0, 0}, QStringLiteral("Region"));
    book.setCellInput(0, {0, 1}, QStringLiteral("Sales"));
    book.setCellInput(0, {1, 0}, QStringLiteral("North"));
    book.setCellInput(0, {1, 1}, QStringLiteral("10"));
    book.setCellInput(0, {2, 0}, QStringLiteral("South"));
    book.setCellInput(0, {2, 1}, QStringLiteral("20"));
    const CellRange range{{0, 0}, {2, 1}};
    auto chart = makeChart(book, QStringLiteral("column.clustered"), 0, range,
        guessChartLayout(book, 0, range, QStringLiteral("column.clustered")), QStringLiteral("Sales"), 5, 0);
    chart.info = {QStringLiteral("Sales comparison"), QStringLiteral("Regional sales"), QStringLiteral("South has twice the sales of North."), false, true, false};
    book.charts.append(chart);
    ImageSpec image;
    image.bytes = QSharedPointer<const QByteArray>::create(picture());
    image.anchorRow = 3;
    image.anchorCol = 5;
    image.widthPx = image.heightPx = 20;
    image.info = {QStringLiteral("Regional map"), QStringLiteral("Regions & offices"), QString::fromUtf8("A map: North < South; café.\nTwo offices."), false, true, false};
    book.images.append(image);
    image.anchorRow = 5;
    image.info = {QStringLiteral("Border"), {}, {}, true, true, false};
    book.images.append(image);
    return book;
}
ExcelWorkbook retainedBook(bool brokenFallback = false, bool legacy = false)
{
    ExcelWorkbook fixture;
    ExcelSheet sheet(QStringLiteral("Data"), QByteArrayLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"));
    sheet.afterData = legacy ? QByteArrayLiteral("<legacyDrawing r:id=\"drawing\"/>") : QByteArrayLiteral("<drawing r:id=\"drawing\"/>");
    sheet.rels = {{QStringLiteral("drawing"), officeRel(legacy ? "vmlDrawing" : "drawing"), QStringLiteral("odd/objects.xml")}};
    QByteArray drawing;
    if (legacy) drawing = QByteArrayLiteral("<xml xmlns:z=\"urn:schemas-microsoft-com:vml\">\n  <z:shape id=\"_x0000_s1025\" title=\"Original\" alt=\"Old description\" style=\"width:24pt;height:12pt\"/>\n</xml>");
    else {
        const auto shape = [&](int id) {
            auto nv = QStringLiteral("<xdr:nvSpPr><xdr:cNvPr id=\"%1\" name=\"Shape %1\"/><xdr:cNvSpPr/></xdr:nvSpPr>").arg(id).toUtf8();
            if (id == 3 && brokenFallback) nv.clear();
            return QByteArrayLiteral("<xdr:twoCellAnchor><xdr:from><xdr:col>0</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>0</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from>"
                "<xdr:to><xdr:col>3</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>4</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:to><xdr:sp>") + nv
                + QByteArrayLiteral("<xdr:spPr><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></xdr:spPr></xdr:sp><xdr:clientData/></xdr:twoCellAnchor>");
        };
        drawing = QByteArrayLiteral("<xdr:wsDr xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
            "xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"><mc:AlternateContent><mc:Choice xmlns:a14=\"http://schemas.microsoft.com/office/drawing/2010/main\" Requires=\"a14\">")
            + shape(2) + QByteArrayLiteral("</mc:Choice><mc:Fallback>") + shape(3) + QByteArrayLiteral("</mc:Fallback></mc:AlternateContent></xdr:wsDr>");
    }
    fixture.sheets = {sheet};
    fixture.parts.append({QStringLiteral("odd/objects.xml"), drawing,
        legacy ? QStringLiteral("application/vnd.openxmlformats-officedocument.vmlDrawing") : QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"), {}});
    fixture.parts.append({QStringLiteral("assets/opaque.bin"), QByteArray::fromHex("00ff736f75726365"), QStringLiteral("application/octet-stream"), {}});
    return fixture;
}
}
class CalcIoAccessibilityTest : public QObject {
    Q_OBJECT
private slots:
    void groupMetadataNeverComesFromItsFirstMember()
    {
        const auto group = Ooxml::parseXml(QByteArrayLiteral(
            "<xdr:grpSp xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\">"
            "<xdr:pic><xdr:nvPicPr><xdr:cNvPr id=\"2\" name=\"Child\" descr=\"Only the child\"/>"
            "</xdr:nvPicPr></xdr:pic></xdr:grpSp>"));
        QVERIFY(group);
        QVERIFY(IO::readDrawingInfo(*group).description.isEmpty());
        QVERIFY(!IO::applyObjectDrawingInfo(*group, {QStringLiteral("Group"), {}, QStringLiteral("Wrong target")}));
        QCOMPARE(group->descendant(QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing"), u"cNvPr")->attr(u"descr"), QStringLiteral("Only the child"));
    }
    void nativePicturesAndChartsKeepAltTextAndDecorativeState()
    {
        auto book = nativeBook();
        QTemporaryDir dir;
        QString error;
        const auto path = dir.filePath(QStringLiteral("native.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook back;
        QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
        QCOMPARE(back.images.size(), 2);
        QCOMPARE(back.charts.size(), 1);
        for (int i = 0; i < 2; ++i) {
            QVERIFY(back.images.at(i).info == book.images.at(i).info);
            QCOMPARE(*back.images.at(i).bytes, *book.images.at(i).bytes);
            QVERIFY(!back.images.at(i).sourceSheet.isEmpty());
            QVERIFY(back.images.at(i).sourceObject >= 0);
        }
        QVERIFY(back.charts.first().info == book.charts.first().info);
        const auto inventory = IO::workbookInventory(back);
        QCOMPARE(inventory.sheets.first().drawingObjects.first().description, book.charts.first().info.description);
        QVERIFY(inventory.sheets.first().drawingObjects.last().decorative);
        applyStructureEdit(back, {StructureOp::InsertRows, 0, 1, 2});
        const auto moved = dir.filePath(QStringLiteral("moved.xlsx"));
        QVERIFY2(IO::writeXlsxFile(back, moved, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(moved);
        Workbook again;
        QVERIFY2(IO::readXlsxFile(moved, &again, &error), qPrintable(error));
        QCOMPARE(again.images.first().anchorRow, 5);
        QVERIFY(again.images.first().info == book.images.first().info);
        QVERIFY(again.charts.first().info == book.charts.first().info);
    }
    void chartSheetMetadataEditsPreserveOtherExtensionsAndChartBytes()
    {
        auto fixture = chartBook();
        const auto nv = QByteArrayLiteral("<xdr:cNvPr id=\"2\" name=\"Chart 1\" title=\"Old title\" descr=\"Old description\">"
            "<a:extLst><a:ext uri=\"{C183D7F6-B498-43B3-948B-1728B52AA6E4}\">"
            "<adec:decorative xmlns:adec=\"http://schemas.microsoft.com/office/drawing/2017/decorative\" val=\"1\"/>"
            "</a:ext><a:ext uri=\"urn:keep\"><q:future xmlns:q=\"urn:keep\" value=\"original\"/></a:ext></a:extLst></xdr:cNvPr>");
        for (auto &part : fixture.parts) if (part.name == QLatin1String("xl/drawings/drawing1.xml"))
            part.data.replace(QByteArrayLiteral("<xdr:cNvPr id=\"2\" name=\"Chart 1\"/>"), nv);
        QTemporaryDir dir;
        const auto source = dir.filePath(QStringLiteral("source.xlsx"));
        QFile file(source);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(fixture.build());
        file.close();
        Workbook book;
        QString error;
        QVERIFY2(IO::readXlsxFile(source, &book, &error), qPrintable(error));
        QCOMPARE(book.charts.size(), 1);
        QVERIFY(book.charts.first().info.decorative);
        QCOMPARE(book.charts.first().info.title, QStringLiteral("Old title"));
        const auto original = Ooxml::Package::load(source);
        const auto chartBytes = original->data(book.charts.first().part->sourcePart);
        auto &info = book.charts.first().info;
        info.title.clear();
        info.description = QStringLiteral("Regional sales, North 10 and South 20.");
        info.decorative = false;
        info.edited = true;
        const auto saved = dir.filePath(QStringLiteral("edited.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, saved, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(saved);
        Workbook back;
        QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
        QVERIFY(!back.charts.first().info.decorative);
        QVERIFY(back.charts.first().info.title.isEmpty());
        QCOMPARE(back.charts.first().info.description, info.description);
        const auto package = Ooxml::Package::load(saved);
        QCOMPARE(package->data(back.charts.first().part->sourcePart), chartBytes);
        bool extension = false;
        for (const auto &name : package->partNames()) {
            if (!name.endsWith(QLatin1String(".xml"))) continue;
            const auto tree = package->xml(name);
            if (tree && tree->descendant(QStringLiteral("urn:keep"), u"future")) extension = true;
        }
        QVERIFY(extension);
        // Moving away from the source drawing must generate the same metadata.
        back.charts.first().sheet = 0;
        QVERIFY(removeSheet(back, 1));
        const auto floating = dir.filePath(QStringLiteral("floating.xlsx"));
        QVERIFY2(IO::writeXlsxFile(back, floating, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(floating);
        Workbook floatingBook;
        QVERIFY2(IO::readXlsxFile(floating, &floatingBook, &error), qPrintable(error));
        QCOMPARE(floatingBook.charts.size(), 1);
        QCOMPARE(floatingBook.charts.first().info.description, info.description);
        floatingBook.addSheet(QStringLiteral("New chart sheet"));
        const int chartSheet = floatingBook.sheetCount() - 1;
        floatingBook.sheetAt(chartSheet).setChartSheet(true);
        floatingBook.charts.first().sheet = chartSheet;
        const auto newSheet = dir.filePath(QStringLiteral("new-chart-sheet.xlsx"));
        QVERIFY2(IO::writeXlsxFile(floatingBook, newSheet, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(newSheet);
        Workbook newBook;
        QVERIFY2(IO::readXlsxFile(newSheet, &newBook, &error), qPrintable(error));
        QCOMPARE(newBook.charts.size(), 1);
        QCOMPARE(newBook.charts.first().info.description, info.description);
    }
    void oldRecoveryMetadataHydratesAfterStructuralEdits()
    {
        auto book = nativeBook();
        QTemporaryDir dir;
        QString error;
        const auto path = dir.filePath(QStringLiteral("hydrate.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook back;
        QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
        applyStructureEdit(back, {StructureOp::InsertRows, 0, 1, 2});
        for (auto &image : back.images) {
            image.info = drawingInfoFromJson({});
            image.sourceSheet.clear();
            image.sourceObject = -1;
        }
        back.charts.first().info = drawingInfoFromJson({});
        QStringList warnings;
        IO::hydrateDrawingInfo(&back, &warnings);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('\n'))));
        for (int i = 0; i < 2; ++i) QVERIFY(back.images.at(i).info == book.images.at(i).info);
        QVERIFY(back.charts.first().info == book.charts.first().info);
        back.images.first().info.description = QStringLiteral("A recovered edit");
        back.images.first().info.edited = true;
        IO::hydrateDrawingInfo(&back);
        QCOMPARE(back.images.first().info.description, QStringLiteral("A recovered edit"));
    }
    void worksheetChartMetadataEditsPatchTheCarriedAnchor()
    {
        auto book = nativeBook();
        QTemporaryDir dir;
        QString error;
        const auto path = dir.filePath(QStringLiteral("source.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook back;
        QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
        const auto source = Ooxml::Package::load(path);
        const auto originalChart = source->data(back.charts.first().part->sourcePart);
        auto &info = back.charts.first().info;
        info.description.clear();
        info.title.clear();
        info.decorative = true;
        info.edited = true;
        const auto edited = dir.filePath(QStringLiteral("edited.xlsx"));
        QVERIFY2(IO::writeXlsxFile(back, edited, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(edited);
        Workbook again;
        QVERIFY2(IO::readXlsxFile(edited, &again, &error), qPrintable(error));
        QVERIFY(again.charts.first().info.decorative);
        QVERIFY(again.charts.first().info.description.isEmpty());
        QVERIFY(again.charts.first().info.title.isEmpty());
        const auto saved = Ooxml::Package::load(edited);
        QCOMPARE(saved->data(again.charts.first().part->sourcePart), originalChart);
        // Inventory reads the current metadata even before the next save.
        const auto inventory = IO::workbookInventory(back);
        QVERIFY(inventory.sheets.first().drawingObjects.first().decorative);
        QVERIFY(inventory.sheets.first().drawingObjects.first().description.isEmpty());
    }
    void ambiguousRecoveredPicturesRemainUnknown()
    {
        auto book = nativeBook();
        book.images.last().anchorRow = book.images.first().anchorRow;
        QTemporaryDir dir;
        QString error;
        const auto path = dir.filePath(QStringLiteral("ambiguous.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook back;
        QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
        for (auto &image : back.images) {
            image.info = drawingInfoFromJson({});
            image.sourceSheet.clear();
            image.sourceObject = -1;
        }
        QStringList warnings;
        IO::hydrateDrawingInfo(&back, &warnings);
        QVERIFY(!warnings.isEmpty());
        QVERIFY(!back.images.first().info.initialized);
        QVERIFY(!back.images.last().info.initialized);
        QVERIFY(back.images.first().info.description.isEmpty());
    }
    void retainedEditsPatchBothRepresentationsAndKeepOtherPartBytes()
    {
        QTemporaryDir dir;
        const auto source = dir.filePath(QStringLiteral("source.xlsx"));
        QFile file(source);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(retainedBook().build());
        file.close();
        Workbook book;
        QString error;
        QVERIFY2(IO::readXlsxFile(source, &book, &error), qPrintable(error));
        const auto inventory = IO::workbookInventory(book);
        QCOMPARE(inventory.sheets.first().drawingObjects.size(), 1);
        const auto object = inventory.sheets.first().drawingObjects.first();
        const auto before = Ooxml::Package::fromData(book.source.carried);
        const DrawingInfo info{{}, QStringLiteral("A & B"), QStringLiteral("A < B: an explanatory comparison."), true};
        QCOMPARE(IO::setObjectDrawingInfo(book, 0, object.key, info), QString());
        const auto after = Ooxml::Package::fromData(book.source.carried);
        QVERIFY(after);
        for (const auto &name : before->partNames()) if (name != object.sourcePart) QCOMPARE(after->data(name), before->data(name));
        int descriptions = 0;
        std::function<void(const Ooxml::XmlElement &)> inspect = [&](const auto &node) {
            if (node.name == QLatin1String("cNvPr")) {
                QCOMPARE(node.attr(u"descr"), info.description);
                QCOMPARE(node.attr(u"title"), info.title);
                QVERIFY(IO::readDrawingInfo(node).decorative);
                ++descriptions;
            }
            for (const auto *child : node.elements()) inspect(*child);
        };
        inspect(*after->xml(object.sourcePart));
        QCOMPARE(descriptions, 2);
        const auto saved = dir.filePath(QStringLiteral("edited.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, saved, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(saved);
        Workbook back;
        QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
        const auto result = IO::workbookInventory(back).sheets.first().drawingObjects.first();
        QCOMPARE(result.description, info.description);
        QVERIFY(result.decorative);
    }
    void retainedFailuresAreAtomicAndLegacyPrefixIsPreserved()
    {
        QTemporaryDir dir;
        const auto read = [&](const ExcelWorkbook &fixture, Workbook *book) {
            const auto path = dir.filePath(QStringLiteral("test.xlsx"));
            QFile file(path);
            if (!file.open(QIODevice::WriteOnly)) return false;
            file.write(fixture.build());
            file.close();
            return IO::readXlsxFile(path, book);
        };
        Workbook broken;
        QVERIFY(read(retainedBook(true), &broken));
        const auto key = IO::workbookInventory(broken).sheets.first().drawingObjects.first().key;
        const auto original = broken.source.carried;
        QVERIFY(!IO::setObjectDrawingInfo(broken, 0, key, {{}, {}, QStringLiteral("New")}).isEmpty());
        QCOMPARE(broken.source.carried, original);
        Workbook legacy;
        QVERIFY(read(retainedBook(false, true), &legacy));
        const auto object = IO::workbookInventory(legacy).sheets.first().drawingObjects.first();
        const auto legacySource = legacy.source.carried;
        auto protection = legacy.sheetAt(0).protection();
        protection.enabled = protection.objects = true;
        legacy.sheetAt(0).setProtection(protection);
        QVERIFY(!IO::setObjectDrawingInfo(legacy, 0, object.key, {{}, {}, QStringLiteral("Blocked")}).isEmpty());
        QCOMPARE(legacy.source.carried, legacySource);
        protection.objects = false;
        legacy.sheetAt(0).setProtection(protection);
        QVERIFY(!IO::setObjectDrawingInfo(legacy, 0, object.key, {{}, {}, {}, true}).isEmpty());
        QCOMPARE(legacy.source.carried, legacySource);
        QCOMPARE(IO::setObjectDrawingInfo(legacy, 0, object.key, {{}, QStringLiteral("A title"), QStringLiteral("Office & map")}), QString());
        const auto package = Ooxml::Package::fromData(legacy.source.carried);
        const auto bytes = package->data(object.sourcePart);
        QVERIFY(bytes.contains("<z:shape"));
        QVERIFY(bytes.contains("style=\"width:24pt;height:12pt\""));
        const auto result = IO::workbookInventory(legacy).sheets.first().drawingObjects.first();
        QCOMPARE(result.title, QStringLiteral("A title"));
        QCOMPARE(result.description, QStringLiteral("Office & map"));
        const auto saved = dir.filePath(QStringLiteral("legacy-edited.xlsx"));
        QString error;
        QVERIFY2(IO::writeXlsxFile(legacy, saved, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(saved);
        Workbook back;
        QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
        const auto objects = IO::workbookInventory(back).sheets.first().drawingObjects;
        QCOMPARE(objects.size(), 1);
        QCOMPARE(objects.first().description, QStringLiteral("Office & map"));
    }
    void legacyGroupsKeepMembersMediaAndDescriptionsWhenMergedWithNotes()
    {
        auto fixture = retainedBook(false, true);
        auto &part = fixture.parts.first();
        part.data = QByteArrayLiteral(
            "<xml xmlns:z=\"urn:schemas-microsoft-com:vml\" xmlns:k=\"urn:schemas-microsoft-com:office:office\">\n"
            "<z:shapetype id=\"mapType\" coordsize=\"21600,21600\"/>\n"
            "<z:group id=\"_x0000_s1024\" title=\"Map group\" alt=\"Original group\" style=\"width:24pt;height:12pt\">\n"
            " <z:shape id=\"_x0000_s1025\" type=\"#mapType\" alt=\"_x0000_s1025\" k:spid=\"_x0000_s1025\" data-owner=\"_x0000_s1025\">"
            "<z:imagedata k:relid=\"picture\"/></z:shape>\n"
            " <z:rect id=\"_x0000_s1026\" alt=\"Border\"/>\n"
            "</z:group>\n</xml>");
        part.rels = {{QStringLiteral("picture"), officeRel("image"), QStringLiteral("assets/map.png")}};
        fixture.parts.append({QStringLiteral("assets/map.png"), picture(), QStringLiteral("image/png"), {}});
        QTemporaryDir dir;
        const auto source = dir.filePath(QStringLiteral("group.xlsx"));
        QFile file(source);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(fixture.build());
        file.close();
        Workbook book;
        QString error;
        QVERIFY2(IO::readXlsxFile(source, &book, &error), qPrintable(error));
        const auto objects = IO::workbookInventory(book).sheets.first().drawingObjects;
        QCOMPARE(objects.size(), 3);
        QCOMPARE(IO::setObjectDrawingInfo(book, 0, objects.first().key,
            {{}, QStringLiteral("Map group"), QStringLiteral("Map & border; shape _x0000_s1024")}), QString());
        book.sheetAt(0).setCommentAt({1, 0}, {QStringLiteral("Owner"), QStringLiteral("Keep this note")});
        const auto saved = dir.filePath(QStringLiteral("group-saved.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, saved, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(saved);
        Workbook back;
        QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
        const auto result = IO::workbookInventory(back).sheets.first().drawingObjects;
        QCOMPARE(result.size(), 3);
        QCOMPARE(result.at(0).description, QStringLiteral("Map & border; shape _x0000_s1024"));
        QCOMPARE(result.at(1).description, QStringLiteral("_x0000_s1025"));
        QCOMPARE(result.at(2).description, QStringLiteral("Border"));
        QCOMPARE(result.at(1).parentKey, result.first().key);
        QVERIFY(back.sheetAt(0).commentAt({1, 0}));
        const auto package = Ooxml::Package::load(saved);
        const auto xml = package->xml(result.first().sourcePart);
        QVERIFY(xml);
        const auto *group = xml->child(QStringLiteral("urn:schemas-microsoft-com:vml"), u"group");
        QVERIFY(group);
        const auto *shape = group->child(QStringLiteral("urn:schemas-microsoft-com:vml"), u"shape");
        QVERIFY(shape);
        QVERIFY(group->attr(u"id") != QStringLiteral("_x0000_s1024"));
        QVERIFY(shape->attr(u"id") != QStringLiteral("_x0000_s1025"));
        QCOMPARE(shape->attribute(QStringLiteral("urn:schemas-microsoft-com:office:office"), u"spid"), shape->attr(u"id"));
        QCOMPARE(shape->attr(u"data-owner"), QStringLiteral("_x0000_s1025"));
        QCOMPARE(shape->attr(u"type"), QStringLiteral("#mapType"));
        QVERIFY(xml->child(QStringLiteral("urn:schemas-microsoft-com:vml"), u"shapetype"));
        const auto *image = shape->child(QStringLiteral("urn:schemas-microsoft-com:vml"), u"imagedata");
        QVERIFY(image);
        const auto rel = package->relationship(result.first().sourcePart,
            image->attribute(QStringLiteral("urn:schemas-microsoft-com:office:office"), u"relid"));
        QVERIFY(rel);
        QCOMPARE(package->data(package->targetPart(result.first().sourcePart, *rel)), picture());
        const auto bytes = package->data(result.first().sourcePart);
        QVERIFY(bytes.contains("<z:group"));
        QVERIFY(bytes.contains("style=\"width:24pt;height:12pt\""));
    }
};
QTEST_MAIN(CalcIoAccessibilityTest)
#include "tst_calc_io_accessibility.moc"
