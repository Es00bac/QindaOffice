// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_data.h"
#include "chart_resolver.h"
#include "chart_ex.h"
#include "structure.h"
#include <QtTest>
#include <QRandomGenerator>
#include <cmath>
using namespace QindaOffice;
using namespace QindaOffice::Calc;
class ChartProbe final : public UserFunctionProvider {
public:
    int calls = 0;
    bool hasFunction(const QString &name) const override { return name.compare(u"PROBE", Qt::CaseInsensitive) == 0; }
    bool isVolatile(const QString &) const override { return false; }
    Arg call(const QString &, const QVector<Arg> &, const EvalContext &) override { ++calls; return Value(42.0); }
};
class ChartSourcesTest : public QObject {
    Q_OBJECT
private slots:
    void namesScopesAndDynamicRanges()
    {
        Workbook book; book.addSheet(QStringLiteral("Data")); book.addSheet(QStringLiteral("Other"));
        for (int row = 0; row < 4; ++row) { book.setCellInput(0, {row, 0}, QString::number(row + 1)); book.setCellInput(1, {row, 0}, QString::number((row + 1) * 10)); }
        book.setDefinedNames({{QStringLiteral("_xlchart.v1.0"), -1, QStringLiteral("Data!$A$1:$A$4"), {}, true, {}},
                              {QStringLiteral("LocalValues"), 1, QStringLiteral("$A$1:$A$3"), {}, false, {}},
                              {QStringLiteral("DynamicValues"), -1, QStringLiteral("OFFSET(Data!$A$1,1,0,2,1)"), {}, false, {}},
                              {QStringLiteral("Alias"), -1, QStringLiteral("_xlchart.v1.0"), {}, false, {}},
                              {QStringLiteral("Loop"), -1, QStringLiteral("Loop"), {}, false, {}}});
        Chart::CellData values; auto resolve = chartResolver(book, 1);
        QVERIFY(resolve(QStringLiteral("_xlchart.v1.0"), true, &values)); QCOMPARE(values.numbers, QList<double>({1, 2, 3, 4}));
        QVERIFY(resolve(QStringLiteral("Alias"), true, &values)); QCOMPARE(values.numbers, QList<double>({1, 2, 3, 4}));
        QVERIFY(resolve(QStringLiteral("LocalValues"), true, &values)); QCOMPARE(values.numbers, QList<double>({10, 20, 30}));
        QVERIFY(resolve(QStringLiteral("DynamicValues"), true, &values)); QCOMPARE(values.numbers, QList<double>({2, 3}));
        QVERIFY(!chartSourceAvailable(book, QStringLiteral("SQRT(-1)"), 0));
        QVERIFY(!chartSourceAvailable(book, QStringLiteral("Loop"), 0)); QVERIFY(!chartSourceAvailable(book, QStringLiteral("Missing!A1"), 0));
        auto outline = book.sheetAt(0).outline(); outline.rows[1].hidden = true; book.sheetAt(0).setOutline(outline);
        QVERIFY(resolve(QStringLiteral("_xlchart.v1.0"), true, &values)); QCOMPARE(values.numbers, QList<double>({1, 3, 4}));
        QVERIFY(resolve(QStringLiteral("_xlchart.v1.0"), false, &values)); QCOMPARE(values.numbers.size(), 4);
        applyStructureEdit(book, {StructureOp::InsertRows, 0, 0, 2});
        QVERIFY(resolve(QStringLiteral("_xlchart.v1.0"), false, &values)); QCOMPARE(values.numbers, QList<double>({1, 2, 3, 4}));
    }
    void arraysAndCachedExternalReferences()
    {
        Workbook book; book.addSheet(QStringLiteral("Data")); Chart::CellData values;
        QVERIFY(chartResolver(book)(QStringLiteral("{1,2,3}"), true, &values)); QCOMPARE(values.numbers, QList<double>({1, 2, 3}));
        QVERIFY(chartResolver(book)(QStringLiteral("{1,TRUE,\"text\"}"), true, &values));
        QCOMPARE(values.rawNumbers[0], 1.0); QVERIFY(std::isnan(values.rawNumbers[1])); QVERIFY(std::isnan(values.rawNumbers[2]));
        ExternalLink link; link.sheetNames = {QStringLiteral("Remote")}; ExternalSheetCache cache; cache.sheetId = 0;
        cache.cells.insert(CellAddr{0, 0}.key(), 7.0); cache.cells.insert(CellAddr{1, 0}.key(), 9.0); link.caches.append(cache); book.externalLinks.append(link);
        QVERIFY(chartResolver(book)(QStringLiteral("[1]Remote!A1:A2"), true, &values)); QCOMPARE(values.numbers, QList<double>({7, 9}));
        QVERIFY(!chartResolver(book)(QStringLiteral("[2]Missing!A1:A2"), true, &values));
    }
    void expressionsHaveNoEvaluationSideEffects()
    {
        Workbook book; book.addSheet(QStringLiteral("Data"));
        auto probe = std::make_shared<ChartProbe>(); book.setUserFunctions(probe);
        book.setCellInput(0, {0, 0}, QStringLiteral("=PROBE()"));
        book.setDefinedNames({{QStringLiteral("Callback"), -1, QStringLiteral("PROBE()"), {}, false, {}},
                              {QStringLiteral("RandomValue"), -1, QStringLiteral("RAND()"), {}, false, {}},
                              {QStringLiteral("RandomLambda"), -1, QStringLiteral("LAMBDA(x,RAND()+x)"), {}, false, {}},
                              {QStringLiteral("CallbackLambda"), -1, QStringLiteral("LAMBDA(x,PROBE()+x)"), {}, false, {}}});
        probe->calls = 0;
        const QRandomGenerator before(*QRandomGenerator::global());
        Chart::CellData data;
        for (const auto &formula : {QStringLiteral("PROBE()"), QStringLiteral("Callback"), QStringLiteral("CallbackLambda(1)"),
                                   QStringLiteral("RAND()"), QStringLiteral("RANDBETWEEN(1,9)"), QStringLiteral("RANDARRAY(2,2)"),
                                   QStringLiteral("RandomValue"), QStringLiteral("RandomLambda(2)"), QStringLiteral("MAP({1,2},RAND)"),
                                   QStringLiteral("IF(TRUE,PROBE(),1)")}) {
            QVERIFY2(!chartSourceAvailable(book, formula, 0), qPrintable(formula));
            QVERIFY2(!chartResolver(book)(formula, true, &data), qPrintable(formula));
        }
        QVERIFY(chartResolver(book)(QStringLiteral("Data!A1"), true, &data)); QCOMPARE(data.numbers, QList<double>({42}));
        Chart::NewSeries series; series.values = {7}; series.valueFormula = QStringLiteral("Callback");
        Chart::NewChart request; request.kindId = QStringLiteral("histogram"); request.series = {series};
        auto tree = Chart::newChartSpace(request); const auto original = Ooxml::serializeDocument(*tree);
        QVERIFY(!Chart::refreshCaches(*tree, chartResolver(book))); QCOMPARE(Ooxml::serializeDocument(*tree), original);
        ChartSpec chart; setChartTree(chart, tree); QCOMPARE(chartModel(chart, book).series[0].values, QList<double>({7}));
        QCOMPARE(probe->calls, 0); QVERIFY(before == *QRandomGenerator::global());
    }
    void formulasWithoutCachesRemainLive()
    {
        Workbook book; book.addSheet(QStringLiteral("Data"));
        for (int row = 0; row < 3; ++row) book.setCellInput(0, {row, 0}, QString::number(row + 2));
        book.setDefinedNames({{QStringLiteral("_xlchart.v1.0"), -1, QStringLiteral("Data!$A$1:$A$3"), {}, true, {}}});
        Chart::NewSeries series; series.valueFormula = QStringLiteral("_xlchart.v1.0"); Chart::NewChart request; request.kindId = QStringLiteral("boxWhisker"); request.series = {series};
        auto tree = Chart::newChartSpace(request); tree->child(Chart::Ex::ns(), u"chartData")->child(Chart::Ex::ns(), u"data")->child(Chart::Ex::ns(), u"numDim")->removeChildren(Chart::Ex::ns(), u"lvl");
        ChartSpec chart; setChartTree(chart, tree); QCOMPARE(chart.series[0].valRange, QStringLiteral("_xlchart.v1.0"));
        QCOMPARE(chartModel(chart, book).series[0].values, QList<double>({2, 3, 4}));
        QVERIFY(Chart::refreshCaches(*tree, chartResolver(book))); QCOMPARE(Chart::readModel(*tree).series[0].values, QList<double>({2, 3, 4}));
    }
};
QTEST_GUILESS_MAIN(ChartSourcesTest)
#include "tst_calc_chart_sources.moc"
