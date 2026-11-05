// SPDX-License-Identifier: GPL-3.0-or-later
#include "ooxml_geometry.h"
#include <QtTest>
#include <cmath>
using namespace QindaOffice::Ooxml::Geometry;
class OoxmlGeometryTest : public QObject {
    Q_OBJECT
private slots:
    void everyNativePresetHasFiniteGeometry()
    {
        const auto names = presetNames(); QCOMPARE(names.size(), 187);
        for (const auto &name : names) for (const QSizeF size : {QSizeF(200, 100), QSizeF(100, 200), QSizeF(1, 1)}) {
            const auto outline = presetOutline(name, QRectF(QPointF(13, 17), size));
            QVERIFY2(!outline.isEmpty(), qPrintable(name)); QVERIFY2(!outline.layers.isEmpty(), qPrintable(name));
            for (const auto &layer : outline.layers) for (int i = 0; i < layer.path.elementCount(); ++i) {
                const auto point = layer.path.elementAt(i);
                QVERIFY2(std::isfinite(point.x) && std::isfinite(point.y), qPrintable(name));
            }
            if (outline.textBounds) QVERIFY2(std::isfinite(outline.textBounds->width()) && std::isfinite(outline.textBounds->height()), qPrintable(name));
        }
        QVERIFY(presetOutline(QStringLiteral("unknown"), QRectF(0, 0, 200, 100)).isEmpty());
    }
    void nativeDefaultsAdjustmentsHolesAndTextBounds()
    {
        const QRectF box(0, 0, 200, 100);
        QCOMPARE(textRect(QStringLiteral("diamond"), box), QRectF(50, 25, 100, 50));
        const auto donut = presetOutline(QStringLiteral("donut"), box);
        QVERIFY(!donut.fill.contains(box.center())); QVERIFY(donut.fill.contains(QPointF(15, 50)));
        const auto square = presetOutline(QStringLiteral("roundRect"), box, {{QStringLiteral("adj"), 0}});
        const auto rounded = presetOutline(QStringLiteral("roundRect"), box, {{QStringLiteral("adj"), 50000}});
        QVERIFY(square.fill.contains(QPointF(1, 1))); QVERIFY(!rounded.fill.contains(QPointF(1, 1)));
        QVERIFY(presetDefaults(QStringLiteral("roundRect")).contains({QStringLiteral("adj"), 16667}));
        const auto cube = presetOutline(QStringLiteral("cube"), box);
        QCOMPARE(cube.layers.size(), 4); QCOMPARE(cube.layers[1].fill, PathFill::DarkenLess);
        QCOMPARE(cube.layers[2].fill, PathFill::LightenLess); QVERIFY(!cube.layers[0].stroke);
        QCOMPARE(cube.layers[3].fill, PathFill::None); QVERIFY(cube.layers[3].stroke);
        const auto line = presetOutline(QStringLiteral("lineInv"), box).stroke;
        QCOMPARE(line.pointAtPercent(0), box.bottomLeft()); QCOMPARE(line.pointAtPercent(1), box.topRight());
    }
    void customArcsStretchInTheirOriginalCoordinateSpace()
    {
        const QString xml = QStringLiteral(
            "<a:custGeom xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\">"
            "<a:gdLst><a:gd name=\"dx\" fmla=\"cat2 50000 25000 50000\"/><a:gd name=\"dy\" fmla=\"sat2 25000 25000 50000\"/>"
            "<a:gd name=\"x\" fmla=\"+- 50000 dx 0\"/><a:gd name=\"y\" fmla=\"+- 50000 dy 0\"/></a:gdLst>"
            "<a:rect l=\"wd4\" t=\"hd4\" r=\"w\" b=\"h\"/><a:pathLst><a:path w=\"100000\" h=\"100000\" fill=\"none\">"
            "<a:moveTo><a:pt x=\"x\" y=\"y\"/></a:moveTo><a:arcTo wR=\"50000\" hR=\"25000\" stAng=\"2700000\" swAng=\"5400000\"/>"
            "</a:path></a:pathLst></a:custGeom>");
        const auto outline = customOutline(xml, QRectF(0, 0, 200, 100)); QVERIFY(!outline.isEmpty());
        QVERIFY(QLineF(outline.stroke.pointAtPercent(1), QPointF(55.27864, 72.36068)).length() < .05);
        QCOMPARE(outline.textBounds.value(), QRectF(50, 25, 150, 75));
        auto bad = xml; bad.replace(QStringLiteral("cat2 50000"), QStringLiteral("unknown 50000"));
        QVERIFY(customOutline(bad, QRectF(0, 0, 200, 100)).isEmpty());
    }
    void customCoordinatesDistinguishEmusFromPathUnits()
    {
        const QString xml = QStringLiteral(
            "<a:custGeom xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\">"
            "<a:rect l=\"12700\" t=\"0\" r=\"927100\" b=\"127000\"/><a:pathLst>"
            "<a:path fill=\"none\"><a:moveTo><a:pt x=\"0\" y=\"0\"/></a:moveTo><a:lnTo><a:pt x=\"914400\" y=\"0\"/></a:lnTo></a:path>"
            "<a:path w=\"100\" h=\"100\" fill=\"none\"><a:moveTo><a:pt x=\"0\" y=\"0\"/></a:moveTo><a:lnTo><a:pt x=\"w\" y=\"h\"/></a:lnTo></a:path>"
            "</a:pathLst></a:custGeom>");
        for (const QSizeF size : {QSizeF(200, 100), QSizeF(400, 200)}) {
            const auto outline = customOutline(xml, QRectF(QPointF(10, 20), size));
            QCOMPARE(outline.layers.size(), 2);
            QCOMPARE(outline.layers[0].path.pointAtPercent(1), QPointF(82, 20)); // one inch, independent of frame
            QCOMPARE(outline.layers[1].path.pointAtPercent(1), QPointF(10 + size.width(), 20 + size.height()));
            QCOMPARE(outline.textBounds.value(), QRectF(11, 20, 72, 10));
        }
    }
};
QTEST_GUILESS_MAIN(OoxmlGeometryTest)
#include "tst_ooxml_geometry.moc"
