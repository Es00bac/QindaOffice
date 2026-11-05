// SPDX-License-Identifier: GPL-3.0-or-later
#include "pivot_fixture.h"
#include "pivot_cache.h"
#include "pivot_item_compute.h"
#include "pivot_items.h"
#include <limits>

using namespace PivotTest;
namespace {
struct Report {
    PivotCache cache;
    PivotTable pivot;
    Report()
    {
        Workbook book;
        fillSales(book);
        cache = *readPivotSource(book, salesSource());
        pivotNormalize(pivot, cache);
        pivotPlaceField(pivot, cache, 0, PivotArea::Rows);
        pivotPlaceField(pivot, cache, 1, PivotArea::Columns);
        pivotPlaceField(pivot, cache, 3, PivotArea::Values);
    }
    qint32 add(qint32 field, const QString &name, const QString &formula)
    {
        auto &source = cache.fields[field];
        const qint32 item = qint32(source.items.size());
        source.items.append(name);
        source.calculated.insert(item);
        cache.calculatedItems.append({-1, formula, {{field, {item}, true}}, {}});
        pivotNormalize(pivot, cache);
        return item;
    }
    PivotResult run() const { return computePivot(cache, pivot); }
};
Value at(const PivotResult &result, qint32 row, qint32 col, qint32 data = 0)
{
    const qint32 r = row < 0 ? 0 : result.rows.byPath.value(QVector<qint32>{row}, -1);
    const qint32 c = col < 0 ? 0 : result.cols.byPath.value(QVector<qint32>{col}, -1);
    const auto *values = result.valuesAt(r, c);
    return values && data < values->size() ? values->at(data) : Value(Err::Ref);
}
}

class CalcPivotItemsTest : public QObject {
    Q_OBJECT
private slots:
    void membersTotalsAndHiddenReferences()
    {
        Report report;
        const auto south = report.add(0, QStringLiteral("South"), QStringLiteral("East+West"));
        auto result = report.run();
        QVERIFY2(result.calculationProblem.isEmpty(), qPrintable(result.calculationProblem));
        QCOMPARE(at(result, south, 0), Value(25.0));
        QCOMPARE(at(result, south, 1), Value(50.0));
        QCOMPARE(at(result, south, -1), Value(75.0));
        QCOMPARE(at(result, -1, -1), Value(155.0));
        report.pivot.fields[0].hidden = {0, 1}; // explicitly named inputs remain usable
        result = report.run();
        QCOMPARE(at(result, south, -1), Value(75.0));
        QCOMPARE(at(result, -1, -1), Value(80.0)); // North5 + calculated75
        QVERIFY(!result.rows.byPath.contains(QVector<qint32>{0}));
    }
    void sixStatisticsAndFractionalCounts_data()
    {
        QTest::addColumn<int>("function");
        QTest::addColumn<double>("apple");
        QTest::addColumn<double>("grand");
        QTest::newRow("sum") << int(PivotFunction::Sum) << 27.0 << 152.0;
        QTest::newRow("count") << int(PivotFunction::Count) << 3.0 << 10.5;
        QTest::newRow("count-numbers") << int(PivotFunction::CountNums) << 3.0 << 10.5;
        QTest::newRow("minimum") << int(PivotFunction::Min) << 12.0 << 5.0;
        QTest::newRow("maximum") << int(PivotFunction::Max) << 15.0 << 45.0;
        QTest::newRow("product") << int(PivotFunction::Product) << 120.0 << 9072000000.0;
    }
    void sixStatisticsAndFractionalCounts()
    {
        QFETCH(int, function);
        QFETCH(double, apple);
        QFETCH(double, grand);
        Report report;
        const auto item = report.add(0, QStringLiteral("Scaled"), QStringLiteral("East*1.5"));
        report.pivot.dataFields[0].function = PivotFunction(function);
        const auto result = report.run();
        QVERIFY(result.calculationProblem.isEmpty());
        QCOMPARE(at(result, item, 0), Value(apple));
        QCOMPARE(at(result, -1, -1), Value(grand));
    }
    void scopeOverridesAndSolveOrder()
    {
        Report report;
        const auto region = report.add(0, QStringLiteral("South"), QStringLiteral("East*2"));
        const auto product = report.add(1, QStringLiteral("Mixed"), QStringLiteral("Apple+1"));
        auto result = report.run();
        QVERIFY(result.calculationProblem.isEmpty());
        QCOMPARE(at(result, region, product), Value(37.0)); // (18*2)+1
        report.cache.calculatedItems.swapItemsAt(0, 1);
        result = report.run();
        QCOMPARE(at(result, region, product), Value(38.0)); // (18+1)*2
        report.cache.calculatedItems.append({-1, QStringLiteral("East*3"), {{0, {region}, true}, {1, {1}, true}}, {}});
        result = report.run();
        QCOMPARE(at(result, region, 0), Value(36.0));
        QCOMPARE(at(result, region, 1), Value(90.0));
    }
    void valueFieldSpecificRule()
    {
        Report report;
        const auto region = report.add(0, QStringLiteral("South"), QStringLiteral("East*2"));
        pivotPlaceField(report.pivot, report.cache, 4, PivotArea::Values);
        report.cache.calculatedItems.append({4, QStringLiteral("East+1"), {{0, {region}, true}}, {}});
        const auto result = report.run();
        QVERIFY(result.calculationProblem.isEmpty());
        QCOMPARE(at(result, region, 0, 0), Value(36.0)); // Sales
        QCOMPARE(at(result, region, 0, 1), Value(8.0)); // Qty: East Apple1+6, then+1
    }
    void positionsFollowOrderAndVisibility()
    {
        Report report;
        const auto region = report.add(0, QStringLiteral("Previous"), QStringLiteral("Region[-1]"));
        report.pivot.fields[0].order = {0, region, 1, 2};
        QCOMPARE(at(report.run(), region, 0), Value(18.0));
        report.pivot.fields[0].order = {1, region, 0, 2};
        QCOMPARE(at(report.run(), region, 0), Value(7.0));
        report.pivot.fields[0].hidden = {1};
        QCOMPARE(at(report.run(), region, 0), Value(Err::Ref));
        report.cache.calculatedItems[0].formula = QStringLiteral("Region[1]");
        report.pivot.fields[0].order = {0, 1, 2, region};
        report.pivot.fields[0].hidden = {0};
        QCOMPARE(at(report.run(), region, 0), Value(7.0));
        for (const auto &formula : {QStringLiteral("Region[-2147483648]"), QStringLiteral("Region[+2147483647]"),
                                    QStringLiteral("Region[999999999999999999999999]")}) {
            report.cache.calculatedItems[0].formula = formula;
            QCOMPARE(at(report.run(), region, 0), Value(Err::Ref));
        }
    }
    void valueFiltersSeeCalculatedItems()
    {
        Report report;
        const auto region = report.add(0, QStringLiteral("South"), QStringLiteral("East+West"));
        PivotFilter filter;
        filter.kind = PivotFilter::Kind::Value;
        filter.op = PivotFilter::Op::Greater;
        filter.value1 = 70;
        filter.dataField = 0;
        report.pivot.fields[0].filters.append(filter);
        const auto result = report.run();
        QVERIFY(result.calculationProblem.isEmpty());
        QCOMPARE(at(result, region, -1), Value(75.0));
        QCOMPARE(at(result, -1, -1), Value(75.0));
    }
    void positionsUseDisplayedValueSortAndFilterOrder()
    {
        Report report;
        const auto region = report.add(0, QStringLiteral("Follow"), QStringLiteral("Region[1]+100"));
        report.pivot.fields[0].sort = PivotSort::Ascending;
        report.pivot.fields[0].sortData = 0;
        auto result = report.run();
        QVERIFY2(result.calculationProblem.isEmpty(), qPrintable(result.calculationProblem));
        QCOMPARE(at(result, region, 0), Value(105.0)); // first displayed member is North5
        QCOMPARE(at(result, region, -1), Value(205.0));
        report.pivot.fields[0].sort = PivotSort::Manual;
        report.pivot.fields[0].sortData = -1;
        report.cache.calculatedItems[0].formula = QStringLiteral("Region[2]*2");
        PivotFilter filter;
        filter.kind = PivotFilter::Kind::Value;
        filter.op = PivotFilter::Op::GreaterOrEqual;
        filter.value1 = 20;
        filter.dataField = 0;
        report.pivot.fields[0].filters = {filter};
        result = report.run();
        QVERIFY2(result.calculationProblem.isEmpty(), qPrintable(result.calculationProblem));
        QCOMPARE(at(result, region, -1), Value(54.0)); // second visible item is West27, not filtered North5
        QCOMPARE(at(result, -1, -1), Value(129.0));
    }
    void invalidRulesAndLayoutsRefuse()
    {
        Report report;
        report.add(0, QStringLiteral("South"), QStringLiteral("South+1"));
        QVERIFY(report.run().calculationProblem.contains(QStringLiteral("circular")));
        report.cache.calculatedItems[0].formula = QStringLiteral("East+1");
        report.pivot.dataFields[0].function = PivotFunction::Average;
        QVERIFY(!report.run().calculationProblem.isEmpty());
        report.pivot.dataFields[0].function = PivotFunction::Sum;
        report.pivot.fields[0].customSubtotals = {PivotFunction::Sum};
        QVERIFY(!report.run().calculationProblem.isEmpty());
        report.pivot.fields[0].customSubtotals.clear();
        pivotPlaceField(report.pivot, report.cache, 0, PivotArea::Filters);
        QVERIFY(!report.run().calculationProblem.isEmpty());
    }
    void sourceRecordsCannotContainCalculatedMembers()
    {
        Report report;
        const auto item = report.add(0, QStringLiteral("Forecast"), QStringLiteral("East*2"));
        report.cache.fields[0].records[0] = item;
        QVERIFY(report.run().calculationProblem.contains(QStringLiteral("source-data record")));
    }
    void authorRenameAndDeleteDependencies()
    {
        Workbook book;
        fillSales(book);
        const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](PivotTable &p, const PivotCache &cache) {
            pivotPlaceField(p, cache, 0, PivotArea::Rows);
            pivotPlaceField(p, cache, 1, PivotArea::Columns);
            pivotPlaceField(p, cache, 3, PivotArea::Values);
        }));
        QString error;
        QVERIFY2(setPivotCalculatedItem(book, ref, 0, -1, QStringLiteral("Forecast"), QStringLiteral("East*1.5"), &error), qPrintable(error));
        QVERIFY2(setPivotCalculatedItem(book, ref, 0, -1, QStringLiteral("Bonus"), QStringLiteral("Forecast+1"), &error), qPrintable(error));
        QCOMPARE(at(*pivot(book, ref).result, 3, 0), Value(27.0));
        QCOMPARE(at(*pivot(book, ref).result, 4, 0), Value(28.0));
        QVERIFY2(setPivotCalculatedItem(book, ref, 0, 3, QStringLiteral("Plan"), QStringLiteral("East*1.5"), &error), qPrintable(error));
        QVERIFY(cacheOf(book, ref).calculatedItems.last().formula.contains(QStringLiteral("Plan")));
        QCOMPARE(at(*pivot(book, ref).result, 4, 0), Value(28.0));
        QVERIFY2(removePivotCalculatedItem(book, ref, 0, 3, &error), qPrintable(error));
        QCOMPARE(at(*pivot(book, ref).result, 3, 0), Value(Err::Name));
        QVERIFY2(removePivotCalculatedItem(book, ref, 0, 3, &error), qPrintable(error));
        QVERIFY(cacheOf(book, ref).calculatedItems.isEmpty());
        QCOMPARE(at(*pivot(book, ref).result, -1, -1), Value(80.0));
    }
    void refreshRemapsMembersAndRetainsMissingFormulaInputs()
    {
        Workbook book;
        fillSales(book);
        const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](PivotTable &p, const PivotCache &cache) {
            pivotPlaceField(p, cache, 0, PivotArea::Rows);
            pivotPlaceField(p, cache, 1, PivotArea::Columns);
            pivotPlaceField(p, cache, 3, PivotArea::Values);
        }));
        QString error;
        QVERIFY(setPivotCalculatedItem(book, ref, 0, -1, QStringLiteral("Forecast"), QStringLiteral("East*1.5"), &error));
        book.setCellValue(0, {1, 0}, QStringLiteral("Central"));
        QVERIFY2(refreshPivotCache(book, cacheOf(book, ref).id, &error), qPrintable(error));
        const auto &cache = cacheOf(book, ref);
        const qint32 calculated = *cache.fields.at(0).calculated.begin();
        QCOMPARE(pivotItemCaption(cache, 0, calculated), QStringLiteral("Forecast"));
        QCOMPARE(at(*pivot(book, ref).result, calculated, 0), Value(12.0)); // remaining East Apple8 * 1.5
        for (const int row : {3, 6}) book.setCellValue(0, {row, 0}, QStringLiteral("Central"));
        QVERIFY2(refreshPivotCache(book, cacheOf(book, ref).id, &error), qPrintable(error));
        const auto &fresh = cacheOf(book, ref);
        const qint32 refreshed = *fresh.fields.at(0).calculated.begin();
        QCOMPARE(at(*pivot(book, ref).result, refreshed, 0), Value(0.0));
        QVERIFY(fresh.fields.at(0).items.contains(Value(QStringLiteral("East"))));
        QCOMPARE(at(*pivot(book, ref).result, -1, -1), Value(80.0));
    }
    void sharedExpansionPreflightsFutureExtents()
    {
        Workbook book;
        fillSales(book);
        const auto first = makePivot(book);
        QVERIFY(change(book, first, [](PivotTable &p, const PivotCache &cache) {
            pivotPlaceField(p, cache, 0, PivotArea::Columns);
            pivotPlaceField(p, cache, 3, PivotArea::Values);
        }));
        QVERIFY(movePivotTable(book, first, 1, {20, 0}));
        PivotTable second = pivot(book, first);
        second.name = nextPivotName(book);
        second.rowFields = {0};
        second.colFields.clear();
        second.location = {0, pivot(book, first).extent.bottomRight.col + 1};
        second.extent = {};
        book.sheetAt(1).mutablePivots().append(second);
        const PivotRef other{1, 1};
        QVERIFY(renderPivotTable(book, other));
        QVERIFY(movePivotTable(book, first, 1, {pivot(book, other).extent.bottomRight.row + 1, 0}));
        const auto beforeCache = pivotCacheFingerprint(cacheOf(book, first));
        const auto firstExtent = pivot(book, first).extent;
        const auto otherExtent = pivot(book, other).extent;
        const auto firstCells = grid(book, 1, firstExtent);
        const auto otherCells = grid(book, 1, otherExtent);
        QString error;
        QVERIFY(!setPivotCalculatedItem(book, first, 0, -1, QStringLiteral("Forecast"), QStringLiteral("East*1.5"), &error));
        QVERIFY(error.contains(QStringLiteral("overlap")));
        QCOMPARE(pivotCacheFingerprint(cacheOf(book, first)), beforeCache);
        QCOMPARE(pivot(book, first).extent, firstExtent);
        QCOMPARE(pivot(book, other).extent, otherExtent);
        QCOMPARE(grid(book, 1, firstExtent), firstCells);
        QCOMPARE(grid(book, 1, otherExtent), otherCells);
    }
    void ungroupKeepsUnrelatedRuleFieldIndices()
    {
        Workbook book;
        fillSales(book);
        const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](PivotTable &p, const PivotCache &cache) {
            pivotPlaceField(p, cache, 2, PivotArea::Rows);
            pivotPlaceField(p, cache, 1, PivotArea::Columns);
            pivotPlaceField(p, cache, 3, PivotArea::Values);
        }));
        QString error;
        const double automatic = std::numeric_limits<double>::quiet_NaN();
        QVERIFY2(pivotGroup(book, ref, 2, {PivotGroupBy::Months, PivotGroupBy::Years}, automatic, automatic, 1, &error), qPrintable(error));
        auto &cache = book.pivotCaches.first();
        PivotCacheField calculated;
        calculated.name = QStringLiteral("Double");
        calculated.formula = QStringLiteral("Sales*2");
        calculated.database = false;
        const qint32 measure = qint32(cache.fields.size());
        cache.fields.append(calculated);
        QVERIFY(change(book, ref, [measure](PivotTable &p, const PivotCache &c) { pivotPlaceField(p, c, measure, PivotArea::Values); }));
        QVERIFY2(setPivotCalculatedItem(book, ref, 1, -1, QStringLiteral("Combined"), QStringLiteral("Apple+Pear"), &error), qPrintable(error));
        QVERIFY2(setPivotItemRule(book, ref, {{1, {2}, true}}, measure, QStringLiteral("Apple"), &error), qPrintable(error));
        QVERIFY2(pivotUngroup(book, ref, 2, &error), qPrintable(error));
        const auto &fresh = cacheOf(book, ref);
        const qint32 changedMeasure = fresh.calculatedItems.last().dataField;
        QVERIFY(changedMeasure < measure);
        QCOMPARE(fresh.fields.at(changedMeasure).name, QStringLiteral("Double"));
        QCOMPARE(pivot(book, ref).dataFields.last().field, changedMeasure);
        QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->at(0), Value(160.0));
        QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->at(1), Value(220.0));
    }
};
QTEST_GUILESS_MAIN(CalcPivotItemsTest)
#include "tst_calc_pivot_items.moc"
