// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_doc.h"
#include "chart_ex.h"
#include "chart_paint.h"
#include "chart_paint_internal.h"
#include "chart_validate.h"
#include <QGuiApplication>
#include <QPainter>
#include <QtTest>

using namespace QindaOffice;
using namespace QindaOffice::Chart;
namespace {
NewChart sample(const QString &kind)
{
    NewChart chart; chart.kindId = kind; chart.title = kind; chart.legendPosition.clear();
    NewSeries series; series.name = QStringLiteral("Amounts"); series.values = {4, 8, 6};
    series.categories = {QStringLiteral("North"), QStringLiteral("East"), QStringLiteral("West")};
    if (kind == u"treemap" || kind == u"sunburst") series.outerLevels = {{QStringLiteral("Region"), QString(), QString()}};
    if (kind == u"waterfall") { series.values = {12, -3, 9}; chart.modern.totals = {0, 2}; }
    chart.modern.binCount = 2; chart.series = {series}; return chart;
}
QImage render(const Model &model)
{
    QImage image(480, 320, QImage::Format_RGB32); image.fill(Qt::white);
    QPainter painter(&image); paint(&painter, QRectF(0, 0, 480, 320), model); return image;
}
int topOfColor(const QImage &image, const std::function<bool(QColor)> &matches)
{
    for (int y = 0; y < image.height(); ++y) for (int x = 0; x < image.width(); ++x)
        if (matches(image.pixelColor(x, y))) return y;
    return image.height();
}
}

class ModernLabelsTest : public QObject {
    Q_OBJECT
private slots:
    void sourceLabelOverridesSurviveEdits();
    void visibleAndHiddenLabels();
    void boxStrokesAndPointInheritance();
    void funnelLegendMatchesStages();
};

void ModernLabelsTest::funnelLegendMatchesStages()
{
    auto model = readModel(*newChartSpace(sample(QStringLiteral("funnel"))));
    Paint::Env env; env.m = &model;
    auto entries = Paint::legendEntries(env); QCOMPARE(entries.size(), 3);
    for (int i = 0; i < entries.size(); ++i) QCOMPARE(entries[i].look.fill, automaticSeriesColor(model, i));
    PointFormat point; point.index = 1; point.shape.fill.kind = Fill::Kind::Solid; point.shape.fill.color = QColor(Qt::magenta);
    model.series[0].points.append(point); entries = Paint::legendEntries(env); QCOMPARE(entries[1].look.fill, QColor(Qt::magenta));
}

void ModernLabelsTest::sourceLabelOverridesSurviveEdits()
{
    // Native producer-shaped per-point format/hidden markup is independent
    // of the authoring path under test. Text runs are not needed in txPr.
    const auto labels = Ooxml::parseXml(R"(<cx:dataLabels xmlns:cx="http://schemas.microsoft.com/office/drawing/2014/chartex" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:q="urn:qinda:test" pos="outEnd"><cx:numFmt formatCode="0.0" sourceLinked="1"/><cx:txPr><a:bodyPr/><a:lstStyle/><a:p><a:pPr><a:defRPr sz="1100"><a:solidFill><a:srgbClr val="FF00FF"/></a:solidFill></a:defRPr></a:pPr></a:p></cx:txPr><cx:visibility value="1" categoryName="0" seriesName="0"/><cx:separator> / </cx:separator><cx:dataLabel idx="0" pos="inEnd"><cx:numFmt formatCode="$0.00" sourceLinked="0"/><cx:txPr><a:bodyPr/><a:lstStyle/><a:p><a:pPr><a:defRPr b="1"/></a:pPr></a:p></cx:txPr><cx:visibility categoryName="1"/></cx:dataLabel><cx:dataLabelHidden idx="1"/><cx:extLst><cx:ext uri="urn:qinda:test"><q:producer preserved="yes"/></cx:ext></cx:extLst></cx:dataLabels>)");
    QVERIFY(labels);
    auto tree = newChartSpace(sample(QStringLiteral("histogram")));
    Ex::put(*Ex::series(*tree, 0), QStringLiteral("dataLabels"), labels);
    Doc doc(*tree); const auto original = doc.model().series[0].labels;
    QVERIFY(original.format.numFmt.sourceLinked); QCOMPARE(original.format.text.color, QColor(Qt::magenta));
    QCOMPARE(original.points[0].format.numFmt.code, QStringLiteral("$0.00"));
    QVERIFY(original.points[0].format.showCategory); QVERIFY(original.points[0].format.showValue);
    QCOMPARE(original.points[0].format.text.bold, 1); QCOMPARE(original.points[0].format.text.color, QColor(Qt::magenta));
    QVERIFY(original.points[1].deleted);
    DataLabelOptions options; options.value = false; options.category = true; options.numberFormat = QStringLiteral("0.0"); options.position = QStringLiteral("ctr");
    QVERIFY(doc.setDataLabels(0, options));
    auto state = doc.model().series[0].labels;
    QVERIFY(state.format.numFmt.sourceLinked); QVERIFY(state.points[0].format.showCategory); QVERIFY(!state.points[0].format.showValue);
    QCOMPARE(state.points[0].format.numFmt.code, QStringLiteral("$0.00")); QVERIFY(state.points[1].deleted);
    QVERIFY(Ex::series(*doc.tree(), 0)->descendant(QStringLiteral("urn:qinda:test"), u"producer"));
    QMap<QString, Ooxml::XmlElementPtr> parts{{QStringLiteral("source"), tree}, {QStringLiteral("edited"), doc.tree()->clone()}};
    QVERIFY(doc.setDataLabels(0, std::nullopt)); QVERIFY(!doc.model().series[0].labels.anyShown());
    parts.insert(QStringLiteral("hidden"), doc.tree()->clone());
    QVERIFY(doc.setDataLabels(0, options)); QVERIFY(doc.model().series[0].labels.anyShown());
    QVERIFY(doc.model().series[0].labels.points[1].deleted);
    const auto before = Ooxml::serializeDocument(*doc.tree());
    options.percent = true; QVERIFY(!doc.setDataLabels(0, options)); QCOMPARE(Ooxml::serializeDocument(*doc.tree()), before);
    QVERIFY(!doc.setDataLabels(-2, std::nullopt));
    const auto errors = Test::validateCharts(parts); QVERIFY2(errors.isEmpty(), qPrintable(errors.values().join(u'\n')));
}

void ModernLabelsTest::visibleAndHiddenLabels()
{
    const QStringList kinds{QStringLiteral("histogram"), QStringLiteral("pareto"), QStringLiteral("waterfall"),
                            QStringLiteral("funnel"), QStringLiteral("treemap"), QStringLiteral("sunburst")};
    QImage contact(960, 320 * kinds.size(), QImage::Format_RGB32); contact.fill(Qt::white); QPainter painter(&contact);
    QMap<QString, Ooxml::XmlElementPtr> parts;
    for (int i = 0; i < kinds.size(); ++i) {
        Doc doc(newChartSpace(sample(kinds[i])));
        if (kinds[i] == u"funnel" || kinds[i] == u"treemap" || kinds[i] == u"sunburst") QVERIFY(doc.model().series[0].labels.anyShown());
        DataLabelOptions options; options.value = true; options.category = kinds[i] != u"funnel";
        options.separator = QStringLiteral("\n"); options.numberFormat = QStringLiteral("$0.00");
        if (kinds[i] == u"histogram" || kinds[i] == u"pareto" || kinds[i] == u"waterfall") options.position = QStringLiteral("outEnd");
        QVERIFY(doc.setDataLabels(0, options));
        const auto on = render(doc.model()); painter.drawImage(QPoint(0, i * 320), on);
        parts.insert(kinds[i] + QStringLiteral("-on"), doc.tree()->clone());
        QVERIFY(doc.setDataLabels(0, std::nullopt)); QVERIFY(!doc.model().series[0].labels.anyShown());
        const auto off = render(doc.model()); QVERIFY2(on != off, qPrintable(kinds[i])); painter.drawImage(QPoint(480, i * 320), off);
        parts.insert(kinds[i] + QStringLiteral("-off"), doc.tree()->clone());
    }
    painter.end(); const auto errors = Test::validateCharts(parts); QVERIFY2(errors.isEmpty(), qPrintable(errors.values().join(u'\n')));
    const QString dir = qEnvironmentVariable("QQO_GRAB_DIR");
    if (!dir.isEmpty()) { QDir().mkpath(dir); QVERIFY(contact.save(dir + QStringLiteral("/modern-labels.png"))); }
}

void ModernLabelsTest::boxStrokesAndPointInheritance()
{
    NewChart chart; chart.kindId = QStringLiteral("boxWhisker"); chart.legendPosition.clear();
    NewSeries series; series.values = {1, 2, 3, 4, 5, 6, 7, 8, 9}; chart.series = {series};
    Doc doc(newChartSpace(chart));
    Stroke stroke; stroke.kind = Stroke::Kind::Solid; stroke.color = Qt::red; stroke.width = 2;
    Fill point; point.kind = Fill::Kind::Solid; point.color = Qt::green;
    QVERIFY(doc.setSeriesLine(0, stroke)); QVERIFY(doc.setPointFill(0, 0, point));
    const auto image = render(doc.model());
    const int red = topOfColor(image, [](QColor c) { return c.red() > 180 && c.green() < 80 && c.blue() < 80; });
    const int green = topOfColor(image, [](QColor c) { return c.green() > 180 && c.red() < 80 && c.blue() < 80; });
    QVERIFY(red < green); QVERIFY(green < image.height()); // the red whisker extends above the green box
    stroke.kind = Stroke::Kind::None; QVERIFY(doc.setSeriesLine(0, stroke));
    QCOMPARE(topOfColor(render(doc.model()), [](QColor c) { return c.red() > 180 && c.green() < 80 && c.blue() < 80; }), image.height());
    QVERIFY(doc.applyStyle(1)); // a gallery style must keep the statistical strokes visible
    const auto styled = render(doc.model());
    QVERIFY(topOfColor(styled, [](QColor c) { return c.blue() > 150 && c.red() < 100 && c.green() < 150; }) < green);
}

int main(int argc, char **argv) { qputenv("QT_QPA_PLATFORM", "offscreen"); QGuiApplication app(argc, argv); ModernLabelsTest test; return QTest::qExec(&test, argc, argv); }
#include "tst_chart_modern_labels.moc"
