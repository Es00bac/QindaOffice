// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_order.h"
#include "drawing_anchor_json.h"
#include "workbook.h"
#include <QtTest>
using namespace QindaOffice::Calc;
class DrawingOrderTest : public QObject {
    Q_OBJECT
private slots:
    void addingAnotherTypeDoesNotShiftLegacyOrder()
    {
        Workbook book; book.addSheet(QStringLiteral("Sheet"));
        ChartSpec chart; book.charts.append(chart);
        const auto before = drawingZOrder(chart, DrawingObject::Kind::Chart);
        ImageSpec image; image.zOrder = nextDrawingZOrder(book, 0); book.images.append(image);
        QCOMPARE(drawingZOrder(book.charts.first(), DrawingObject::Kind::Chart), before);
        QCOMPARE(orderedDrawings(book, 0).last().anchor->id, image.id);
        ShapeSpec shape; shape.zOrder = nextDrawingZOrder(book, 0); book.shapes.append(shape);
        QCOMPARE(orderedDrawings(book, 0).last().anchor->id, shape.id);
    }
    void mixedSourceOrderAndNewObjects()
    {
        Workbook book; book.addSheet(QStringLiteral("First")); book.addSheet(QStringLiteral("Second"));
        ImageSpec picture; picture.sourceObject = 3;
        ShapeSpec shape; shape.sourceObject = 0;
        ChartSpec chart; chart.sourceObject = 2; chart.hidden = true;
        book.images.append(picture); book.shapes.append(shape); book.charts.append(chart);
        ShapeSpec other; other.sheet = 1; book.shapes.append(other);
        const auto ordered = orderedDrawings(book, 0); QCOMPARE(ordered.size(), 3);
        QCOMPARE(ordered[0].anchor->id, shape.id); QCOMPARE(ordered[1].anchor->id, chart.id); QCOMPARE(ordered[2].anchor->id, picture.id);
        QCOMPARE(ordered[0].kind, DrawingObject::Kind::Shape); QCOMPARE(ordered[2].kind, DrawingObject::Kind::Picture);
        ShapeSpec latest; latest.zOrder = nextDrawingZOrder(book, 0); book.shapes.append(latest);
        ImageSpec last; last.zOrder = nextDrawingZOrder(book, 0); book.images.append(last);
        const auto result = orderedDrawings(book, 0);
        QCOMPARE(result[3].anchor->id, latest.id); QCOMPARE(result.last().anchor->id, last.id);
        QCOMPARE(orderedDrawings(book, 1).size(), 1);
    }
    void explicitOrderAndRecoveryKeepSourceIdentity()
    {
        Workbook book; book.addSheet(QStringLiteral("Sheet"));
        ShapeSpec first, second; first.sourceObject = 7; second.sourceObject = 2;
        first.zOrder = 10; second.zOrder = 20; book.shapes = {first, second};
        QCOMPARE(orderedDrawings(book, 0).first().anchor->id, first.id);
        const auto restored = drawingAnchorFromJson(drawingAnchorToJson(first));
        QCOMPARE(restored.zOrder, qint64(10)); QCOMPARE(restored.sourceObject, 7); QCOMPARE(restored.id, first.id);
        auto legacy = drawingAnchorToJson(first); legacy.remove(QStringLiteral("zOrder"));
        QCOMPARE(drawingAnchorFromJson(legacy).zOrder, qint64(-1));
    }
};
QTEST_GUILESS_MAIN(DrawingOrderTest)
#include "tst_calc_drawing_order.moc"
