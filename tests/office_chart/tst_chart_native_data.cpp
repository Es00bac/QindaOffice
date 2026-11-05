// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_doc.h"
#include "chart_ex.h"
#include "chart_xml.h"
#include "chart_validate.h"
#include <QtTest>
#include <algorithm>
using namespace QindaOffice;
using namespace QindaOffice::Chart;
namespace {
Ooxml::XmlElement *region(Ooxml::XmlElement &root) { return root.child(Ex::ns(), u"chart")->child(Ex::ns(), u"plotArea")->child(Ex::ns(), u"plotAreaRegion"); }
Ooxml::XmlElement *data(Ooxml::XmlElement &root, const QString &id)
{
    auto *all = root.child(Ex::ns(), u"chartData");
    for (auto &child : all->children) if (child.element && child.element->is(Ex::ns(), u"data") && child.element->attr(u"id") == id) return child.element.get();
    return nullptr;
}
Ooxml::XmlElementPtr fixture(const QString &kind = QStringLiteral("boxWhisker"))
{
    NewChart spec; spec.kindId = kind;
    for (int i = 0; i < 3; ++i) {
        NewSeries series; series.name = QStringLiteral("Sample %1").arg(i);
        series.valueFormula = QStringLiteral("Data!$%1$2:$%1$3").arg(QChar(char16_t(u'B' + i))); series.values = {double(i + 1), double(i + 2)};
        series.categoryFormula = QStringLiteral("Data!$A$2:$A$3"); series.categories = {QStringLiteral("North"), QStringLiteral("South")};
        series.outerLevels = {{QStringLiteral("Region"), QStringLiteral("Region")}}; series.valueFormat = QStringLiteral("0.00"); spec.series.append(series);
    }
    auto root = newChartSpace(spec);
    auto all = region(*root)->elements(Ex::ns(), u"series");
    for (int i = 0; i < all.size(); ++i) const_cast<Ooxml::XmlElement *>(all[i])->setAttribute({}, QStringLiteral("uniqueId"), QStringLiteral("series-%1").arg(i));
    return root;
}
QByteArray bytes(const Ooxml::XmlElement *e) { return e ? Ooxml::serializeDocument(*e) : QByteArray(); }
QString schemaErrors(const Ooxml::XmlElement &root) { return Test::validateCharts({{QStringLiteral("native"), root.clone()}}).values().join(u'\n'); }
}
class NativeChartDataTest : public QObject {
    Q_OBJECT
private slots:
    void visibleMappingKeepsHiddenAndLiteralData()
    {
        auto root = fixture(); auto *r = region(*root); auto all = r->elements(Ex::ns(), u"series");
        const_cast<Ooxml::XmlElement *>(all[0])->setAttribute({}, QStringLiteral("hidden"), QStringLiteral("1"));
        auto map = all[0]->clone(); map->removeAttribute({}, u"hidden"); map->setAttribute({}, QStringLiteral("layoutId"), QStringLiteral("regionMap")); map->setAttribute({}, QStringLiteral("uniqueId"), QStringLiteral("geography"));
        map->child(Ex::ns(), u"dataId")->setAttribute({}, QStringLiteral("val"), QStringLiteral("80")); r->insertElementBefore(map, {u"extLst"});
        auto extra = data(*root, QStringLiteral("0"))->clone(); extra->setAttribute({}, QStringLiteral("id"), QStringLiteral("80")); root->child(Ex::ns(), u"chartData")->appendElement(extra);
        const auto hidden = bytes(all[0]), mapBytes = bytes(map.get());
        const auto firstData = bytes(data(*root, QStringLiteral("1"))), secondData = bytes(data(*root, QStringLiteral("2")));
        Doc doc(*root); auto refs = seriesRefs(*doc.tree()); QCOMPARE(refs.size(), 2); QCOMPARE(refs[1].name, QStringLiteral("Sample 2"));
        refs[1].name = QStringLiteral("Renamed"); QVERIFY(doc.setSeries(refs));
        all = region(*doc.tree())->elements(Ex::ns(), u"series"); QCOMPARE(all.size(), 4);
        QCOMPARE(bytes(all[0]), hidden); QCOMPARE(bytes(all[3]), mapBytes);
        QCOMPARE(bytes(data(*doc.tree(), QStringLiteral("1"))), firstData); QCOMPARE(bytes(data(*doc.tree(), QStringLiteral("2"))), secondData);
        QCOMPARE(doc.model().series[1].values, QList<double>({3, 4})); QCOMPARE(doc.model().series[1].outerLevels.size(), 1);
        QCOMPARE(doc.model().series[1].name, QStringLiteral("Renamed"));
        const auto unchanged = bytes(doc.tree().get()); QVERIFY(!doc.setSeries(seriesRefs(*doc.tree()))); QCOMPARE(bytes(doc.tree().get()), unchanged);
        refs[0].index = 100; QVERIFY(!doc.setSeries(refs)); QCOMPARE(bytes(doc.tree().get()), unchanged);
        refs = seriesRefs(*doc.tree()); refs[1].index = refs[0].index; QVERIFY(!doc.setSeries(refs)); QCOMPARE(bytes(doc.tree().get()), unchanged);
        refs = seriesRefs(*doc.tree()); refs.removeFirst(); QVERIFY(doc.setSeries(refs));
        QCOMPARE(region(*doc.tree())->elements(Ex::ns(), u"series").size(), 3); QVERIFY(!data(*doc.tree(), QStringLiteral("1")));
        QCOMPARE(bytes(data(*doc.tree(), QStringLiteral("2"))), secondData); QCOMPARE(bytes(region(*doc.tree())->elements(Ex::ns(), u"series")[0]), hidden);
        QVERIFY2(schemaErrors(*doc.tree()).isEmpty(), qPrintable(schemaErrors(*doc.tree())));
    }
    void sharedDataIsolatedFromHiddenSeries()
    {
        auto root = fixture(); auto all = region(*root)->elements(Ex::ns(), u"series");
        for (const auto *ser : all) const_cast<Ooxml::XmlElement *>(ser)->child(Ex::ns(), u"dataId")->setAttribute({}, QStringLiteral("val"), QStringLiteral("0"));
        const_cast<Ooxml::XmlElement *>(all[0])->setAttribute({}, QStringLiteral("hidden"), QStringLiteral("true"));
        auto *original = data(*root, QStringLiteral("0")); const auto before = bytes(original);
        Doc doc(*root); auto refs = seriesRefs(*doc.tree()); refs[1].valueFormula = QStringLiteral("New!$A$1:$A$2"); QVERIFY(doc.setSeries(refs));
        QCOMPARE(bytes(data(*doc.tree(), QStringLiteral("0"))), before);
        QVERIFY(Ex::refresh(*doc.tree(), [](const QString &formula, bool, CellData *out) {
            if (formula != u"New!$A$1:$A$2") return false;
            out->numbers = {10, 20}; out->texts = {QStringLiteral("10"), QStringLiteral("20")}; return true;
        }));
        QCOMPARE(bytes(data(*doc.tree(), QStringLiteral("0"))), before);
        QCOMPARE(doc.model().series[0].values, QList<double>({1, 2})); QCOMPARE(doc.model().series[1].values, QList<double>({10, 20}));
        QVERIFY2(schemaErrors(*doc.tree()).isEmpty(), qPrintable(schemaErrors(*doc.tree())));
    }
    void paretoCompanionsFollowTheirOwners()
    {
        auto root = fixture(QStringLiteral("pareto")); auto all = region(*root)->elements(Ex::ns(), u"series");
        for (int i : {0, 1}) const_cast<Ooxml::XmlElement *>(all[i])->setAttribute({}, QStringLiteral("hidden"), QStringLiteral("1"));
        auto style = Ex::element(QStringLiteral("spPr")); auto &line = style->appendElement(Xml::nsA(), QStringLiteral("ln"));
        line.setAttribute({}, QStringLiteral("w"), QStringLiteral("25400")); line.appendElement(Xml::nsA(), QStringLiteral("solidFill")).appendElement(Xml::nsA(), QStringLiteral("srgbClr")).setAttribute({}, QStringLiteral("val"), QStringLiteral("C00000"));
        Ex::put(*const_cast<Ooxml::XmlElement *>(all[3]), QStringLiteral("spPr"), style);
        Doc doc(*root); auto refs = seriesRefs(*doc.tree()); std::reverse(refs.begin(), refs.end()); QVERIFY(doc.setSeries(refs));
        all = region(*doc.tree())->elements(Ex::ns(), u"series"); QCOMPARE(all.size(), 6);
        QCOMPARE(all[3]->attr(u"uniqueId"), QStringLiteral("series-5")); QCOMPARE(all[3]->attr(u"ownerIdx"), QStringLiteral("2"));
        QCOMPARE(all[5]->attr(u"uniqueId"), QStringLiteral("series-3")); QCOMPARE(all[5]->attr(u"ownerIdx"), QStringLiteral("4"));
        QCOMPARE(bytes(all[5]->child(Ex::ns(), u"spPr")), bytes(style.get()));
        QCOMPARE(doc.model().series.size(), 2); QCOMPARE(doc.model().plots.first().kind, PlotKind::Pareto);
        auto fresh = seriesRefs(*doc.tree()).last(); fresh.index = -1; fresh.valueFormula = QStringLiteral("Other!$B$1:$B$3");
        auto next = seriesRefs(*doc.tree()); next.append(fresh); QVERIFY(doc.setSeries(next));
        all = region(*doc.tree())->elements(Ex::ns(), u"series"); QCOMPARE(all.size(), 8);
        QVERIFY(all[6]->attr(u"uniqueId") != all[2]->attr(u"uniqueId")); QVERIFY(all[7]->attr(u"uniqueId") != all[3]->attr(u"uniqueId"));
        QCOMPARE(all[7]->attr(u"ownerIdx"), QStringLiteral("6"));
        QVERIFY2(schemaErrors(*doc.tree()).isEmpty(), qPrintable(schemaErrors(*doc.tree())));
        // A hidden companion cannot turn every clustered-column series into Pareto.
        auto hist = fixture(QStringLiteral("histogram")); auto companion = all[7]->clone(); companion->setAttribute({}, QStringLiteral("hidden"), QStringLiteral("1"));
        companion->setAttribute({}, QStringLiteral("ownerIdx"), QStringLiteral("1")); region(*hist)->appendElement(companion);
        QCOMPARE(readModel(*hist).plots.size(), 1); QCOMPARE(readModel(*hist).plots[0].kind, PlotKind::Histogram);
        companion->removeAttribute({}, u"hidden"); QCOMPARE(readModel(*hist).plots.size(), 2);
        QCOMPARE(readModel(*hist).plots[0].kind, PlotKind::Histogram); QCOMPARE(readModel(*hist).plots[1].kind, PlotKind::Pareto);
    }
    void cacheRefreshKeepsMetadataAndUnchangedLexicalNumbers()
    {
        auto root = fixture(); auto *dim = data(*root, QStringLiteral("0"))->child(Ex::ns(), u"numDim"); auto *level = dim->child(Ex::ns(), u"lvl");
        level->setAttribute({}, QStringLiteral("name"), QStringLiteral("Revenue")); level->setAttribute({}, QStringLiteral("ptCount"), QStringLiteral("002"));
        const QString custom = QStringLiteral("urn:qinda:native-data"); level->setAttribute(custom, QStringLiteral("keep"), QStringLiteral("metadata"));
        root->setAttribute(QStringLiteral("http://schemas.openxmlformats.org/markup-compatibility/2006"), QStringLiteral("Ignorable"), u'{' + custom + u'}');
        for (auto &child : level->children) if (child.element && child.element->name == u"pt") {
            const double value = child.element->text().toDouble(); child.element->children.clear(); child.element->appendText(QString::number(value, 'f', 2));
        }
        const auto before = bytes(root.get());
        const auto resolve = [](const QString &formula, bool, CellData *out) {
            if (formula != u"Data!$B$2:$B$3") return false;
            out->numbers = {1, 2}; out->texts = {QStringLiteral("1.00"), QStringLiteral("2.00")}; out->formatCode = QStringLiteral("0.00"); return true;
        };
        QVERIFY(!Ex::refresh(*root, resolve)); QCOMPARE(bytes(root.get()), before);
        QVERIFY(Ex::refresh(*root, [&](const QString &formula, bool visible, CellData *out) { if (!resolve(formula, visible, out)) return false; out->numbers[1] = 7; return true; }));
        level = data(*root, QStringLiteral("0"))->child(Ex::ns(), u"numDim")->child(Ex::ns(), u"lvl");
        QCOMPARE(level->attr(u"name"), QStringLiteral("Revenue")); QCOMPARE(level->attribute(custom, u"keep"), QStringLiteral("metadata"));
        QCOMPARE(level->elements(Ex::ns(), u"pt")[0]->text(), QStringLiteral("1.00")); QCOMPARE(readModel(*root).series[0].values[1], 7.0);
        QVERIFY2(schemaErrors(*root).isEmpty(), qPrintable(schemaErrors(*root)));
    }
    void fullUnsignedDataIdsAndTypedDimensions()
    {
        auto root = fixture(QStringLiteral("treemap")); auto *d = data(*root, QStringLiteral("0"));
        d->setAttribute({}, QStringLiteral("id"), QStringLiteral("4294967294")); Ex::series(*root, 0)->child(Ex::ns(), u"dataId")->setAttribute({}, QStringLiteral("val"), QStringLiteral("4294967294"));
        auto extra = d->child(Ex::ns(), u"numDim")->clone(); extra->setAttribute({}, QStringLiteral("type"), QStringLiteral("val"));
        extra->child(Ex::ns(), u"lvl")->child(Ex::ns(), u"pt")->children.clear(); extra->child(Ex::ns(), u"lvl")->child(Ex::ns(), u"pt")->appendText(QStringLiteral("999")); d->appendElement(extra);
        QCOMPARE(readModel(*root).series[0].values, QList<double>({1, 2}));
        Doc doc(*root); auto refs = seriesRefs(*doc.tree()); refs[0].name = QStringLiteral("High ID"); QVERIFY(doc.setSeries(refs));
        QCOMPARE(doc.model().series[0].values, QList<double>({1, 2})); QVERIFY(data(*doc.tree(), QStringLiteral("4294967294")));
        QVERIFY2(schemaErrors(*doc.tree()).isEmpty(), qPrintable(schemaErrors(*doc.tree())));
    }
};
QTEST_GUILESS_MAIN(NativeChartDataTest)
#include "tst_chart_native_data.moc"
