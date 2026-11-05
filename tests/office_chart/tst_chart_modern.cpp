// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_ex.h"
#include "chart_doc.h"
#include "chart_xml.h"
#include "chart_modern_stats.h"
#include "chart_paint.h"
#include "chart_validate.h"
#include <QGuiApplication>
#include <algorithm>
#include <QPainter>
#include <QtTest>
using namespace QindaOffice;
using namespace QindaOffice::Chart;

class ModernChartsTest : public QObject {
    Q_OBJECT
private slots:
    void distributions();
    void groupedBoxSamples();
    void raggedHierarchy();
    void perSeriesOptions();
    void nativeStylesAndLayouts();
    void pivotChartRejectsNativeConversion();
    void groupedAndRaggedRendering();
    void hierarchyAndWaterfall();
    void nativeChartExAndEdits();
    void sourceShapedChartEx();
    void renderGallery();
    void valueBoundsClipData();
    void automaticCategories();
};
void ModernChartsTest::groupedBoxSamples()
{
    Series grouped; grouped.name = QStringLiteral("Sales");
    grouped.categories = {QStringLiteral("A"), QStringLiteral("A"), QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("B"), QStringLiteral("B")};
    grouped.values = {1, 2, 3, 10, 20, 30};
    Series ungrouped; ungrouped.name = QStringLiteral("Reference"); ungrouped.values = {4, 5, 6, kNaN};
    const auto groups = Modern::boxGroups({grouped, ungrouped}, false);
    QCOMPARE(groups.size(), 3);
    QCOMPARE(groups[0].distribution.median, 2.0); QCOMPARE(groups[1].distribution.median, 20.0);
    QCOMPARE(groups[2].distribution.median, 5.0); QCOMPARE(groups[2].series, 1);
    QCOMPARE(groups[0].points, QList<int>({0, 1, 2}));
    grouped.categories = {QStringLiteral("A"), QStringLiteral("A"), QStringLiteral("A"), QStringLiteral("A"), QStringLiteral("A"), QStringLiteral("A")};
    grouped.outerLevels = {{QStringLiteral("North"), QString(), QString(), QStringLiteral("South"), QString(), QString()}};
    const auto hierarchical = Modern::boxGroups({grouped}, false);
    QCOMPARE(hierarchical.size(), 2); QCOMPARE(hierarchical[0].distribution.median, 2.0); QCOMPARE(hierarchical[1].distribution.median, 20.0);
}
void ModernChartsTest::raggedHierarchy()
{
    Series s; s.categories = {QStringLiteral("Long leaf"), QString(), QStringLiteral("Other leaf")}; s.values = {2, 3, 5};
    s.outerLevels = {{QStringLiteral("Group"), QStringLiteral("Short leaf"), QStringLiteral("Other group")}, {QStringLiteral("North"), QStringLiteral("North"), QStringLiteral("South")}};
    const auto nodes = Modern::hierarchy(s);
    QCOMPARE(nodes[0].value, 10.0);
    const auto shortLeaf = std::find_if(nodes.cbegin(), nodes.cend(), [](const auto &n) { return n.label == u"Short leaf"; });
    QVERIFY(shortLeaf != nodes.cend()); QCOMPARE(shortLeaf->depth, 2); QVERIFY(shortLeaf->children.isEmpty());
    for (const auto &n : nodes) QVERIFY(n.label != u"(blank)");
    s.categories = {QString(), QStringLiteral("Child")}; s.values = {3, 7}; s.outerLevels = {{QStringLiteral("Parent"), QStringLiteral("Parent")}};
    const auto residual = Modern::hierarchy(s);
    double leaves = 0, own = 0;
    for (const auto &n : residual) {
        own += n.ownValue;
        if (n.children.isEmpty()) leaves += n.value;
        else { double sum = 0; for (int child : n.children) sum += residual[child].value; QCOMPARE(sum, n.value); }
    }
    QCOMPARE(leaves, 10.0); QCOMPARE(own, 10.0);
    double area = 0;
    for (const auto &tile : Modern::treemap(residual, {0, 0, 100, 100})) if (residual[tile.node].children.isEmpty()) area += tile.rect.width() * tile.rect.height();
    QVERIFY(std::abs(area - 10000) < 0.001);
}

void ModernChartsTest::perSeriesOptions()
{
    // Independent native fixture: two distributions have different quartiles,
    // with producer-owned region labels and extensions beside the layout.
    const QByteArray source = R"(<cx:chartSpace xmlns:cx="http://schemas.microsoft.com/office/drawing/2014/chartex" xmlns:q="urn:qinda:test"><cx:chartData><cx:data id="5"><cx:numDim type="val"><cx:lvl ptCount="5"><cx:pt idx="0">1</cx:pt><cx:pt idx="1">2</cx:pt><cx:pt idx="2">3</cx:pt><cx:pt idx="3">4</cx:pt><cx:pt idx="4">5</cx:pt></cx:lvl></cx:numDim></cx:data></cx:chartData><cx:chart><cx:plotArea><cx:plotAreaRegion><cx:series layoutId="boxWhisker"><cx:dataId val="5"/><cx:layoutPr><cx:statistics quartileMethod="exclusive"/></cx:layoutPr></cx:series><cx:series layoutId="boxWhisker"><cx:dataId val="5"/><cx:layoutPr><cx:regionLabelLayout val="bestFitOnly"/><cx:visibility meanMarker="0" outliers="0"/><cx:statistics quartileMethod="inclusive"/><cx:extLst><cx:ext uri="urn:qinda:test"><q:producer retained="yes"/></cx:ext></cx:extLst></cx:layoutPr></cx:series></cx:plotAreaRegion></cx:plotArea></cx:chart></cx:chartSpace>)";
    auto tree = Ooxml::parseXml(source); QVERIFY(tree);
    Doc doc(*tree);
    const auto first = Ooxml::serializeFragment(*Ex::series(*tree, 0));
    const auto originalLayout = Ooxml::serializeFragment(*Ex::series(*tree, 1)->child(Ex::ns(), u"layoutPr"));
    const auto boxes = Modern::boxGroups(doc.model().series, false);
    QCOMPARE(boxes.size(), 2); QCOMPARE(boxes[0].distribution.q1, 1.5); QCOMPARE(boxes[1].distribution.q1, 2.0);
    QVERIFY(!doc.model().series[1].modern->showMean);
    Fill fill; fill.kind = Fill::Kind::Solid; fill.color = QColor(Qt::red);
    QVERIFY(doc.setSeriesFill(1, fill));
    QCOMPARE(Ooxml::serializeFragment(*Ex::series(*doc.tree(), 1)->child(Ex::ns(), u"layoutPr")), originalLayout);
    auto options = doc.model().series[1].modern.value(); options.showMean = true;
    QVERIFY(doc.setModernOptions(options, 1));
    QCOMPARE(Ooxml::serializeFragment(*Ex::series(*doc.tree(), 0)), first);
    const auto *layout = Ex::series(*doc.tree(), 1)->child(Ex::ns(), u"layoutPr");
    QVERIFY(layout->child(Ex::ns(), u"regionLabelLayout")); QVERIFY(layout->descendant(QStringLiteral("urn:qinda:test"), u"producer"));
    QVERIFY(doc.model().series[1].modern->inclusiveMedian); QVERIFY(doc.model().series[1].modern->showMean);
    QVERIFY(!doc.model().series[0].modern->inclusiveMedian); QVERIFY(!doc.setModernOptions(options, 2));
    const auto beforeSameKind = Ooxml::serializeDocument(*doc.tree());
    QVERIFY(doc.changeKind(0, QStringLiteral("boxWhisker"))); QCOMPARE(Ooxml::serializeDocument(*doc.tree()), beforeSameKind);
    const auto failures = Test::validateCharts({{QStringLiteral("per-series-options"), doc.tree()}});
    QVERIFY2(failures.isEmpty(), qPrintable(failures.values().join(u'\n')));
}

void ModernChartsTest::distributions()
{
    ModernOptions o; o.binWidth = 2;
    const auto bins = Modern::histogram({0, 1, 2, 3, 4, 5, 6, kNaN}, o);
    QCOMPARE(bins.size(), 3); QCOMPARE(bins[0].count, 3.0); QCOMPARE(bins[1].count, 2.0); QCOMPARE(bins[2].count, 2.0);
    o.underflow = 1; o.overflow = 5;
    const auto clipped = Modern::histogram({0, 1, 2, 3, 4, 5, 6}, o);
    QCOMPARE(clipped.size(), 4); QCOMPARE(clipped.first().count, 2.0); QCOMPARE(clipped.last().count, 1.0);
    o.binWidth.reset(); o.binCount = 4;
    QCOMPARE(Modern::histogram({0, 1, 2, 3, 4, 5, 6}, o).size(), 4); // total includes overflow/underflow
    ModernOptions allUnder; allUnder.underflow = 20;
    QCOMPARE(Modern::histogram({1, 2, 3}, allUnder).first().count, 3.0);
    QCOMPARE(Modern::histogram({2, 2, 2}, {}).first().count, 3.0);
    const auto inclusive = Modern::box({1, 2, 3, 4, 5}, true);
    QCOMPARE(inclusive.q1, 2.0); QCOMPARE(inclusive.q3, 4.0); QCOMPARE(inclusive.median, 3.0);
    const auto exclusive = Modern::box({1, 2, 3, 4, 5}, false);
    QCOMPARE(exclusive.q1, 1.5); QCOMPARE(exclusive.q3, 4.5);
    const auto outlier = Modern::box({1, 2, 2, 3, 3, 4, 100, kNaN}, true);
    QCOMPARE(outlier.high, 4.0); QCOMPARE(outlier.outliers, QList<double>{100});
    Series s; s.values = {4, 3, 6, 2}; s.categories = {QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("A"), QStringLiteral("C")};
    o.aggregateCategories = true;
    const auto ranked = Modern::pareto(s, o);
    QCOMPARE(ranked.size(), 3); QCOMPARE(ranked[0].label, QStringLiteral("A")); QCOMPARE(ranked[0].value, 10.0);
    QCOMPARE(ranked[0].cumulative, 10.0 / 15); QCOMPARE(ranked.last().cumulative, 1.0);
}
void ModernChartsTest::hierarchyAndWaterfall()
{
    Series s; s.values = {100, -30, 20, 90};
    ModernOptions o; o.totals = {0, 3};
    const auto steps = Modern::waterfall(s, o);
    QCOMPARE(steps[1].start, 100.0); QCOMPARE(steps[1].end, 70.0); QCOMPARE(steps[2].end, 90.0);
    QCOMPARE(steps[3].start, 0.0); QVERIFY(steps[3].total);
    s.values = {3, 1, 6, -2, kNaN}; s.categories = {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")};
    s.outerLevels = {{QStringLiteral("North"), QString(), QStringLiteral("South")}};
    const auto nodes = Modern::hierarchy(s);
    QCOMPARE(nodes[0].value, 10.0); QCOMPARE(nodes[0].children.size(), 2); QCOMPARE(nodes[nodes[0].children[0]].value, 4.0);
    double area = 0;
    for (const auto &t : Modern::treemap(nodes, {0, 0, 200, 100})) if (nodes[t.node].children.isEmpty()) area += t.rect.width() * t.rect.height();
    QVERIFY(std::abs(area - 20000) < 0.001);
    double sweep = 0;
    for (const auto &a : Modern::sunburst(nodes)) if (a.depth == 1) sweep += a.sweep;
    QVERIFY(std::abs(sweep - 360) < 0.001);
    const auto arcs = Modern::sunburst(nodes);
    for (int parent = 0; parent < nodes.size(); ++parent) {
        QList<Modern::Arc> siblings;
        for (const auto &arc : arcs) if (nodes[arc.node].parent == parent) siblings.append(arc);
        for (int i = 1; i < siblings.size(); ++i) QVERIFY(std::abs(siblings[i].start - (siblings[i - 1].start - siblings[i - 1].sweep)) < 0.001);
    }
}
void ModernChartsTest::nativeChartExAndEdits()
{
    QMap<QString, Ooxml::XmlElementPtr> parts;
    for (const auto &k : chartKinds()) {
        if (!k.extended) continue;
        NewChart spec; spec.kindId = k.id; spec.title = QStringLiteral("Modern");
        NewSeries s; s.name = QStringLiteral("Values"); s.values = {1, 2, 4, 8}; s.categories = {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")};
        s.valueFormula = QStringLiteral("Sheet1!$B$2:$B$5"); s.categoryFormula = QStringLiteral("Sheet1!$A$2:$A$5");
        spec.series = {s}; auto tree = newChartSpace(spec); QVERIFY(tree); QVERIFY(Ex::isChart(*tree));
        QCOMPARE(kindIdOf(readModel(*tree), 0), k.id);
        if (k.family == u"hierarchy") QCOMPARE(tree->descendant(Ex::ns(), u"numDim")->attr(u"type"), QStringLiteral("size"));
        auto renamed = mapFormulas(*tree, [](QString f) { return f.replace(QStringLiteral("Sheet1!"), QStringLiteral("Renamed!")); });
        QVERIFY(formulasOf(*renamed).first().startsWith(QLatin1String("Renamed!")));
        const Resolver resolve = [](const QString &f, bool, CellData *d) { if (f.contains(u'B')) { d->numbers = {10, 20, 30, 40}; d->texts = {QStringLiteral("10"), QStringLiteral("20"), QStringLiteral("30"), QStringLiteral("40")}; return true; } return false; };
        QVERIFY(refreshCaches(*renamed, resolve)); QVERIFY(!refreshCaches(*renamed, resolve));
        QCOMPARE(readModel(*renamed).series.first().values, QList<double>({10, 20, 30, 40}));
        Doc doc(*renamed); QVERIFY(doc.setChartTitle(TitleMode::Above, QStringLiteral("Changed"))); QVERIFY(doc.setLegend(LegendMode::None));
        Fill fill; fill.kind = Fill::Kind::Solid; fill.color = QColor(Qt::green);
        QVERIFY(doc.setSeriesFill(0, fill)); QVERIFY(doc.setPointFill(0, 2, fill)); QVERIFY(doc.setDataLabels(0, DataLabelOptions{}));
        if (doc.model().plots.first().hasAxes()) {
            QVERIFY(doc.setAxisMin(AxisRole::PrimaryVertical, -5)); QVERIFY(doc.setAxisMax(AxisRole::PrimaryVertical, 55));
            QVERIFY(doc.setAxisMajorUnit(AxisRole::PrimaryVertical, 5)); QVERIFY(doc.setAxisTitle(AxisRole::PrimaryVertical, QStringLiteral("Amount")));
            QVERIFY(doc.setAxisNumberFormat(AxisRole::PrimaryVertical, QStringLiteral("0.00"), false));
            QCOMPARE(doc.model().valueAxisOf(0)->min.value(), -5.0); QCOMPARE(doc.model().valueAxisOf(0)->title.text, QStringLiteral("Amount"));
        }
        ModernOptions o; o.binCount = 4; o.totals = {0, 3}; o.inclusiveMedian = true; QVERIFY(doc.setModernOptions(o));
        auto refs = seriesRefs(*doc.tree()); refs[0].valueFormula = QStringLiteral("Renamed!$C$2:$C$5"); QVERIFY(doc.setSeries(refs));
        QCOMPARE(seriesRefs(*doc.tree())[0].valueFormula, refs[0].valueFormula);
        QCOMPARE(doc.model().title.text, QStringLiteral("Changed")); QVERIFY(!doc.model().legend.present);
        QCOMPARE(doc.model().series[0].shape.fill.color, QColor(Qt::green));
        QVERIFY(doc.setChartTitle(TitleMode::None)); QVERIFY(doc.setChartTitle(TitleMode::Above));
        QCOMPARE(doc.model().title.text, QStringLiteral("Chart Title"));
        parts.insert(k.id, doc.tree());
        QVERIFY(doc.changeKind(0, QStringLiteral("column.clustered"))); QVERIFY(!Ex::isChart(*doc.tree()));
        QVERIFY(doc.changeKind(0, k.id)); QCOMPARE(kindIdOf(doc.model(), 0), k.id);
    }
    QVERIFY2(Test::validateCharts(parts).isEmpty(), qPrintable(Test::validateCharts(parts).values().join(u'\n')));
}
void ModernChartsTest::sourceShapedChartEx()
{
    // Literal source-shaped XML: sparse caches, nonconsecutive data ids,
    // native formulas, category aggregation and a Pareto owner series.
    const QByteArray xml = R"(<cx:chartSpace xmlns:cx="http://schemas.microsoft.com/office/drawing/2014/chartex"><cx:chartData><cx:data id="42"><cx:strDim type="cat"><cx:f>Data!A2:A4</cx:f><cx:lvl ptCount="3"><cx:pt idx="0">A</cx:pt><cx:pt idx="1">B</cx:pt><cx:pt idx="2">A</cx:pt></cx:lvl></cx:strDim><cx:numDim type="val"><cx:f>Data!B2:B4</cx:f><cx:lvl ptCount="3" formatCode="0"><cx:pt idx="0">3</cx:pt><cx:pt idx="2">7</cx:pt></cx:lvl></cx:numDim></cx:data></cx:chartData><cx:chart><cx:plotArea><cx:plotAreaRegion><cx:series layoutId="clusteredColumn"><cx:dataId val="42"/><cx:layoutPr><cx:aggregation/></cx:layoutPr><cx:axisId>0</cx:axisId><cx:axisId>1</cx:axisId></cx:series><cx:series layoutId="paretoLine" ownerIdx="0"><cx:dataId val="42"/></cx:series></cx:plotAreaRegion></cx:plotArea></cx:chart></cx:chartSpace>)";
    const auto m = readModel(xml);
    QCOMPARE(m.plots.size(), 1); QCOMPARE(m.plots[0].kind, PlotKind::Pareto); QVERIFY(m.plots[0].modern.aggregateCategories);
    QCOMPARE(m.series.size(), 1); QVERIFY(std::isnan(m.series[0].values[1])); QCOMPARE(m.series[0].values[2], 7.0);
    QCOMPARE(Modern::pareto(m.series[0], m.plots[0].modern).first().value, 10.0);
    // Excel's hierarchy charts use the size dimension, not val. Keep this
    // producer-shaped input independent of our generator/round-trip tests.
    const QByteArray hierarchy = R"(<cx:chartSpace xmlns:cx="http://schemas.microsoft.com/office/drawing/2014/chartex"><cx:chartData><cx:data id="8"><cx:strDim type="cat"><cx:lvl ptCount="2"><cx:pt idx="0">A</cx:pt><cx:pt idx="1">B</cx:pt></cx:lvl></cx:strDim><cx:numDim type="size"><cx:f>Data!B2:B3</cx:f><cx:lvl ptCount="2" formatCode="General"><cx:pt idx="0">4</cx:pt><cx:pt idx="1">6</cx:pt></cx:lvl></cx:numDim></cx:data></cx:chartData><cx:chart><cx:plotArea><cx:plotAreaRegion><cx:series layoutId="treemap"><cx:dataId val="8"/></cx:series></cx:plotAreaRegion></cx:plotArea></cx:chart></cx:chartSpace>)";
    const auto tree = readModel(hierarchy); QCOMPARE(tree.plots[0].kind, PlotKind::Treemap);
    QCOMPARE(tree.series[0].values, QList<double>({4, 6})); QCOMPARE(tree.series[0].valueFormula, QStringLiteral("Data!B2:B3"));
}
void ModernChartsTest::automaticCategories()
{
    Series s; s.values = {4, 8, 6};
    QCOMPARE(Modern::categoryLabel(s, 0), QStringLiteral("1"));
    QCOMPARE(Modern::categoryLabel(s, 2), QStringLiteral("3"));
    const auto nodes = Modern::hierarchy(s); QCOMPARE(nodes[0].children.size(), 3); QCOMPARE(nodes[0].value, 18.0);
    ModernOptions o; o.aggregateCategories = true;
    const auto ranked = Modern::pareto(s, o); QCOMPARE(ranked.size(), 3); QCOMPARE(ranked[0].label, QStringLiteral("2"));
    s.categories = {QString(), QStringLiteral("B"), QStringLiteral("C")};
    QVERIFY(Modern::categoryLabel(s, 0).isEmpty()); // an intentional blank label stays blank
}
void ModernChartsTest::valueBoundsClipData()
{
    const auto render = [](int observations) {
        NewChart spec; spec.kindId = QStringLiteral("histogram"); spec.title = QStringLiteral("Bounded chart"); spec.legendPosition.clear(); spec.modern.binCount = 1;
        NewSeries series; series.name = QStringLiteral("Sample"); series.values = QList<double>(observations, 1.0); spec.series = {series};
        Doc doc(newChartSpace(spec)); doc.setAxisMin(AxisRole::PrimaryVertical, 0); doc.setAxisMax(AxisRole::PrimaryVertical, 1);
        QImage image(480, 288, QImage::Format_RGB32); image.fill(Qt::white);
        QPainter painter(&image); paint(&painter, QRectF(0, 0, 480, 288), doc.model()); painter.end(); return image;
    };
    // A bin taller than the explicit maximum must not paint over the title.
    QCOMPARE(render(100).copy(0, 0, 480, 40), render(1).copy(0, 0, 480, 40));
}
void ModernChartsTest::pivotChartRejectsNativeConversion()
{
    NewChart spec; NewSeries series; series.values = {1, 2, 3}; spec.series = {series};
    auto tree = newChartSpace(spec); QVERIFY(tree);
    auto pivot = std::make_shared<Ooxml::XmlElement>(Xml::nsC(), QStringLiteral("pivotSource"));
    pivot->appendElement(Xml::nsC(), QStringLiteral("name")).appendText(QStringLiteral("[Book.xlsx]Data!PivotTable1"));
    tree->appendElement(pivot); Doc doc(*tree); const auto before = Ooxml::serializeDocument(*doc.tree());
    QVERIFY(!doc.changeKind(0, QStringLiteral("histogram"))); QCOMPARE(Ooxml::serializeDocument(*doc.tree()), before);
}

void ModernChartsTest::nativeStylesAndLayouts()
{
    NewChart spec; spec.kindId = QStringLiteral("histogram"); spec.title = QStringLiteral("Distribution"); spec.modern.binCount = 4;
    NewSeries series; series.name = QStringLiteral("Observations"); series.values = {1, 2, 3, 4, 5, 4, 3, 2, 1}; spec.series = {series};
    const auto original = newChartSpace(spec);
    QMap<QString, Ooxml::XmlElementPtr> parts;
    QImage contact(1440, 1920, QImage::Format_RGB32); contact.fill(Qt::white); QPainter painter(&contact);
    for (int style = 1; style <= 14; ++style) {
        Doc doc(*original); QVERIFY(doc.applyStyle(style));
        const auto model = doc.model(); QCOMPARE(model.series.first().modern->binCount, 4);
        QCOMPARE(model.series.first().values, series.values); QVERIFY(model.chartShape.present); QVERIFY(model.text.present);
        if (style == 5) QCOMPARE(model.series.first().shape.fill.kind, Fill::Kind::Gradient);
        if (style == 6) QCOMPARE(model.series.first().shape.fill.kind, Fill::Kind::None);
        if (style == 8) QCOMPARE(model.series.first().shape.fill.kind, Fill::Kind::Pattern);
        if (style == 14) QVERIFY(model.text.color.lightnessF() > 0.8);
        parts.insert(QStringLiteral("style-%1").arg(style), doc.tree());
        const QRectF rect(((style - 1) % 3) * 480, ((style - 1) / 3) * 384, 480, 384);
        paint(&painter, rect, model);
    }
    for (int layout = 1; layout <= 11; ++layout) {
        Doc doc(*original); QVERIFY(doc.applyQuickLayout(layout));
        QCOMPARE(doc.model().series.first().modern->binCount, 4);
        parts.insert(QStringLiteral("layout-%1").arg(layout), doc.tree());
        if (layout == 7) { QVERIFY(doc.setChartTitle(TitleMode::Above, QStringLiteral("Layout 7: major and minor grid"))); paint(&painter, QRectF(960, 1536, 480, 384), doc.model()); }
    }
    painter.end();
    const auto failures = Test::validateCharts(parts); QVERIFY2(failures.isEmpty(), qPrintable(failures.values().join(u'\n')));
    const QString dir = qEnvironmentVariable("QQO_GRAB_DIR");
    if (!dir.isEmpty()) { QDir().mkpath(dir); QVERIFY(contact.save(dir + QStringLiteral("/modern-styles.png"))); }
}
void ModernChartsTest::groupedAndRaggedRendering()
{
    QImage contact(1440, 420, QImage::Format_RGB32); contact.fill(Qt::white); QPainter painter(&contact);
    NewChart spec; spec.kindId = QStringLiteral("boxWhisker"); spec.title = QStringLiteral("Grouped observations"); spec.legendPosition.clear();
    NewSeries grouped; grouped.name = QStringLiteral("Sample"); grouped.values = {1, 2, 3, 5, 8, 10, 12, 16};
    grouped.categories = {QStringLiteral("North"), QStringLiteral("North"), QStringLiteral("North"), QStringLiteral("North"), QStringLiteral("South"), QStringLiteral("South"), QStringLiteral("South"), QStringLiteral("South")};
    spec.series = {grouped}; spec.modern.showMeanLine = true; paint(&painter, QRectF(0, 0, 480, 420), readModel(*newChartSpace(spec)));
    NewSeries ragged; ragged.values = {2, 3, 5}; ragged.categories = {QStringLiteral("Long leaf"), QString(), QStringLiteral("Other leaf")};
    ragged.outerLevels = {{QStringLiteral("Group"), QStringLiteral("Short leaf"), QStringLiteral("Other group")}, {QStringLiteral("North"), QStringLiteral("North"), QStringLiteral("South")}};
    spec.series = {ragged}; spec.title = QStringLiteral("Uneven-depth hierarchy");
    spec.kindId = QStringLiteral("treemap"); paint(&painter, QRectF(480, 0, 480, 420), readModel(*newChartSpace(spec)));
    spec.kindId = QStringLiteral("sunburst"); paint(&painter, QRectF(960, 0, 480, 420), readModel(*newChartSpace(spec)));
    painter.end(); const QString dir = qEnvironmentVariable("QQO_GRAB_DIR");
    if (!dir.isEmpty()) { QDir().mkpath(dir); QVERIFY(contact.save(dir + QStringLiteral("/modern-groups.png"))); }
}

void ModernChartsTest::renderGallery()
{
    const QString dir = qEnvironmentVariable("QQO_GRAB_DIR");
    QImage image(1440, 1152, QImage::Format_RGB32); image.fill(Qt::white); QPainter painter(&image);
    int i = 0;
    for (const auto &k : chartKinds()) {
        if (!k.extended) continue;
        NewChart spec; spec.kindId = k.id; spec.title = k.label; spec.legendPosition.clear();
        NewSeries s; s.name = QStringLiteral("Observations"); s.values = {8, 12, 9, 14, 10, 15, 11, 40};
        s.categories = {QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C"), QStringLiteral("D"), QStringLiteral("E"), QStringLiteral("F"), QStringLiteral("G"), QStringLiteral("H")};
        if (k.family == u"hierarchy") s.outerLevels = {{QStringLiteral("North"), QString(), QString(), QString(), QStringLiteral("South"), QString(), QString(), QString()}};
        if (k.id == u"waterfall") { s.values = {100, -20, 30, -10, 100}; spec.modern.totals = {0, 4}; }
        if (k.id == u"pareto") spec.modern.aggregateCategories = true;
        if (k.id == u"boxWhisker") s.categories.clear();
        spec.series = {s}; if (k.id == u"boxWhisker") { s.name = QStringLiteral("Comparison"); s.values = {4, 6, 7, 8, 9, 10, 12}; spec.series.append(s); }
        const QRectF rect((i % 3) * 480, (i / 3) * 384, 480, 384);
        paint(&painter, rect, readModel(*newChartSpace(spec))); ++i;
    }
    painter.end();
    if (!dir.isEmpty()) { QDir().mkpath(dir); QVERIFY(image.save(dir + QStringLiteral("/modern-charts.png"))); }
}
int main(int argc, char **argv) { qputenv("QT_QPA_PLATFORM", "offscreen"); QGuiApplication app(argc, argv); ModernChartsTest test; return QTest::qExec(&test, argc, argv); }
#include "tst_chart_modern.moc"
