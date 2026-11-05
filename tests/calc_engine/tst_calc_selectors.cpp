// SPDX-License-Identifier: GPL-3.0-or-later
#include "pivot_fixture.h"
#include "pivot_cache.h"
#include "pivot_source_filters.h"
#include "selector.h"
#include "selector_edit.h"
#include "selector_author.h"
#include "selector_remap.h"
#include "selector_sync.h"
#include "pivot_items.h"
#include "structure.h"
#include "table_edit.h"
#include "table_design.h"
#include "filter_apply.h"
#include "functions/functions.h"
#include <limits>

using namespace PivotTest;
class CalcSelectorsTest : public QObject {
    Q_OBJECT
private slots:
    void refreshRemapsNewAndMissingMembersAndTimelineBounds()
    {
        Workbook book; fillSales(book); const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](auto &p, const auto &cache) { pivotPlaceField(p, cache, 0, PivotArea::Rows); pivotPlaceField(p, cache, 3, PivotArea::Values); }));
        SelectorRequest request; request.pivot = ref; request.fieldName = QStringLiteral("Region"); request.placement.sheet = 1;
        QString error; QVERIFY(createSelectors(book, {request}, &error).size() == 1);
        const auto id = book.selectorCaches.first().id;
        QVERIFY(setSelectorSelection(book, id, {QStringLiteral("East")}, false, &error));
        book.setCellValue(0, {2, 0}, QStringLiteral("South"));
        QVERIFY2(refreshPivotCache(book, cacheOf(book, ref).id, &error), qPrintable(error));
        QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->first(), Value(68.0)); // East plus the newly included South
        auto settings = *selectorCacheOf(book, id); settings.includeNewItems = false;
        QVERIFY(applySelectorChanges(book, {{settings, {}, {}}}, &error));
        book.setCellValue(0, {4, 0}, QStringLiteral("Central"));
        QVERIFY(refreshPivotCache(book, cacheOf(book, ref).id, &error));
        QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->first(), Value(68.0));
        bool retained = false;
        for (const auto &item : selectorItems(book, *selectorCacheOf(book, id)))
            if (item.value == Value(QStringLiteral("North"))) { retained = true; QVERIFY(!item.hasData); }
        QVERIFY(retained);
        request.fieldName = QStringLiteral("Date"); request.kind = SelectorKind::Timeline;
        QVERIFY2(createSelectors(book, {request}, &error).size() == 1, qPrintable(error));
        const auto timeline = book.selectorCaches.last().id;
        book.setCellValue(0, {6, 2}, serialFromDate(QDate(2026, 8, 1)));
        QVERIFY2(refreshPivotCache(book, cacheOf(book, ref).id, &error), qPrintable(error));
        QCOMPARE(selectorDateBounds(book, *selectorCacheOf(book, timeline))->last, QDate(2026, 8, 1));
    }
    void calculatedItemRenameAndRemovalRetainSelectorIdentity()
    {
        Workbook book; fillSales(book); const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](auto &p, const auto &cache) { pivotPlaceField(p, cache, 0, PivotArea::Rows); pivotPlaceField(p, cache, 3, PivotArea::Values); }));
        QString error;
        QVERIFY(setPivotCalculatedItem(book, ref, 0, -1, QStringLiteral("Forecast"), QStringLiteral("East*2"), &error));
        SelectorRequest request; request.pivot = ref; request.fieldName = QStringLiteral("Region"); request.placement.sheet = 1;
        QVERIFY(createSelectors(book, {request}, &error).size() == 1);
        const auto id = book.selectorCaches.first().id;
        QVERIFY(setSelectorSelection(book, id, {QStringLiteral("Forecast")}, false, &error));
        QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->first(), Value(96.0));
        QVERIFY2(setPivotCalculatedItem(book, ref, 0, 3, QStringLiteral("Plan"), QStringLiteral("East*3"), &error), qPrintable(error));
        QCOMPARE(selectorCacheOf(book, id)->selected, QList<Value>{QStringLiteral("Plan")});
        QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->first(), Value(144.0));
        QVERIFY2(removePivotCalculatedItem(book, ref, 0, 3, &error), qPrintable(error));
        QVERIFY(selectorCacheOf(book, id)->selected.isEmpty());
    }
    void sourceRenamesAndReportMovesKeepConnections()
    {
        Workbook book; fillSales(book); QString error;
        QVERIFY(createTable(book, 0, {{0, 0}, {6, 4}}, &error));
        SelectorRequest source; source.tableName = book.sheetAt(0).tables().first().name;
        source.fieldName = QStringLiteral("Product"); source.placement.sheet = 1;
        QVERIFY(createSelectors(book, {source}, &error).size() == 1);
        QVERIFY(renameTable(book, 0, 0, QStringLiteral("NewSales"), &error));
        QVERIFY(setTableAwareInput(book, 0, {0, 1}, QStringLiteral("Fruit")));
        QCOMPARE(book.selectorCaches.first().tableName, QStringLiteral("NewSales"));
        QCOMPARE(book.selectorCaches.first().fieldName, QStringLiteral("Fruit"));
        QVERIFY(setSelectorSelection(book, book.selectorCaches.first().id, {QStringLiteral("Pear")}, false, &error));
        for (int row = 1; row <= 6; ++row) QCOMPARE(book.sheetAt(0).isRowHidden(row), row != 2 && row != 3);
        const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](auto &p, const auto &cache) { pivotPlaceField(p, cache, 0, PivotArea::Rows); pivotPlaceField(p, cache, 3, PivotArea::Values); }));
        source = {}; source.pivot = ref; source.fieldName = QStringLiteral("Region"); source.placement.sheet = 1;
        QVERIFY(createSelectors(book, {source}, &error).size() == 1);
        const auto pivotId = pivot(book, ref).id; const auto cacheId = book.selectorCaches.last().id;
        book.addSheet(QStringLiteral("Moved report"));
        QVERIFY2(movePivotTable(book, ref, 2, {0, 0}, &error), qPrintable(error));
        QCOMPARE(selectorCacheOf(book, cacheId)->pivotIds, QList<QUuid>{pivotId});
        QVERIFY(removePivotTable(book, {2, 0}));
        QVERIFY(selectorCacheOf(book, cacheId)->pivotIds.isEmpty());
    }
    void tableViewInsertionPreservesCustomFilterAndClearOverridesIt()
    {
        Workbook book; fillSales(book); QString error; QVERIFY(createTable(book, 0, {{0, 0}, {6, 4}}, &error));
        auto tables = book.sheetAt(0).tables();
        tables[0].filter.columns.insert(1, valuesFilter({QStringLiteral("Pear")}, false));
        book.sheetAt(0).setTables(tables); applyFilters(book, 0);
        SelectorRequest request; request.tableName = tables.first().name; request.fieldName = QStringLiteral("Product"); request.placement.sheet = 1;
        QVERIFY(createSelectors(book, {request}, &error).size() == 1);
        QCOMPARE(book.sheetAt(0).tables().first().filter, tables.first().filter);
        const auto id = book.selectorCaches.first().id;
        QVERIFY(setSelectorSelection(book, id, {}, true, &error));
        // A later ordinary table filter must still be cleared even when the
        // selector cache's last explicit selection already was All.
        book.sheetAt(0).setTables(tables); applyFilters(book, 0);
        QVERIFY(setSelectorSelection(book, id, {}, true, &error));
        for (int row = 1; row <= 6; ++row) QVERIFY(!book.sheetAt(0).isRowHidden(row));
    }

    void manualFieldFiltersPropagateThroughOverlappingConnections()
    {
        Workbook book; fillSales(book); const auto first = makePivot(book);
        QVERIFY(change(book, first, [](auto &p, const auto &cache) { pivotPlaceField(p, cache, 0, PivotArea::Rows); pivotPlaceField(p, cache, 3, PivotArea::Values); }));
        QString error;
        for (int s = 2; s <= 3; ++s) {
            book.addSheet(QStringLiteral("Report%1").arg(s)); auto copied = pivot(book, first);
            copied.id = QUuid::createUuid(); copied.name = QStringLiteral("Pivot%1").arg(s);
            book.sheetAt(s).mutablePivots().append(copied); QVERIFY(renderPivotTable(book, {s, 0}, &error));
        }
        QList<SelectorChange> changes;
        for (int i = 0; i < 3; ++i) {
            SelectorCache cache; cache.name = QStringLiteral("Slicer%1").arg(i); cache.cacheId = cacheOf(book, first).id;
            cache.fieldName = QStringLiteral("Region"); cache.pivotIds = {pivot(book, {qMin(i + 1, 3), 0}).id};
            if (i < 2) cache.pivotIds.append(pivot(book, {i + 2, 0}).id);
            changes.append({cache, {}, {}});
        }
        QVERIFY2(applySelectorChanges(book, changes, &error), qPrintable(error));
        QVERIFY2(setSelectorSelection(book, changes.first().cache.id, {QStringLiteral("East")}, false, &error), qPrintable(error));
        for (int s = 1; s <= 3; ++s) QCOMPARE(pivot(book, {s, 0}).result->valuesAt(0, 0)->first(), Value(48.0));
        auto original = pivot(book, first), edited = original;
        edited.fields[0].hidden = {0, 1}; // leave North only
        const auto selectors = selectorChangesForPivot(book, original, edited);
        QVERIFY2(applySelectorChanges(book, selectors, &error, {{edited.id, edited}}), qPrintable(error));
        for (int s = 1; s <= 3; ++s) QCOMPARE(pivot(book, {s, 0}).result->valuesAt(0, 0)->first(), Value(5.0));
        auto a = book.selectorCaches.at(0), b = book.selectorCaches.at(1); a.selected = {QStringLiteral("East")}; b.selected = {QStringLiteral("West")};
        const auto before = book.selectorCaches;
        QVERIFY(!applySelectorChanges(book, {{a, {}, {}}, {b, {}, {}}}, &error)); QCOMPARE(book.selectorCaches, before);
    }

    void nonAxisSelectionFiltersSource()
    {
        Workbook book;
        fillSales(book);
        const auto cache = *readPivotSource(book, salesSource());
        PivotTable pivot;
        pivotNormalize(pivot, cache);
        pivotPlaceField(pivot, cache, 0, PivotArea::Rows);
        pivotPlaceField(pivot, cache, 3, PivotArea::Values);
        PivotSourceFilter filter;
        filter.field = QStringLiteral("Product");
        filter.all = false;
        filter.selected = {QStringLiteral("Pear")};
        const auto domain = preparePivotSourceFilters(cache, pivot, {filter});
        QVERIFY(domain.problem.isEmpty());
        QCOMPARE(domain.sourceAllowed, QVector<bool>({false, true, true, false, false, false}));
        QVERIFY(domain.hiddenAxisItems.isEmpty());
    }
    void axisSelectionKeepsNamedFormulaOperands()
    {
        Workbook book;
        fillSales(book);
        auto cache = *readPivotSource(book, salesSource());
        cache.fields[0].items.append(QStringLiteral("Forecast"));
        cache.fields[0].calculated.insert(3);
        PivotTable pivot;
        pivotNormalize(pivot, cache);
        pivotPlaceField(pivot, cache, 0, PivotArea::Rows);
        PivotSourceFilter filter;
        filter.field = QStringLiteral("Region");
        filter.all = false;
        filter.selected = {QStringLiteral("Forecast")};
        const auto domain = preparePivotSourceFilters(cache, pivot, {filter});
        QVERIFY(domain.problem.isEmpty());
        QCOMPARE(domain.sourceAllowed, QVector<bool>(6, true));
        QCOMPARE(domain.hiddenAxisItems.value(0), QSet<qint32>({0, 1, 2}));
    }
    void timelineUsesRawDatesAndWholeLastDay()
    {
        Workbook book;
        fillSales(book);
        auto cache = *readPivotSource(book, salesSource());
        QString error;
        const auto automatic = std::numeric_limits<double>::quiet_NaN();
        QVERIFY(!pivotGroupField(cache, 2, {PivotGroupBy::Months}, automatic, automatic, 1, &error).isEmpty());
        PivotTable pivot;
        pivotNormalize(pivot, cache);
        pivotPlaceField(pivot, cache, 2, PivotArea::Rows);
        PivotSourceFilter filter;
        filter.field = QStringLiteral("Date");
        filter.dateFrom = serialFromDate(QDate(2024, 3, 1));
        filter.dateUntil = serialFromDate(QDate(2024, 12, 1));
        const auto domain = preparePivotSourceFilters(cache, pivot, {filter});
        QVERIFY(domain.problem.isEmpty());
        QCOMPARE(domain.sourceAllowed, QVector<bool>({false, false, true, true, true, false}));
        QVERIFY(domain.hiddenAxisItems.isEmpty());
    }
    void connectedReportsFilterUnplottedFieldsAtomically()
    {
        Workbook book;
        fillSales(book);
        const auto first = makePivot(book);
        QVERIFY(change(book, first, [](PivotTable &p, const PivotCache &cache) {
            pivotPlaceField(p, cache, 0, PivotArea::Rows);
            pivotPlaceField(p, cache, 3, PivotArea::Values);
        }));
        const qint32 secondSheet = book.sheetCount();
        book.addSheet(QStringLiteral("Second report"));
        auto copied = pivot(book, first);
        copied.id = QUuid::createUuid();
        copied.name = QStringLiteral("SecondPivot");
        copied.sourcePart.clear();
        copied.readFingerprint.clear();
        book.sheetAt(secondSheet).mutablePivots().append(copied);
        const PivotRef second{secondSheet, 0};
        QString error;
        QVERIFY2(renderPivotTable(book, second, &error), qPrintable(error));
        SelectorCache selector;
        selector.name = QStringLiteral("Slicer_Product");
        selector.cacheId = cacheOf(book, first).id;
        selector.fieldName = QStringLiteral("Product");
        selector.pivotIds = {pivot(book, first).id, pivot(book, second).id};
        selector.all = false;
        selector.selected = {QStringLiteral("Pear")};
        QVERIFY2(applySelectorChanges(book, {{selector, {}, {}}}, &error), qPrintable(error));
        for (const auto ref : {first, second}) QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->first(), Value(50.0));
        QCOMPARE(book.definedNames().last().formula, QStringLiteral("#N/A"));
        const CellAddr stop{pivot(book, second).extent.bottomRight.row + 1, pivot(book, second).extent.topLeft.col};
        book.setCellValue(secondSheet, stop, QStringLiteral("Keep"));
        const auto before = book.selectorCaches;
        QVERIFY(!setSelectorSelection(book, selector.id, {}, true, &error));
        QCOMPARE(book.selectorCaches, before);
        for (const auto ref : {first, second}) QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->first(), Value(50.0));
        QCOMPARE(book.cellValue(secondSheet, stop.row, stop.col), Value(QStringLiteral("Keep")));
        book.setCellValue(secondSheet, stop, Value{});
        QVERIFY2(setSelectorSelection(book, selector.id, {}, true, &error), qPrintable(error));
        for (const auto ref : {first, second}) QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->first(), Value(80.0));
    }
    void tableSlicerUsesNativeValueFilters()
    {
        Workbook book;
        fillSales(book);
        QString error;
        QVERIFY2(createTable(book, 0, {{0, 0}, {6, 4}}, &error), qPrintable(error));
        SelectorCache selector;
        selector.name = QStringLiteral("Slicer_TableProduct");
        selector.tableName = book.sheetAt(0).tables().first().name;
        selector.fieldName = QStringLiteral("Product");
        selector.all = false;
        selector.selected = {QStringLiteral("Pear")};
        QVERIFY2(applySelectorChanges(book, {{selector, {}, {}}}, &error), qPrintable(error));
        for (int row = 1; row <= 6; ++row) QCOMPARE(book.sheetAt(0).isRowHidden(row), row != 2 && row != 3);
        const auto items = selectorItems(book, *selectorCacheOf(book, selector.id), &error);
        QCOMPARE(items.size(), 2);
        QVERIFY(items.first().hasData && items.last().hasData); // own filter does not gray its other item
        QVERIFY2(setSelectorSelection(book, selector.id, {}, true, &error), qPrintable(error));
        for (int row = 1; row <= 6; ++row) QVERIFY(!book.sheetAt(0).isRowHidden(row));
    }
    void timelineRequiresDedicatedCacheAndFiltersGroupedDates()
    {
        Workbook book;
        fillSales(book);
        const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](PivotTable &p, const PivotCache &cache) {
            pivotPlaceField(p, cache, 2, PivotArea::Rows);
            pivotPlaceField(p, cache, 3, PivotArea::Values);
        }));
        QString error;
        const auto automatic = std::numeric_limits<double>::quiet_NaN();
        QVERIFY2(pivotGroup(book, ref, 2, {PivotGroupBy::Months}, automatic, automatic, 1, &error), qPrintable(error));
        SelectorCache selector;
        selector.name = QStringLiteral("Timeline_Date");
        selector.kind = SelectorKind::Timeline;
        selector.cacheId = cacheOf(book, ref).id;
        selector.fieldName = QStringLiteral("Date");
        selector.pivotIds = {pivot(book, ref).id};
        selector.dateSelection = TimelineRange{QDate(2024, 3, 1), QDate(2024, 11, 30)};
        selector.all = false;
        QVERIFY(!applySelectorChanges(book, {{selector, {}, {}}}, &error));
        QVERIFY(book.selectorCaches.isEmpty());
        auto timeline = cacheOf(book, ref);
        timeline.id = nextPivotCacheId(book);
        timeline.timelineData = true;
        timeline.sourcePart.clear();
        timeline.readFingerprint.clear();
        selector.timelineCacheId = timeline.id;
        QVERIFY2(applySelectorChanges(book, {{selector, {}, timeline}}, &error), qPrintable(error));
        QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->first(), Value(42.0));
        QVERIFY2(setTimelineSelection(book, selector.id, std::nullopt, &error), qPrintable(error));
        QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->first(), Value(80.0));
    }
    void authoringReusesCachesAndRefusesWholeInvalidRequest()
    {
        Workbook book;
        fillSales(book);
        const auto ref = makePivot(book);
        DrawingAnchor placement;
        placement.sheet = ref.sheet;
        placement.anchorCol = 6;
        const SelectorRequest region{SelectorKind::Slicer, ref, {}, QStringLiteral("Region"), placement};
        const SelectorRequest product{SelectorKind::Slicer, ref, {}, QStringLiteral("Product"), placement};
        auto invalid = product;
        invalid.fieldName = QStringLiteral("Missing");
        QString error;
        QVERIFY(createSelectors(book, {region, invalid}, &error).isEmpty());
        QVERIFY(book.selectorCaches.isEmpty());
        QVERIFY(book.selectorViews.isEmpty());
        QVERIFY(book.definedNames().isEmpty());
        const auto views = createSelectors(book, {region, product}, &error);
        QVERIFY2(views.size() == 2, qPrintable(error));
        QCOMPARE(book.selectorCaches.size(), 2);
        QCOMPARE(book.selectorViews.size(), 2);
        const auto sharedCache = selectorViewOf(book, views.last())->cache;
        const auto another = createSelectors(book, {product}, &error);
        QVERIFY2(another.size() == 1, qPrintable(error));
        QCOMPARE(book.selectorCaches.size(), 2);
        QCOMPARE(book.selectorViews.size(), 3);
        QCOMPARE(selectorViewOf(book, another.first())->cache, sharedCache);
        QVERIFY(another.first() != views.last());
        QVERIFY(selectorViewOf(book, another.first())->name != selectorViewOf(book, views.last())->name);
        const SelectorRequest date{SelectorKind::Timeline, ref, {}, QStringLiteral("Date"), placement};
        const auto timelineViews = createSelectors(book, {date}, &error);
        QVERIFY2(timelineViews.size() == 1, qPrintable(error));
        const auto *timeline = selectorCacheOf(book, selectorViewOf(book, timelineViews.first())->cache);
        QVERIFY(timeline && timeline->timelineCacheId != timeline->cacheId);
        QVERIFY(pivotCacheOf(book, timeline->timelineCacheId)->timelineData);
    }
    void calendarBucketsRespectLeapYearsAndLevels()
    {
        QCOMPARE(timelineBucketRange(QDate(2024, 2, 15), TimelineLevel::Month), (TimelineRange{QDate(2024, 2, 1), QDate(2024, 2, 29)}));
        QCOMPARE(timelineBucketRange(QDate(2025, 12, 5), TimelineLevel::Quarter), (TimelineRange{QDate(2025, 10, 1), QDate(2025, 12, 31)}));
        const QList<SelectorItem> data{{serialFromDate(QDate(2024, 2, 29)), {}, true, true}};
        const auto buckets = timelineBuckets(data, TimelineLevel::Month, QDate(2024, 1, 18), 3,
            TimelineRange{QDate(2024, 2, 10), QDate(2024, 2, 20)});
        QCOMPARE(buckets.size(), 3);
        QVERIFY(!buckets.at(0).hasData && !buckets.at(0).selected);
        QVERIFY(buckets.at(1).hasData && buckets.at(1).selected);
        QCOMPARE(buckets.at(2).dates.first, QDate(2024, 3, 1));
    }
};
QTEST_GUILESS_MAIN(CalcSelectorsTest)
#include "tst_calc_selectors.moc"
