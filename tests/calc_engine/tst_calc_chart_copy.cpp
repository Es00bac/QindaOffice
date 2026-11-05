// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_copy.h"
#include "chart_data.h"
#include "chart_doc.h"
#include "chart_new.h"
#include "chart_xml.h"
#include "structure.h"
#include <QtTest>

using namespace QindaOffice;
using namespace QindaOffice::Calc;

class ChartCopyTest : public QObject {
    Q_OBJECT
private slots:
    void copiesIndependentTrees_data()
    {
        QTest::addColumn<QString>("kind");
        for (const char *kind : {"column.clustered", "histogram", "treemap"}) QTest::newRow(kind) << QString::fromLatin1(kind);
    }
    void copiesIndependentTrees()
    {
        QFETCH(QString, kind);
        Workbook book; book.addSheet(QStringLiteral("Source Data")); book.addSheet(QStringLiteral("Other"));
        Chart::NewSeries values; values.name = QStringLiteral("Sample"); values.nameFormula = QStringLiteral("'Source Data'!$B$1");
        values.categoryFormula = QStringLiteral("Other!$A$2:$A$3"); values.valueFormula = QStringLiteral("('Source Data'!$B$2,'Source Data'!$B$4)"); values.values = {3, 7};
        Chart::NewChart made; made.kindId = kind; made.series = {values};
        ChartSpec source; source.sheet = 0; source.anchorRow = 8; source.widthPx = 600; source.info.name = QStringLiteral("Distribution");
        setChartTree(source, Chart::newChartSpace(made));
        auto provenance = std::make_shared<ChartPart>(*source.part); provenance->sourcePart = QStringLiteral("xl/charts/chart1.xml");
        provenance->sourceSheet = QStringLiteral("xl/worksheets/sheet1.xml"); provenance->sourceObject = 4; source.part = provenance;
        book.charts = {source}; ChartSpec later = source; later.sheet = 1; book.charts.append(later);
        QVERIFY(insertSheetAt(book, 1, QStringLiteral("Copy O'Brien"))); QCOMPARE(book.charts[1].sheet, 2);
        const QByteArray before = Ooxml::serializeDocument(*book.charts[0].part->tree);
        QCOMPARE(copySheetCharts(book, 0, 1), 1); QCOMPARE(book.charts.size(), 3);
        const auto &copy = book.charts[2]; QCOMPARE(copy.sheet, 1); QCOMPARE(copy.anchorRow, 8); QCOMPARE(copy.widthPx, 600);
        QCOMPARE(copy.part->sourcePart, provenance->sourcePart); QVERIFY(copy.part->sourceSheet.isEmpty()); QCOMPARE(copy.part->sourceObject, -1);
        QVERIFY(copy.part->tree != book.charts[0].part->tree); QVERIFY(copy.geometryEdited);
        const auto refs = Chart::seriesRefs(*copy.part->tree);
        QVERIFY(refs[0].valueFormula.contains(QStringLiteral("'Copy O''Brien'!$B$2")));
        QVERIFY(refs[0].valueFormula.contains(QStringLiteral("'Copy O''Brien'!$B$4")));
        QCOMPARE(refs[0].categoryFormula, values.categoryFormula);
        QCOMPARE(Ooxml::serializeDocument(*book.charts[0].part->tree), before);
        Chart::Doc edit(*copy.part->tree); QVERIFY(edit.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Edited copy")));
        setChartTree(book.charts[2], edit.tree()); QCOMPARE(Ooxml::serializeDocument(*book.charts[0].part->tree), before);
        QCOMPARE(copySheetCharts(book, -1, 1), 0); QCOMPARE(copySheetCharts(book, 0, 0), 0);
    }
    void externalAndUnqualifiedReferences()
    {
        Workbook book; book.addSheet(QStringLiteral("Original")); book.addSheet(QStringLiteral("Copy"));
        Chart::NewSeries series; series.valueFormula = QStringLiteral("B2:B3"); series.values = {1, 2};
        series.categoryFormula = QStringLiteral("'[Remote.xlsx]Original'!$A$2:$A$3");
        Chart::NewChart made; made.series = {series}; ChartSpec chart; setChartTree(chart, Chart::newChartSpace(made)); book.charts.append(chart);
        QCOMPARE(copySheetCharts(book, 0, 1), 1);
        const auto refs = Chart::seriesRefs(*book.charts.last().part->tree);
        QCOMPARE(refs[0].valueFormula, QStringLiteral("Copy!B2:B3")); QCOMPARE(refs[0].categoryFormula, series.categoryFormula);
    }
    void copiedPivotBinding()
    {
        Workbook book; book.addSheet(QStringLiteral("Source")); book.addSheet(QStringLiteral("Copy")); book.addSheet(QStringLiteral("Elsewhere"));
        PivotTable pivot; pivot.name = QStringLiteral("PivotTable1"); book.sheetAt(0).mutablePivots().append(pivot);
        pivot.name = QStringLiteral("PivotTable2"); book.sheetAt(1).mutablePivots().append(pivot);
        pivot.name = QStringLiteral("ExternalPivot"); book.sheetAt(2).mutablePivots().append(pivot);
        Chart::NewSeries series; series.values = {1, 2}; series.valueFormula = QStringLiteral("Source!$A$1:$A$2"); Chart::NewChart made; made.series = {series};
        for (const auto &sourceName : {QStringLiteral("[Old.xlsx]Source!PivotTable1"), QStringLiteral("Elsewhere!ExternalPivot")}) {
            auto tree = Chart::newChartSpace(made); auto binding = Chart::Xml::make(QStringLiteral("pivotSource"));
            auto name = Chart::Xml::make(QStringLiteral("name")); name->appendText(sourceName); binding->appendElement(name);
            Chart::Xml::replaceChild(*tree, QStringLiteral("pivotSource"), binding);
            ChartSpec chart; chart.pivotSource = sourceName; setChartTree(chart, tree); book.charts.append(chart);
        }
        QCOMPARE(copySheetCharts(book, 0, 1, {{QStringLiteral("PivotTable1"), QStringLiteral("PivotTable2")}}), 2);
        QCOMPARE(book.charts[2].pivotSource, QStringLiteral("Copy!PivotTable2"));
        QCOMPARE(Chart::readModel(*book.charts[2].part->tree).pivotSource, QStringLiteral("Copy!PivotTable2"));
        QCOMPARE(book.charts[3].pivotSource, QStringLiteral("Elsewhere!ExternalPivot"));
        QCOMPARE(book.charts[0].pivotSource, QStringLiteral("[Old.xlsx]Source!PivotTable1"));
        QCOMPARE(Chart::seriesRefs(*book.charts[3].part->tree)[0].valueFormula, series.valueFormula);
        book.charts[0].pivotSource.clear(); // canonical XML still owns the binding
        QCOMPARE(copySheetCharts(book, 0, 1), 2); // a read-only/nonduplicated pivot keeps its source cells
        QCOMPARE(Chart::seriesRefs(*book.charts[4].part->tree)[0].valueFormula, series.valueFormula);
        QCOMPARE(book.charts[4].pivotSource, QStringLiteral("[Old.xlsx]Source!PivotTable1"));
    }
};
QTEST_GUILESS_MAIN(ChartCopyTest)
#include "tst_calc_chart_copy.moc"
