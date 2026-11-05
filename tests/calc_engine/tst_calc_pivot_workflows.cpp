// SPDX-License-Identifier: GPL-3.0-or-later
#include "pivot_fixture.h"
#include "pivot_workflows.h"
#include "pivot_chart.h"
#include "chart_data.h"
#include "chart_doc.h"
#include "structure.h"
using namespace PivotTest;

class CalcPivotWorkflowsTest : public QObject {
    Q_OBJECT
private slots:
    void pivotChartsFollowFiltersAndRefreshWithoutTotals()
    {
        Workbook book;
        fillSales(book);
        const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](PivotTable &p, const PivotCache &c) {
            pivotPlaceField(p, c, 0, PivotArea::Rows);
            pivotPlaceField(p, c, 1, PivotArea::Rows);
            pivotPlaceField(p, c, 3, PivotArea::Values);
        }));
        QString error;
        const auto chart = makePivotChart(book, ref, QStringLiteral("column.clustered"), &error);
        QVERIFY2(chart.has_value(), qPrintable(error));
        book.charts.append(*chart);
        auto model = chartModel(book.charts.first(), book);
        QCOMPARE(model.series.size(), 1);
        QCOMPARE(model.series.first().values, (QList<double>{18.0, 30.0, 5.0, 7.0, 20.0}));
        QCOMPARE(model.series.first().categories.first(), QStringLiteral("East / Apple"));
        QindaOffice::Chart::Doc format(*book.charts.first().part->tree);
        QVERIFY(format.applyStyle(8));
        const int expectedStyle = format.model().style; // gallery choice 8 maps to OOXML style 9
        setChartTree(book.charts[0], format.tree());
        QVERIFY(change(book, ref, [](PivotTable &p, const PivotCache &) { p.fields[0].hidden.insert(1); }));
        model = chartModel(book.charts.first(), book);
        QCOMPARE(model.series.first().values, (QList<double>{18.0, 30.0, 5.0}));
        QCOMPARE(model.style, expectedStyle);
        book.setCellValue(0, {1, 3}, 20.0);
        QVERIFY(refreshPivotCache(book, cacheOf(book, ref).id));
        QCOMPARE(chartModel(book.charts.first(), book).series.first().values, (QList<double>{28.0, 30.0, 5.0}));
        QVERIFY(movePivotTable(book, ref, 0, {10, 7}));
        QCOMPARE(pivotChartRef(book, book.charts.first()), (PivotRef{0, 0}));
        QCOMPARE(book.charts.first().pivotSource, QStringLiteral("Data!PivotTable1"));
        QCOMPARE(chartModel(book.charts.first(), book).series.first().values, (QList<double>{28.0, 30.0, 5.0}));
        applyStructureEdit(book, {StructureOp::InsertRows, 0, 8, 3});
        QCOMPARE(chartModel(book.charts.first(), book).series.first().values, (QList<double>{28.0, 30.0, 5.0}));
        applyStructureEdit(book, {StructureOp::InsertColumns, 0, 6, 2});
        QCOMPARE(chartModel(book.charts.first(), book).series.first().values, (QList<double>{28.0, 30.0, 5.0}));
        QVERIFY(!makePivotChart(book, {0, 0}, QStringLiteral("scatter.markers")));
        QVERIFY(removePivotTable(book, {0, 0}));
        QVERIFY(book.charts.first().pivotSource.isEmpty());
        QCOMPARE(chartModel(book.charts.first(), book).series.first().values, (QList<double>{28.0, 30.0, 5.0}));
    }
    void pivotChartFollowsSheetRenameAndDetachesOnDeletion()
    {
        Workbook book;
        fillSales(book);
        const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](PivotTable &p, const PivotCache &c) {
            pivotPlaceField(p, c, 0, PivotArea::Rows);
            pivotPlaceField(p, c, 3, PivotArea::Values);
        }));
        auto chart = makePivotChart(book, ref, QStringLiteral("line.markers"));
        QVERIFY(chart);
        chart->sheet = 0;
        book.charts.append(*chart);
        QVERIFY(renameSheet(book, 1, QStringLiteral("Summary")));
        QCOMPARE(book.charts.first().pivotSource, QStringLiteral("Summary!PivotTable1"));
        QCOMPARE(chartModel(book.charts.first(), book).series.first().values, (QList<double>{48.0, 5.0, 27.0}));
        QVERIFY(removeSheet(book, 1));
        QCOMPARE(book.charts.size(), 1);
        QVERIFY(book.charts.first().pivotSource.isEmpty());
        QCOMPARE(chartModel(book.charts.first(), book).series.first().values, (QList<double>{48.0, 5.0, 27.0}));
    }
    void recommendationsSummarizeActualData()
    {
        Workbook book;
        fillSales(book);
        const auto suggestions = recommendPivots(book, salesSource());
        QVERIFY(!suggestions.isEmpty());
        QCOMPARE(suggestions.first().layout.rowFields, QList<qint32>{1});
        QCOMPARE(suggestions.first().layout.dataFields.first().field, 3);
        QVERIFY(suggestions.first().preview.contains(QStringLiteral("Apple  |  30")));
        QVERIFY(suggestions.first().preview.contains(QStringLiteral("Pear  |  50")));
        QVERIFY(suggestions.first().preview.contains(QStringLiteral("Grand Total  |  80")));
        QCOMPARE(book.sheetCount(), 2);
        QVERIFY(book.pivotCaches.isEmpty());
        for (const auto &suggestion : suggestions) {
            for (const auto &field : suggestion.layout.dataFields) QVERIFY(field.field != 2); // dates aren't sales
        }
        QVERIFY(suggestions.last().layout.colFields.contains(0));
    }
    void textualSourcesRecommendCounts()
    {
        Workbook book;
        book.addSheet(QStringLiteral("Data"));
        book.setCellValue(0, {0, 0}, QStringLiteral("Team"));
        book.setCellValue(0, {1, 0}, QStringLiteral("A"));
        book.setCellValue(0, {2, 0}, QStringLiteral("A"));
        book.setCellValue(0, {3, 0}, QStringLiteral("B"));
        const auto suggestions = recommendPivots(book, {QStringLiteral("Data"), {{0, 0}, {3, 0}}, {}});
        QCOMPARE(suggestions.size(), 1);
        QCOMPARE(suggestions.first().layout.dataFields.first().function, PivotFunction::Count);
        QVERIFY(suggestions.first().preview.contains(QStringLiteral("A  |  2")));
    }
    void reportPagesShareCacheAndRefresh()
    {
        Workbook book;
        fillSales(book);
        const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](PivotTable &p, const PivotCache &c) {
            pivotPlaceField(p, c, 0, PivotArea::Filters);
            pivotPlaceField(p, c, 1, PivotArea::Rows);
            pivotPlaceField(p, c, 3, PivotArea::Values);
        }));
        QString error;
        const auto pages = createPivotReportPages(book, ref, 0, &error);
        QCOMPARE(pages.size(), 3);
        QCOMPARE(book.sheetCount(), 5);
        QCOMPARE(book.pivotCaches.size(), 1);
        const QList<double> expected{48.0, 27.0, 5.0};
        for (qsizetype i = 0; i < pages.size(); ++i) {
            const auto &p = pivot(book, pages.at(i));
            QCOMPARE(p.fields.at(0).pageItem, i);
            QVERIFY(!p.fields.at(0).multipleSelection);
            QCOMPARE(p.result->valuesAt(0, 0)->first(), Value(expected.at(i)));
            QVERIFY(p.sourcePart.isEmpty());
        }
        book.setCellValue(0, {1, 3}, 20.0);
        QVERIFY(refreshPivotCache(book, cacheOf(book, ref).id));
        QCOMPARE(pivot(book, pages.first()).result->valuesAt(0, 0)->first(), Value(58.0));
        QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->first(), Value(90.0));
    }
    void reportPagesNamesHiddenItemsAndAtomicFailure()
    {
        Workbook book;
        fillSales(book);
        book.renameSheetAt(1, QStringLiteral("East"));
        const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](PivotTable &p, const PivotCache &c) {
            pivotPlaceField(p, c, 0, PivotArea::Filters);
            pivotPlaceField(p, c, 3, PivotArea::Values);
            p.fields[0].hidden.insert(1);
        }));
        QString error;
        QVERIFY(createPivotReportPages(book, ref, 1, &error).isEmpty());
        QVERIFY(!error.isEmpty());
        QCOMPARE(book.sheetCount(), 2);
        const auto pages = createPivotReportPages(book, ref, 0);
        QCOMPARE(pages.size(), 2);
        QCOMPARE(book.sheetName(2), QStringLiteral("East (2)"));
        QCOMPARE(book.sheetName(3), QStringLiteral("North"));
        QVERIFY(pivot(book, pages.first()).name != pivot(book, ref).name);
    }
};
QTEST_GUILESS_MAIN(CalcPivotWorkflowsTest)
#include "tst_calc_pivot_workflows.moc"
