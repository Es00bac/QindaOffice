// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_doc.h"
#include "drawing_text_edit.h"
#include "ooxml_namespaces.h"
#include "support/ooxml_schema.h"
#include <QGuiApplication>
#include <QPainter>
#include <QtTest>
using namespace QindaOffice;
namespace {
const QString a = QString::fromUtf16(Ooxml::Ns::A);
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
QString schemaErrors(const Drawing::Doc &doc)
{
    if (!Test::schemaValidationAvailable()) return {};
    Ooxml::XmlElement drawing(xdr, QStringLiteral("wsDr"));
    auto &anchor = drawing.appendElement(xdr, QStringLiteral("absoluteAnchor"));
    auto &position = anchor.appendElement(xdr, QStringLiteral("pos"));
    position.setAttribute({}, QStringLiteral("x"), QStringLiteral("0")); position.setAttribute({}, QStringLiteral("y"), QStringLiteral("0"));
    auto &size = anchor.appendElement(xdr, QStringLiteral("ext"));
    size.setAttribute({}, QStringLiteral("cx"), QStringLiteral("2540000")); size.setAttribute({}, QStringLiteral("cy"), QStringLiteral("1270000"));
    anchor.appendElement(doc.part()->tree->clone()); anchor.appendElement(xdr, QStringLiteral("clientData"));
    return Test::validateXmlPart(Ooxml::serializeDocument(drawing), QStringLiteral("dml-spreadsheetDrawing.xsd"));
}
class DrawingDocTest : public QObject {
    Q_OBJECT
private slots:
    void textEditsRetainNativeFormattingAndThemeReferences()
    {
        auto doc = Drawing::Doc::create(QStringLiteral("rect")); QVERIFY(doc.isValid());
        QString error; QVERIFY2(doc.apply({{QStringLiteral("text"), QStringLiteral("Alpha Beta")}}, nullptr, &error), qPrintable(error));
        const auto saved = doc.part(); const auto original = Ooxml::serializeFragment(*saved->tree);
        QVERIFY(doc.apply({{QStringLiteral("bold"), true}, {QStringLiteral("rangeStart"), 0}, {QStringLiteral("rangeEnd"), 5}}, nullptr, &error));
        QCOMPARE(Ooxml::serializeFragment(*saved->tree), original);
        auto text = doc.read().text;
        QCOMPARE(text.first().runs.first().fontFamily, Ooxml::defaultOfficeTheme().minorLatin);
        QCOMPARE(text.first().runs.size(), 2); QVERIFY(text.first().runs[0].bold); QVERIFY(!text.first().runs[1].bold);
        QVERIFY(Ooxml::serializeFragment(*doc.part()->tree).contains(QStringLiteral("schemeClr val=\"lt1\"")));
        QVERIFY(doc.apply({{QStringLiteral("text"), QStringLiteral("Alpha new Beta\nSecond line")}}, nullptr, &error));
        QCOMPARE(doc.plainText(), QStringLiteral("Alpha new Beta\nSecond line"));
        text = doc.read().text; QCOMPARE(text.size(), 2); QVERIFY(text[0].runs[0].bold); QVERIFY(!text[0].runs.last().bold);
        for (int i = 0; i < 30; ++i) QVERIFY(doc.apply({{QStringLiteral("text"), doc.plainText() + u'x'}}, nullptr, &error));
        QVERIFY(doc.read().text.last().runs.size() <= 2); // typing cannot leave a run per keystroke
        QVERIFY2(schemaErrors(doc).isEmpty(), qPrintable(schemaErrors(doc)));
    }
    void propertyEditsDoNotFlattenOtherSourceProperties()
    {
        auto seed = Drawing::Doc::create(QStringLiteral("roundRect"));
        auto part = std::make_shared<Drawing::Part>(*seed.part()); part->tree = seed.part()->tree->clone();
        auto *body = part->tree->child(xdr, u"txBody");
        auto *font = body->child(a, u"p")->child(a, u"r")->child(a, u"rPr");
        font->child(a, u"solidFill")->child(a, u"schemeClr")->appendElement(a, QStringLiteral("tint"))
            .setAttribute({}, QStringLiteral("val"), QStringLiteral("50000"));
        Drawing::Doc doc(part); QString error;
        QVERIFY(doc.apply({{QStringLiteral("text"), QStringLiteral("Theme linked")}, {QStringLiteral("italic"), true},
            {QStringLiteral("strokeWidth"), 3.0}, {QStringLiteral("marginLeft"), 10.0}}, nullptr, &error));
        const auto xml = Ooxml::serializeFragment(*doc.part()->tree);
        QVERIFY(xml.contains(QStringLiteral("tint val=\"50000\"")));
        QVERIFY(xml.contains(QStringLiteral("typeface=\"+mn-lt\"")));
        QVERIFY(xml.contains(QStringLiteral("schemeClr val=\"accent1\"")));
        QCOMPARE(doc.read().line.width, 3.0); QCOMPARE(doc.read().body.insetLeft, 10.0);
        const auto before = doc.part();
        QVERIFY(!doc.apply({{QStringLiteral("fontSize"), -4.0}, {QStringLiteral("text"), QStringLiteral("Must not replace")}}, nullptr, &error));
        QCOMPARE(doc.part(), before); QVERIFY(!error.isEmpty());
        QVERIFY(!doc.apply({{QStringLiteral("unexpectedColor"), QColor(Qt::red)}}, nullptr, &error)); QCOMPARE(doc.part(), before);
        QVERIFY(!doc.apply({{QStringLiteral("text"), QString(QChar(1))}}, nullptr, &error)); QCOMPARE(doc.part(), before);
        QVERIFY(!doc.apply({{QStringLiteral("fontFamily"), QString(QChar(0xd800))}}, nullptr, &error)); QCOMPARE(doc.part(), before);
        QVERIFY2(schemaErrors(doc).isEmpty(), qPrintable(schemaErrors(doc)));
    }
    void connectorAndThemePaintingUseNativeGeometry()
    {
        auto line = Drawing::Doc::create(QStringLiteral("line")); QVERIFY(line.isValid()); QString error;
        QVERIFY(line.apply({{QStringLiteral("endArrow"), QStringLiteral("triangle")}, {QStringLiteral("strokeWidth"), 2.0}}, nullptr, &error));
        QVERIFY(!line.apply({{QStringLiteral("text"), QStringLiteral("Invalid connector text")}}, nullptr, &error));
        QVERIFY2(schemaErrors(line).isEmpty(), qPrintable(schemaErrors(line)));
        auto doc = Drawing::Doc::create(QStringLiteral("ellipse"));
        Drawing::IO::ThemeContext theme; theme.theme = Ooxml::defaultOfficeTheme();
        theme.theme.colors[QStringLiteral("accent1")] = QColor(Qt::green);
        const auto original = Ooxml::serializeFragment(*doc.part()->tree);
        QImage image(320, 180, QImage::Format_ARGB32_Premultiplied); image.fill(Qt::white);
        { QPainter painter(&image); doc.paint(&painter, QRectF(20, 20, 220, 120), &theme); line.paint(&painter, QRectF(20, 160, 250, 0), &theme); }
        QCOMPARE(image.pixelColor(130, 80), QColor(Qt::green)); QCOMPARE(image.pixelColor(21, 21), QColor(Qt::white));
        QCOMPARE(Ooxml::serializeFragment(*doc.part()->tree), original);
        theme.theme.colors[QStringLiteral("accent1")] = QColor(Qt::red);
        QCOMPARE(doc.read(&theme).fill.plain, QColor(Qt::red));
        QVERIFY(!Drawing::Doc::create(QStringLiteral("notAShape")).isValid());
        QVERIFY(Ooxml::Geometry::presetNames().size() > 50);
    }
    void ordinaryOpenShapesAndMissingTextBodiesRemainEditable()
    {
        QString error;
        auto arc = Drawing::Doc::create(QStringLiteral("arc"));
        QVERIFY(arc.isValid()); QCOMPARE(arc.part()->tree->name, QStringLiteral("sp"));
        QVERIFY2(arc.apply({{QStringLiteral("text"), QStringLiteral("Arc caption")}}, nullptr, &error), qPrintable(error));
        QVERIFY2(schemaErrors(arc).isEmpty(), qPrintable(schemaErrors(arc)));
        auto rect = Drawing::Doc::create(QStringLiteral("rect"));
        auto imported = std::make_shared<Drawing::Part>(*rect.part()); imported->tree = rect.part()->tree->clone();
        imported->tree->children.removeIf([](const auto &node) { return node.element && node.element->name == u"txBody"; });
        Drawing::Doc missing(imported);
        QVERIFY2(missing.apply({{QStringLiteral("text"), QStringLiteral("New text")}}, nullptr, &error), qPrintable(error));
        QCOMPARE(missing.plainText(), QStringLiteral("New text"));
        QVERIFY2(schemaErrors(missing).isEmpty(), qPrintable(schemaErrors(missing)));
    }
};
} // namespace
int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen"); QGuiApplication app(argc, argv);
    DrawingDocTest test; return QTest::qExec(&test, argc, argv);
}
#include "tst_drawing_doc.moc"
