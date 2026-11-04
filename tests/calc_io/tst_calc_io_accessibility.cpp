// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_bridge.h"
#include "xlsx_inventory.h"
#include "xlsx_drawing_info.h"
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
};
QTEST_MAIN(CalcIoAccessibilityTest)
#include "tst_calc_io_accessibility.moc"
