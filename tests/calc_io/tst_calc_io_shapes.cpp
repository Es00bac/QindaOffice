// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_bridge.h"
#include "drawing_doc.h"
#include "drawing_geometry.h"
#include "drawing_order.h"
#include "chart_data.h"
#include "xlsx_picture.h"
#include "structure.h"
#include "structure_cells.h"
#include "calc_io_schema.h"
#include "shape_fixture.h"
#include "xlsx_inventory.h"
#include "xlsx_accessibility_edit.h"
#include <QFile>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>
using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;
namespace Drawing = QindaOffice::Drawing;
namespace Ooxml = QindaOffice::Ooxml;
using namespace QindaOffice::Test::ShapeFixture;
class CalcIoShapesTest : public QObject {
    Q_OBJECT
private slots:
    void legacyObjectsUseTheSameTypeOrderOnSave()
    {
        Workbook book; book.addSheet(QStringLiteral("Sheet"));
        book.setCellInput(0, {0, 0}, QStringLiteral("1")); book.setCellInput(0, {1, 0}, QStringLiteral("2"));
        ImageSpec image; image.bytes = QSharedPointer<const QByteArray>::create(PictureFixture::picture());
        image.widthPx = 100; image.heightPx = 50; book.images.append(image);
        auto chart = makeChart(book, QStringLiteral("column.clustered"), 0, {{0, 0}, {1, 0}}, {}, {}, 0, 0);
        book.charts.append(chart);
        ShapeSpec shape; shape.part = Drawing::Doc::create(QStringLiteral("rect")).part();
        shape.widthPx = 100; shape.heightPx = 50; book.shapes.append(shape);
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("legacy-order.xlsx")); QString error;
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        const auto package = Ooxml::Package::load(path); QVERIFY(package);
        const auto drawing = package->xml(QStringLiteral("xl/drawings/drawing1.xml")); QVERIFY(drawing);
        const auto objects = drawing->elements(); QCOMPARE(objects.size(), 3);
        QVERIFY(objects[0]->child(xdr, u"pic")); QVERIFY(objects[1]->child(xdr, u"graphicFrame")); QVERIFY(objects[2]->child(xdr, u"sp"));
    }
    void pictureIdsKeepTheUnsignedDrawingMlRange()
    {
        ImageSpec image; image.widthPx = 100; image.heightPx = 50;
        const auto anchor = Ooxml::parseXml(IO::pictureAnchorXml(QStringLiteral("rId1"), 4294967294u, image, QRectF(0, 0, 100, 50)));
        QVERIFY(anchor); QCOMPARE(anchor->descendant(xdr, u"cNvPr")->attr(u"id"), QStringLiteral("4294967294"));
        Ooxml::XmlElement root(xdr, QStringLiteral("wsDr")); root.appendElement(anchor);
        if (schemaValidationAvailable()) {
            const auto errors = validateXmlPart(Ooxml::serializeDocument(root), QStringLiteral("dml-spreadsheetDrawing.xsd"));
            QVERIFY2(errors.isEmpty(), qPrintable(errors));
        }
    }
    void mixedStackingSurvivesNewAndCarriedChartSaves()
    {
        QTemporaryDir dir; Workbook book; QString error;
        QVERIFY2(IO::readXlsxFile(saveInput(dir), &book, &error), qPrintable(error));
        book.shapes[0].zOrder = 30; book.shapes[1].zOrder = 10; book.images[0].zOrder = 20;
        book.setCellInput(0, {0, 0}, QStringLiteral("1")); book.setCellInput(0, {1, 0}, QStringLiteral("2"));
        auto chart = makeChart(book, QStringLiteral("column.clustered"), 0, {{0, 0}, {1, 0}}, {}, QStringLiteral("Stack chart"), 2, 2);
        chart.zOrder = 15; book.charts.append(chart);
        ShapeSpec added; added.part = Drawing::Doc::create(QStringLiteral("ellipse")).part(); added.widthPx = 80; added.heightPx = 40;
        added.zOrder = nextDrawingZOrder(book, 0); book.shapes.append(added);
        const auto path = dir.filePath(QStringLiteral("stacked.xlsx"));
        for (int pass = 0; pass < 2; ++pass) {
            QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
            const auto package = Ooxml::Package::load(path); QVERIFY(package);
            const auto tree = package->xml(QStringLiteral("xl/drawings/drawing1.xml")); QVERIFY(tree);
            const auto objects = tree->elements(); QCOMPARE(objects.size(), 5);
            QCOMPARE(objects.first()->descendant(xdr, u"cNvPr")->attr(u"id"), QStringLiteral("43"));
            QVERIFY(objects[pass == 0 ? 1 : 4]->child(xdr, u"graphicFrame"));
            QCOMPARE(connection(*tree, u"stCxn")->attr(u"id"), QStringLiteral("42"));
            QCOMPARE(connection(*tree, u"endCxn")->attr(u"id"), QStringLiteral("1"));
            Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
            const auto ordered = orderedDrawings(back, 0); QCOMPARE(ordered.size(), 5);
            QCOMPARE(ordered[pass == 0 ? 1 : 4].kind, DrawingObject::Kind::Chart);
            book = std::move(back);
            book.charts.first().zOrder = nextDrawingZOrder(book, 0);
        }
    }
    void importedRichShapeAndConnectionsSurvive()
    {
        QTemporaryDir dir; auto path = saveInput(dir); QVERIFY(!path.isEmpty()); QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook book; QString error; QVERIFY2(IO::readXlsxFile(path, &book, &error), qPrintable(error));
        QCOMPARE(book.shapes.size(), 2); QCOMPARE(book.images.size(), 1);
        QCOMPARE(Drawing::Doc(book.shapes[0].part).plainText(), QStringLiteral("Keep format"));
        QCOMPARE(book.shapes[0].rotation, 30.0); QVERIFY(!book.shapes[0].locked);
        QCOMPARE(book.shapes[1].heightPx, 0.0);
        Drawing::Doc doc(book.shapes[0].part);
        QVERIFY(doc.apply({{QStringLiteral("text"), QStringLiteral("Keep formatting")}}, nullptr, &error)); book.shapes[0].part = doc.part();
        for (int pass = 0; pass < 2; ++pass) {
            path = dir.filePath(QStringLiteral("saved%1.xlsx").arg(pass));
            QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
            const auto package = Ooxml::Package::load(path); QVERIFY(package);
            const auto tree = package->xml(QStringLiteral("xl/drawings/drawing1.xml")); QVERIFY(tree);
            QCOMPARE(tree->elements().size(), 3);
            QCOMPARE(tree->elements()[0]->descendant(xdr, u"cNvPr")->attr(u"id"), QStringLiteral("42"));
            QCOMPARE(tree->elements()[1]->descendant(xdr, u"cNvPr")->attr(u"id"), QStringLiteral("1"));
            QCOMPARE(connection(*tree, u"stCxn")->attr(u"id"), QStringLiteral("42"));
            QCOMPARE(connection(*tree, u"endCxn")->attr(u"id"), QStringLiteral("1"));
            const auto *shape = tree->elements()[0];
            QCOMPARE(shape->descendant(a, u"spLocks")->attr(u"noMove"), QStringLiteral("1"));
            QCOMPARE(shape->descendant(a, u"rPr")->attr(u"lang"), QStringLiteral("fr-FR"));
            QCOMPARE(shape->descendant(a, u"xfrm")->child(a, u"off")->attr(u"x"), QStringLiteral("777"));
            const auto id = shape->descendant(a, u"blip")->attribute(r, u"embed");
            const auto rel = package->relationship(QStringLiteral("xl/drawings/drawing1.xml"), id); QVERIFY(rel);
            QCOMPARE(package->data(package->targetPart(QStringLiteral("xl/drawings/drawing1.xml"), *rel)), PictureFixture::picture());
            Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
            QCOMPARE(Drawing::Doc(back.shapes[0].part).plainText(), QStringLiteral("Keep formatting"));
            book = std::move(back);
        }
    }
    void movesDeletionAndNewObjectsDoNotRetargetConnectors()
    {
        QTemporaryDir dir; Workbook book; QString error;
        QVERIFY2(IO::readXlsxFile(saveInput(dir), &book, &error), qPrintable(error));
        book.addSheet(QStringLiteral("Destination"));
        book.shapes[0].sheet = 1; book.shapes[1].sheet = 1;
        ShapeSpec added; added.part = Drawing::Doc::create(QStringLiteral("ellipse")).part();
        added.widthPx = 80; added.heightPx = 40; book.shapes.append(added);
        const auto path = dir.filePath(QStringLiteral("move.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
        QCOMPARE(back.shapes.size(), 3);
        const ShapeSpec *connector = nullptr, *target = nullptr;
        for (const auto &shape : back.shapes) if (shape.sheet == 1) {
            if (shape.part->tree->name == u"cxnSp") connector = &shape; else target = &shape;
        }
        QVERIFY(connector && target);
        QCOMPARE(connection(*connector->part->tree, u"stCxn")->attr(u"id"), target->part->tree->descendant(xdr, u"cNvPr")->attr(u"id"));
        QVERIFY(!connection(*connector->part->tree, u"endCxn")); // picture stayed on the original sheet
        back.shapes.removeIf([](const ShapeSpec &shape) { return shape.part->tree->name != u"cxnSp"; });
        const auto deleted = dir.filePath(QStringLiteral("deleted.xlsx"));
        QVERIFY2(IO::writeXlsxFile(back, deleted, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(deleted);
        Workbook final; QVERIFY2(IO::readXlsxFile(deleted, &final, &error), qPrintable(error));
        QCOMPARE(final.shapes.size(), 1); QVERIFY(!connection(*final.shapes[0].part->tree, u"stCxn"));
    }
    void placementFollowsStructuralEdits()
    {
        Workbook book; book.addSheet(QStringLiteral("Source")); book.addSheet(QStringLiteral("Target"));
        ShapeSpec shape; shape.part = Drawing::Doc::create(QStringLiteral("rect")).part();
        shape.placement = DrawingAnchor::Placement::MoveAndSize;
        shape.anchorRow = 3; shape.anchorCol = 2; shape.endRow = 8; shape.endCol = 5; book.shapes.append(shape);
        applyStructureEdit(book, {StructureOp::InsertRows, 0, 2, 3});
        QCOMPARE(book.shapes[0].anchorRow, 6); QCOMPARE(book.shapes[0].endRow, 11);
        CellMove move{0, {{6, 2}, {6, 2}}, {10, 4}, 1};
        QVERIFY(cellMoveRefusal(book, move).isEmpty()); applyCellMove(book, move);
        QCOMPARE(book.shapes[0].sheet, 1); QCOMPARE(book.shapes[0].anchorRow, 10); QCOMPARE(book.shapes[0].endRow, 15);
        QVERIFY(insertSheetAt(book, 0, QStringLiteral("Before"))); QCOMPARE(book.shapes[0].sheet, 2);
        QVERIFY(moveSheet(book, 2, 0)); QCOMPARE(book.shapes[0].sheet, 0);
        QVERIFY(removeSheet(book, 0)); QVERIFY(book.shapes.isEmpty());
    }
    void editableShapesStayInAccessibilityInventory()
    {
        QTemporaryDir dir; Workbook book; QString error;
        QVERIFY2(IO::readXlsxFile(saveInput(dir), &book, &error), qPrintable(error));
        const auto inventory = IO::workbookInventory(book);
        QCOMPARE(inventory.sheets[0].objects.value, 3);
        const auto id = book.shapes[0].id;
        const auto key = QStringLiteral("shape:") + id.toString(QUuid::WithoutBraces);
        const auto &items = inventory.sheets[0].drawingObjects;
        const auto item = std::find_if(items.cbegin(), items.cend(), [&](const auto &object) { return object.key == key; });
        QVERIFY(item != items.cend()); QCOMPARE(item->modelIndex, 0); QCOMPARE(item->kind, IO::InventoryObject::Kind::Shape);
        QVERIFY(!item->sourcePart.isEmpty());
        DrawingInfo info; info.title = QStringLiteral("Process start"); info.description = QStringLiteral("Start of the workflow");
        QVERIFY(IO::setObjectDrawingInfo(book, 0, key, info).isEmpty());
        QCOMPARE(book.shapes[0].info.description, info.description);
        const auto path = dir.filePath(QStringLiteral("alt-text.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
        QCOMPARE(back.shapes[0].info.title, info.title); QCOMPARE(back.shapes[0].info.description, info.description);
        QCOMPARE(IO::workbookInventory(back).sheets[0].objects.value, 3);
        // Recovery from native XML can hydrate missing model metadata without
        // resurrecting the source copy or losing a newly authored shape.
        back.shapes[0].info = {}; back.shapes[0].info.initialized = false; IO::hydrateDrawingInfo(&back);
        QCOMPARE(back.shapes[0].info.description, info.description);
        back.shapes.removeAt(0); QCOMPARE(IO::workbookInventory(back).sheets[0].objects.value, 2);
    }
};
int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen"); QGuiApplication app(argc, argv);
    CalcIoShapesTest test; return QTest::qExec(&test, argc, argv);
}
#include "tst_calc_io_shapes.moc"
