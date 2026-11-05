// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_inventory.h"
#include "xlsx_bridge.h"
#include "calc_io_schema.h"
#include "carry_fixtures.h"
#include "structure.h"
#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QtTest>
using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;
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
QByteArray pic(int id)
{
    return QStringLiteral("<xdr:pic><xdr:nvPicPr><xdr:cNvPr id=\"%1\" name=\"Picture %1\" descr=\"Inventory picture\"/>"
        "<xdr:cNvPicPr/></xdr:nvPicPr><xdr:blipFill><a:blip r:embed=\"image\"/><a:stretch><a:fillRect/>"
        "</a:stretch></xdr:blipFill><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"95250\" cy=\"95250\"/>"
        "</a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></xdr:spPr></xdr:pic>").arg(id).toUtf8();
}
QByteArray anchored(const QByteArray &object, int row)
{
    return QByteArrayLiteral("<xdr:twoCellAnchor>") + anchorCells(0, row, 3, row + 4)
        + object + QByteArrayLiteral("<xdr:clientData/></xdr:twoCellAnchor>");
}
ExcelWorkbook groupedBook()
{
    ExcelWorkbook fixture;
    ExcelSheet sheet;
    sheet.name = QStringLiteral("Objects");
    sheet.afterData = QByteArrayLiteral("<drawing r:id=\"drawing\"/>");
    sheet.rels = {{QStringLiteral("drawing"), officeRel("drawing"), QStringLiteral("odd/nested/objects.xml")}};
    const auto group = QByteArrayLiteral("<xdr:grpSp><xdr:nvGrpSpPr><xdr:cNvPr id=\"1\" name=\"Group\"/><xdr:cNvGrpSpPr/>"
        "</xdr:nvGrpSpPr><xdr:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"95250\" cy=\"95250\"/>"
        "<a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"95250\" cy=\"95250\"/></a:xfrm></xdr:grpSpPr>")
        + pic(2) + pic(3) + QByteArrayLiteral("</xdr:grpSp>");
    const auto alternate = QByteArrayLiteral("<mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\">"
        "<mc:Choice xmlns:a14=\"http://schemas.microsoft.com/office/drawing/2010/main\" Requires=\"a14\">")
        + anchored(pic(4), 5) + QByteArrayLiteral("</mc:Choice><mc:Fallback>") + anchored(pic(5), 5)
        + QByteArrayLiteral("</mc:Fallback></mc:AlternateContent>");
    const auto connector = QByteArrayLiteral("<xdr:cxnSp><xdr:nvCxnSpPr><xdr:cNvPr id=\"6\" name=\"Connector\"/>"
        "<xdr:cNvCxnSpPr/></xdr:nvCxnSpPr><xdr:spPr><a:prstGeom prst=\"line\"><a:avLst/>"
        "</a:prstGeom></xdr:spPr></xdr:cxnSp>");
    auto root = drawingRoot();
    root.replace(QByteArrayLiteral("<xdr:wsDr "), QByteArrayLiteral("<xdr:wsDr xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "));
    fixture.parts.append({QStringLiteral("odd/nested/objects.xml"), xmlHead() + root + anchored(group, 0)
        + alternate + anchored(connector, 10) + QByteArrayLiteral("</xdr:wsDr>"),
        QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"),
        {{QStringLiteral("image"), officeRel("image"), QStringLiteral("assets/pixel.png")}}});
    fixture.parts.append({QStringLiteral("assets/pixel.png"), picture(), QStringLiteral("image/png"), {}});
    fixture.sheets = {sheet};
    return fixture;
}
bool readFixture(const ExcelWorkbook &fixture, const QString &path, Workbook *book, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    file.write(fixture.build());
    file.close();
    return IO::readXlsxFile(path, book, error);
}
}
class CalcIoInventoryTest : public QObject {
    Q_OBJECT
private slots:
    void sparseCellsFormattingAndConversations()
    {
        Workbook book;
        book.addSheet(QStringLiteral("Data"));
        book.setCellInput(0, {0, 0}, QStringLiteral("7"));
        book.setCellInput(0, {0, 1}, QStringLiteral("=\"\""));
        book.setCellInput(0, {1, 0}, QStringLiteral("hello"));
        book.setCellInput(0, {2, 0}, QStringLiteral("=HSTACK(\"x\",\"y\")"));
        CellStyle style;
        style.bold = true;
        book.sheetAt(0).setStyleIdAt({7, 4}, book.addStyle(style));
        book.sheetAt(0).addMerge({{9, 6}, {10, 7}});
        TableSpec table;
        table.name = QStringLiteral("DataTable");
        table.range = {{0, 0}, {1, 1}};
        book.sheetAt(0).setTables({table});
        PivotTable pivot;
        pivot.name = QStringLiteral("KeptPivot");
        pivot.extent = {{0, 9}, {3, 10}};
        book.sheetAt(0).mutablePivots().append(pivot);
        CommentThreads threads;
        const auto person = makeCommentPerson(QStringLiteral("Owner"));
        QString root;
        QCOMPARE(addCommentThread(&threads, {4, 2}, person, QStringLiteral("Review"), &root), QString());
        QCOMPARE(replyToComment(&threads, root, person, QStringLiteral("Reply")), QString());
        book.sheetAt(0).setThreadedComments(threads);
        book.sheetAt(0).setCommentAt({4, 2}, {QStringLiteral("Proxy"), QStringLiteral("Compatibility note")});
        book.sheetAt(0).setCommentAt({4, 3}, {QStringLiteral("Owner"), QStringLiteral("A note")});
        ImageSpec image;
        image.bytes = QSharedPointer<const QByteArray>::create(picture());
        image.anchorRow = image.anchorCol = 200;
        book.images.append(image);
        ChartSpec chart;
        book.charts.append(chart);
        const auto inventory = IO::workbookInventory(book);
        QCOMPARE(inventory.sheets.size(), 1);
        const auto &s = inventory.sheets.first();
        QCOMPARE(s.cells.value, 5);
        QCOMPARE(s.formulas.value, 2);
        QCOMPARE(s.tables.value, 1);
        QCOMPARE(s.pivots.value, 1);
        QCOMPARE(s.comments.value, 1);
        QCOMPARE(s.notes.value, 1);
        QCOMPARE(s.charts.value, 1);
        QCOMPARE(s.images.value, 1);
        QCOMPARE(s.objects.value, 2);
        QCOMPARE(s.lastCell, (CellAddr{10, 10})); // bounding corner K11; objects do not extend it
        QVERIFY(s.objects.complete && s.comments.complete);
        book.sheetAt(0).setColumnStyleId(2, book.addStyle(style));
        QCOMPARE(IO::workbookInventory(book).sheets.first().lastCell.row, Sheet::kMaxRows - 1);
    }
    void controlsAndCommentProxiesAreCountedOnce()
    {
        QTemporaryDir dir;
        Workbook book;
        QString error;
        QVERIFY2(readFixture(sheetPartsBook(), dir.filePath(QStringLiteral("review.xlsx")), &book, &error), qPrintable(error));
        const auto inventory = IO::workbookInventory(book);
        const auto &s = inventory.sheets.first();
        QCOMPARE(s.cells.value, 2);
        QCOMPARE(s.comments.value, 1);
        QCOMPARE(s.notes.value, 0);
        QCOMPARE(s.formControls.value, 1);
        QCOMPARE(s.objects.value, 1); // worksheet + VML + DrawingML describe one control
        QVERIFY(s.formControls.complete && s.objects.complete);
        applyStructureEdit(book, {StructureOp::InsertRows, 0, 0, 2});
        const auto moved = IO::workbookInventory(book);
        QCOMPARE(moved.sheets.first().objects.value, 1);
        QCOMPARE(moved.sheets.first().drawingObjects.first().cell.row, 4);
    }
    void groupedPicturesStayWholeAndFallbacksDoNotDoubleCount()
    {
        QTemporaryDir dir;
        Workbook book;
        QString error;
        QVERIFY2(readFixture(groupedBook(), dir.filePath(QStringLiteral("groups.xlsx")), &book, &error), qPrintable(error));
        QVERIFY(book.images.isEmpty()); // a group must not become its last picture
        QCOMPARE(book.shapes.size(), 1); // the separate connector is now editable
        QCOMPARE(book.sheetAt(0).source().modelledObjects, QList<int>{2});
        const auto inventory = IO::workbookInventory(book);
        QCOMPARE(inventory.sheets.first().objects.value, 3); // group, one alternate, connector
        QCOMPARE(inventory.sheets.first().images.value, 3); // two grouped pictures plus one alternate
        QCOMPARE(inventory.sheets.first().drawingObjects.size(), 5);
        const QString path = dir.filePath(QStringLiteral("saved.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook back;
        QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
        QCOMPARE(IO::workbookInventory(back).sheets.first().images.value, 3);
        QCOMPARE(IO::workbookInventory(back).sheets.first().objects.value, 3);
        applyStructureEdit(book, {StructureOp::RemoveRows, 0, 0, 20});
        // Opaque anchors disappear with their retained source range. The
        // editable connector follows the shared native placement contract:
        // both removed markers land on the first surviving row.
        QCOMPARE(IO::workbookInventory(book).sheets.first().objects.value, 1);
        QCOMPARE(book.shapes.first().anchorRow, 0); QCOMPARE(book.shapes.first().endRow, 0);
        const auto collapsed = dir.filePath(QStringLiteral("collapsed.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, collapsed, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(collapsed);
        Workbook again; QVERIFY2(IO::readXlsxFile(collapsed, &again, &error), qPrintable(error));
        QCOMPARE(IO::workbookInventory(again).sheets.first().objects.value, 1);
    }
    void connectionsFollowOwnershipAndTheCurrentModel()
    {
        auto fixture = groupedBook();
        fixture.workbookRels = {{QStringLiteral("connections"), officeRel("connections"), QStringLiteral("odd/connections.xml")}};
        fixture.parts.append({QStringLiteral("odd/connections.xml"), xmlHead() + QByteArrayLiteral(
            "<connections xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
            "<connection id=\"1\" name=\"Managed\" type=\"6\"/><connection id=\"2\" name=\"Power Query\" type=\"1\"/>"
            "</connections>"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.connections+xml"), {}});
        Workbook book;
        book.addSheet(QStringLiteral("New"));
        book.source.carried = fixture.build();
        book.source.textConnections = {1}; // the model removed source connection 1
        TextQuery query;
        query.id = 3;
        book.textQueries.append(query);
        const auto inventory = IO::workbookInventory(book);
        QCOMPARE(inventory.connections.value, 2);
        QVERIFY(inventory.connections.complete);
        book.source.carried = QByteArrayLiteral("not an OPC package");
        const auto broken = IO::workbookInventory(book);
        QCOMPARE(broken.connections.value, 1);
        QVERIFY(!broken.connections.complete);
        QVERIFY(!broken.warnings.isEmpty());
    }
    void unreadableDrawingDoesNotReportAnExactZero()
    {
        auto fixture = groupedBook();
        for (auto &part : fixture.parts) if (part.name == QLatin1String("odd/nested/objects.xml")) part.data = QByteArrayLiteral("<broken");
        Workbook book;
        book.addSheet(QStringLiteral("Objects"));
        auto source = book.sheetAt(0).source();
        source.part = QStringLiteral("xl/worksheets/sheet1.xml");
        book.sheetAt(0).setSource(source);
        book.source.carried = fixture.build();
        const auto inventory = IO::workbookInventory(book);
        QVERIFY(!inventory.sheets.first().objects.complete);
        QVERIFY(!inventory.sheets.first().images.complete);
        QVERIFY(!inventory.sheets.first().warnings.isEmpty());
    }
    void legacyGroupsCountOnceAndUnknownAnchorBodiesArePartial()
    {
        ExcelWorkbook fixture;
        ExcelSheet sheet;
        sheet.name = QStringLiteral("Legacy");
        sheet.afterData = QByteArrayLiteral("<drawing r:id=\"d\"/><legacyDrawing r:id=\"v\"/>");
        sheet.rels = {{QStringLiteral("d"), officeRel("drawing"), QStringLiteral("unusual/d.xml")},
            {QStringLiteral("v"), officeRel("vmlDrawing"), QStringLiteral("unusual/v.vml")}};
        fixture.sheets = {sheet};
        fixture.parts.append({QStringLiteral("unusual/v.vml"), QByteArrayLiteral(
            "<xml xmlns:v=\"urn:schemas-microsoft-com:vml\"><v:group id=\"g\"><v:image id=\"a\" alt=\"Map\"/>"
            "<v:rect id=\"b\"/></v:group></xml>"), QStringLiteral("application/vnd.openxmlformats-officedocument.vmlDrawing"), {}});
        fixture.parts.append({QStringLiteral("unusual/d.xml"), xmlHead() + drawingRoot()
            + anchored(QByteArrayLiteral("<future:object xmlns:future=\"urn:future\"/>"), 0) + QByteArrayLiteral("</xdr:wsDr>"),
            QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"), {}});
        QTemporaryDir dir;
        Workbook book;
        QString error;
        QVERIFY2(readFixture(fixture, dir.filePath(QStringLiteral("vml.xlsx")), &book, &error), qPrintable(error));
        const auto inventory = IO::workbookInventory(book);
        const auto &s = inventory.sheets.first();
        QCOMPARE(s.objects.value, 1);
        QCOMPARE(s.images.value, 1);
        QCOMPARE(s.drawingObjects.size(), 3);
        QVERIFY(!s.objects.complete);
        QCOMPARE(s.drawingObjects.at(1).description, QStringLiteral("Map"));
        QCOMPARE(s.drawingObjects.at(1).parentKey, s.drawingObjects.first().key);
    }
};
QTEST_MAIN(CalcIoInventoryTest)
#include "tst_calc_io_inventory.moc"
