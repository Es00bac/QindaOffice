// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_test_support.h"
#include "pivot_chart.h"
#include "pivot_compute.h"
#include "pivot_workflows.h"
#include "structure.h"

using namespace CalcTest;
using namespace QindaOffice::Calc;

namespace {
const PivotRef original{1, 0};
const PivotRef east{2, 0};
const PivotSource source{QStringLiteral("Data"), {{0, 0}, {3, 2}}, {}};

bool seed(SpreadsheetDocument &doc)
{
    auto &book = *doc.workbook();
    book.renameSheetAt(0, QStringLiteral("Data"));
    book.addSheet(QStringLiteral("Report"));
    const QStringList rows{QStringLiteral("Region,Product,Sales"), QStringLiteral("East,Apple,10"),
                           QStringLiteral("West,Pear,20"), QStringLiteral("East,Pear,30")};
    for (int r = 0; r < rows.size(); ++r) {
        const auto cells = rows.at(r).split(QLatin1Char(','));
        for (int c = 0; c < cells.size(); ++c) doc.applyInput({r, c}, cells.at(c));
    }
    if (doc.insertPivotTable(source, false, 1, {2, 0}) != original) return false;
    if (!doc.changePivot(original, [](PivotTable &pivot, const PivotCache &cache) {
        pivotPlaceField(pivot, cache, 0, PivotArea::Filters);
        pivotPlaceField(pivot, cache, 1, PivotArea::Rows);
        pivotPlaceField(pivot, cache, 2, PivotArea::Values);
    }, QStringLiteral("Arrange"))) return false;
    if (createPivotReportPages(book, original, 0).size() != 2) return false;
    const auto chart = makePivotChart(book, east, QStringLiteral("column.clustered"));
    if (!chart) return false;
    doc.addChart(*chart);
    doc.setActiveSheet(0); // guards must use the actual target, not the active data sheet
    doc.undoStack()->clear();
    doc.setDirty(false);
    return true;
}

void protect(SpreadsheetDocument &doc, qint32 sheet, bool prohibitPivots = true)
{
    auto protection = doc.workbook()->sheetAt(sheet).protection();
    protection.enabled = true;
    protection.pivotTables = prohibitPivots;
    doc.workbook()->sheetAt(sheet).setProtection(protection);
}

Value total(const SpreadsheetDocument &doc, const PivotRef &ref)
{
    return pivotOf(*doc.workbook(), ref)->result->valuesAt(0, 0)->first();
}
}

class CalcPivotProtectionTest : public QObject {
    Q_OBJECT
private slots:
    void sharedCacheRefusal_data()
    {
        QTest::addColumn<int>("command");
        QTest::newRow("refresh") << 0;
        QTest::newRow("refresh-all") << 1;
        QTest::newRow("calculated-field") << 2;
        QTest::newRow("numeric-group") << 3;
        QTest::newRow("item-group") << 4;
        QTest::newRow("ungroup") << 5;
        QTest::newRow("calculated-item") << 6;
        QTest::newRow("delete-calculated-item") << 7;
    }
    void sharedCacheRefusal()
    {
        QFETCH(int, command);
        SpreadsheetDocument doc;
        QVERIFY(seed(doc));
        if (command == 5) QVERIFY(doc.groupPivotItems(original, 1, {0, 1}));
        if (command == 7) QVERIFY(doc.setPivotCalculatedItem(original, 1, -1, QStringLiteral("All products"), QStringLiteral("Apple+Pear")));
        protect(doc, east.sheet);
        doc.workbook()->setCellValue(0, {1, 2}, 100.0);
        doc.undoStack()->clear();
        doc.setDirty(false);
        const auto before = doc.recoverySnapshot();
        QSignalSpy changed(&doc, &SpreadsheetDocument::contentChanged);
        QSignalSpy denied(&doc, &SpreadsheetDocument::editRefused);
        bool done = false;
        switch (command) {
        case 0: done = doc.refreshPivot(original); break;
        case 1: done = doc.refreshAllPivots(); break;
        case 2: done = doc.setPivotCalculatedField(original, QStringLiteral("Double"), QStringLiteral("Sales*2")); break;
        case 3: done = doc.groupPivot(original, 2, {PivotGroupBy::Range}, 0, 100, 10); break;
        case 4: done = doc.groupPivotItems(original, 1, {0, 1}); break;
        case 5: done = doc.ungroupPivot(original, 1); break;
        case 6: done = doc.setPivotCalculatedItem(original, 1, -1, QStringLiteral("All products"), QStringLiteral("Apple+Pear")); break;
        case 7: done = doc.removePivotCalculatedItem(original, 1, 2); break;
        }
        QVERIFY(!done);
        QCOMPARE(denied.size(), 1);
        QVERIFY(denied.first().first().toString().contains(QStringLiteral("East")));
        QCOMPARE(changed.size(), 0);
        QCOMPARE(doc.undoStack()->count(), 0);
        QVERIFY(!doc.isDirty());
        QCOMPARE(doc.recoverySnapshot(), before); // cache, every output, and linked chart unchanged
    }

    void permittedProtectedSheetsRefresh()
    {
        SpreadsheetDocument doc;
        QVERIFY(seed(doc));
        protect(doc, 0); // protected source data is read, never written
        protect(doc, east.sheet, false); // Use PivotTable reports permission is enabled
        doc.workbook()->setCellValue(0, {1, 2}, 100.0);
        QSignalSpy denied(&doc, &SpreadsheetDocument::editRefused);
        QVERIFY(doc.refreshPivot({3, 0})); // refresh from another report sharing this cache
        QCOMPARE(total(doc, original), Value(150.0));
        QCOMPARE(total(doc, east), Value(130.0));
        QCOMPARE(doc.undoStack()->count(), 1);
        QCOMPARE(denied.size(), 0);
        doc.undoStack()->undo();
        QCOMPARE(total(doc, original), Value(60.0));
        QCOMPARE(total(doc, east), Value(40.0));
        QCOMPARE(doc.workbook()->cellValue(0, 1, 2), Value(100.0));
        doc.undoStack()->redo();
        QCOMPARE(total(doc, east), Value(130.0));
    }

    void refreshAllKeepsIndependentCachesAndOneUndo()
    {
        SpreadsheetDocument doc;
        QVERIFY(seed(doc));
        auto &book = *doc.workbook();
        book.addSheet(QStringLiteral("Independent"));
        const PivotRef separate = doc.insertPivotTable(source, false, 4, {2, 0});
        QVERIFY(separate.isValid());
        QVERIFY(doc.changePivot(separate, [](PivotTable &pivot, const PivotCache &cache) {
            pivotPlaceField(pivot, cache, 1, PivotArea::Rows);
            pivotPlaceField(pivot, cache, 2, PivotArea::Values);
        }, QStringLiteral("Arrange")));
        protect(doc, east.sheet);
        book.setCellValue(0, {1, 2}, 100.0);
        doc.undoStack()->clear();
        doc.setDirty(false);
        const auto chartPart = book.charts.first().part;
        bool observedComplete = false;
        connect(&doc, &SpreadsheetDocument::editRefused, &doc, [&] {
            observedComplete = total(doc, separate) == Value(150.0) && doc.undoStack()->count() == 1;
        });
        QSignalSpy changed(&doc, &SpreadsheetDocument::contentChanged);
        QSignalSpy denied(&doc, &SpreadsheetDocument::editRefused);
        QVERIFY(!doc.refreshAllPivots());
        QVERIFY(observedComplete);
        QCOMPARE(denied.size(), 1); // once per cache, not once per report
        QVERIFY(!changed.isEmpty()); // the existing Undo push also notifies the views
        QCOMPARE(total(doc, original), Value(60.0));
        QCOMPARE(total(doc, east), Value(40.0));
        QCOMPARE(total(doc, separate), Value(150.0));
        QCOMPARE(book.charts.first().part, chartPart);
        QCOMPARE(doc.undoStack()->count(), 1);
        QVERIFY(doc.isDirty());
        doc.undoStack()->undo();
        QCOMPARE(total(doc, separate), Value(60.0));
        QCOMPARE(total(doc, east), Value(40.0));
        doc.undoStack()->redo();
        QCOMPARE(total(doc, separate), Value(150.0));
        QCOMPARE(total(doc, east), Value(40.0));
    }

    void noSuccessfulRefreshDoesNotDirty()
    {
        SpreadsheetDocument doc;
        QSignalSpy changed(&doc, &SpreadsheetDocument::contentChanged);
        QVERIFY(doc.refreshAllPivots());
        QVERIFY(!doc.isDirty());
        QCOMPARE(doc.undoStack()->count(), 0);
        QVERIFY(seed(doc));
        doc.workbook()->setCellValue(0, {0, 0}, Value{}); // invalid source header
        changed.clear();
        const auto before = doc.recoverySnapshot();
        QVERIFY(!doc.refreshAllPivots());
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(changed.size(), 0);
        QVERIFY(!doc.isDirty());
        QCOMPARE(doc.undoStack()->count(), 0);
    }

    void refreshAllPreservesCacheOrderAfterSheetMove()
    {
        SpreadsheetDocument doc;
        QVERIFY(seed(doc));
        auto &book = *doc.workbook();
        const auto body = pivotOf(book, original)->render->body;
        book.addSheet(QStringLiteral("Downstream"));
        const auto downstream = doc.insertPivotTable({QStringLiteral("Report"), body, {}}, false, 4, {2, 0});
        QVERIFY(downstream.isValid());
        QVERIFY(doc.changePivot(downstream, [](PivotTable &pivot, const PivotCache &cache) {
            pivotPlaceField(pivot, cache, 0, PivotArea::Rows);
            pivotPlaceField(pivot, cache, 1, PivotArea::Values);
        }, QStringLiteral("Arrange")));
        // The second source deliberately includes the report's grand total.
        QCOMPARE(total(doc, downstream), Value(120.0));
        QVERIFY(moveSheet(book, 4, 0));
        book.setCellValue(book.sheetIndex(QStringLiteral("Data")), {1, 2}, 100.0);
        doc.undoStack()->clear();
        doc.setDirty(false);
        QVERIFY(doc.refreshAllPivots());
        QCOMPARE(total(doc, {2, 0}), Value(150.0));
        QCOMPARE(total(doc, {0, 0}), Value(300.0));
        QCOMPARE(doc.undoStack()->count(), 1);
    }

    void localReportEditsUseTargetSheet_data()
    {
        QTest::addColumn<int>("command");
        for (int command = 0; command < 5; ++command) QTest::newRow(qPrintable(QString::number(command))) << command;
    }
    void localReportEditsUseTargetSheet()
    {
        QFETCH(int, command);
        SpreadsheetDocument doc;
        QVERIFY(seed(doc));
        protect(doc, original.sheet);
        const auto before = doc.recoverySnapshot();
        QSignalSpy denied(&doc, &SpreadsheetDocument::editRefused);
        bool done = false;
        switch (command) {
        case 0: done = doc.changePivot(original, [](PivotTable &p, const PivotCache &) { p.rowFields.clear(); }, QStringLiteral("Layout")); break;
        case 1: done = doc.clearPivot(original); break;
        case 2: done = doc.movePivot(original, 0, {10, 0}); break;
        case 3: done = doc.changePivotSource(original, source); break;
        case 4: done = doc.showPivotReportPages(original, 0); break;
        }
        QVERIFY(!done);
        QCOMPARE(denied.size(), 1);
        QVERIFY(denied.first().first().toString().contains(QStringLiteral("Report")));
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), 0);
        QVERIFY(!doc.isDirty());
    }

    void moveChecksDestinationProtection()
    {
        SpreadsheetDocument doc;
        QVERIFY(seed(doc));
        protect(doc, 0);
        const auto before = doc.recoverySnapshot();
        QSignalSpy denied(&doc, &SpreadsheetDocument::editRefused);
        QVERIFY(!doc.movePivot(original, 0, {10, 0}));
        QCOMPARE(denied.size(), 1);
        QVERIFY(denied.first().first().toString().contains(QStringLiteral("Data")));
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), 0);
    }
};
CALC_TEST_MAIN(CalcPivotProtectionTest)
#include "tst_calc_pivot_protection.moc"
