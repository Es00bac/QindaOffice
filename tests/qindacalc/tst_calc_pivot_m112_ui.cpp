// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_test_support.h"
#include "pivot_compute.h"
#include "pivot_chart.h"
#include "chart_data.h"
#include "sheet.h"
#include "standard_actions.h"
#include "support/quick_dump.h"

using namespace CalcTest;
using namespace QindaOffice::Calc;
namespace ActionId = QindaOffice::Quick::ActionId;

class CalcPivotM112UiTest : public QObject {
    Q_OBJECT
private slots:
    void recommendationsAndReportPages_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("1280") << 1280;
        QTest::newRow("520") << 520;
    }
    void recommendationsAndReportPages()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        const QStringList rows{QStringLiteral("Region,Product,Sales"), QStringLiteral("East,Apple,10"),
            QStringLiteral("West,Pear,20"), QStringLiteral("East,Pear,30")};
        for (int r = 0; r < rows.size(); ++r) {
            const auto cells = rows.at(r).split(QLatin1Char(','));
            for (int c = 0; c < cells.size(); ++c) scene.doc->applyInput({r, c}, cells.at(c));
        }
        scene.grid->setCursorCell(1, 1);
        scene.host.actions()->trigger(QString::fromLatin1(ActionId::kCalcRecommendedPivots));
        auto *dialog = scene.window->findChild<QObject *>(QStringLiteral("pivotCreateDialog"));
        QVERIFY(dialog);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(scene.item(QStringLiteral("pivotRecommendationPreview"))->property("text").toString().contains(QStringLiteral("60")));
        QTest::qWait(250);
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_m112_recommended_%1").arg(width));
        QVERIFY(QMetaObject::invokeMethod(dialog, "accept"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(scene.doc->workbook()->sheetCount(), 2);
        const PivotRef ref{0, 0};
        QVERIFY(pivotOf(*scene.doc->workbook(), ref));
        QCOMPARE(pivotOf(*scene.doc->workbook(), ref)->result->valuesAt(0, 0)->first(), Value(60.0));
        scene.host.pivotAddField(0, QStringLiteral("filters"), -1);
        scene.host.pivotAddField(1, QStringLiteral("rows"), -1);
        QCOMPARE(pivotOf(*scene.doc->workbook(), ref)->pageFields, QList<qint32>{0});
        QCOMPARE(pivotOf(*scene.doc->workbook(), ref)->rowFields, QList<qint32>{1});
        scene.grid->setCursorCell(pivotOf(*scene.doc->workbook(), ref)->location);
        scene.host.actions()->trigger(QString::fromLatin1(ActionId::kCalcPivotReportPages));
        auto *pagesDialog = scene.window->findChild<QObject *>(QStringLiteral("pivotReportPagesDialog"));
        QVERIFY(pagesDialog);
        QTRY_VERIFY(pagesDialog->property("opened").toBool());
        QTest::qWait(250);
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_m112_pages_%1").arg(width));
        QVERIFY(QMetaObject::invokeMethod(pagesDialog, "accept"));
        QTRY_VERIFY(!pagesDialog->property("visible").toBool());
        QCOMPARE(scene.doc->workbook()->sheetCount(), 4);
        QCOMPARE(scene.doc->workbook()->sheetName(2), QStringLiteral("East"));
        QCOMPARE(scene.doc->workbook()->sheetName(3), QStringLiteral("West"));
        QCOMPARE(pivotOf(*scene.doc->workbook(), {2, 0})->result->valuesAt(0, 0)->first(), Value(40.0));
        scene.host.actions()->trigger(QString::fromLatin1(ActionId::kEditUndo));
        QCOMPARE(scene.doc->workbook()->sheetCount(), 2);
        scene.host.actions()->trigger(QString::fromLatin1(ActionId::kEditRedo));
        QCOMPARE(scene.doc->workbook()->sheetCount(), 4);
        scene.grid->setCursorCell(scene.doc->workbook()->sheetAt(scene.doc->activeSheet()).pivots().first().location);
        scene.host.actions()->trigger(QString::fromLatin1(ActionId::kCalcPivotChart));
        auto *chartDialog = scene.window->findChild<QObject *>(QStringLiteral("pivotChartDialog"));
        QVERIFY(chartDialog);
        QTRY_VERIFY(chartDialog->property("opened").toBool());
        QTest::qWait(250);
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_m112_chart_dialog_%1").arg(width));
        QVERIFY(QMetaObject::invokeMethod(chartDialog, "accept"));
        QTRY_VERIFY(!chartDialog->property("visible").toBool());
        QCOMPARE(scene.doc->workbook()->charts.size(), 1);
        QVERIFY(scene.host.pivotActive()); // selecting its chart retains the pivot's field list
        QVERIFY(scene.grid->chartItemRect(0).intersects(QRectF(0, 0, scene.grid->width(), scene.grid->height())));
        QVERIFY(!scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcChartSelectData))->isEnabled());
        QVERIFY(!scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcChartSwitchRowColumn))->isEnabled());
        QTest::qWait(250);
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_m112_chart_%1").arg(width));
        scene.host.actions()->trigger(QString::fromLatin1(ActionId::kEditUndo));
        QVERIFY(scene.doc->workbook()->charts.isEmpty());
        scene.host.actions()->trigger(QString::fromLatin1(ActionId::kEditRedo));
        QCOMPARE(scene.doc->workbook()->charts.size(), 1);
        scene.grid->selectChart(0);
        QVERIFY(scene.host.chartTools()->moveChart(true, QStringLiteral("Pivot graph"), -1).isEmpty());
        QVERIFY(scene.host.pivotActive()); // chart sheets retain their source field list too
        QVERIFY(!scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcPivotChart))->isEnabled());
        const auto chartPivot = pivotChartRef(*scene.doc->workbook(), scene.doc->workbook()->charts.first());
        QVERIFY(scene.doc->changePivot(chartPivot, [](PivotTable &p, const PivotCache &) { p.name = QStringLiteral("SalesSummary"); },
                                       QStringLiteral("Rename PivotTable")));
        QVERIFY(scene.doc->workbook()->charts.first().pivotSource.endsWith(QStringLiteral("!SalesSummary")));
        QCOMPARE(pivotChartRef(*scene.doc->workbook(), scene.doc->workbook()->charts.first()), chartPivot);
        scene.host.actions()->trigger(QString::fromLatin1(ActionId::kEditUndo));
        QTemporaryDir files;
        const QString path = files.filePath(QStringLiteral("pivot-chart-sheet.xlsx"));
        QString fileError;
        QVERIFY2(scene.doc->save(path, &fileError), qPrintable(fileError));
        SpreadsheetDocument reopened;
        QVERIFY2(reopened.load(path, &fileError), qPrintable(fileError));
        QCOMPARE(reopened.workbook()->charts.size(), 1);
        QCOMPARE(reopened.workbook()->charts.first().pivotSource, QStringLiteral("[pivot-chart-sheet.xlsx]East!PivotTable2"));
        QVERIFY(reopened.workbook()->sheetAt(reopened.workbook()->sheetIndex(QStringLiteral("Pivot graph"))).isChartSheet());
        QCOMPARE(chartModel(reopened.workbook()->charts.first(), *reopened.workbook()).series.first().values, (QList<double>{10.0, 30.0}));
        SpreadsheetDocument recovered;
        QString recoveryError;
        QVERIFY2(recovered.loadRecovery(scene.doc->recoverySnapshot(), &recoveryError), qPrintable(recoveryError));
        QCOMPARE(recovered.workbook()->charts.size(), 1);
        QVERIFY(!recovered.workbook()->charts.first().pivotSource.isEmpty());
        QCOMPARE(chartModel(recovered.workbook()->charts.first(), *recovered.workbook()).series.first().values,
                 chartModel(scene.doc->workbook()->charts.first(), *scene.doc->workbook()).series.first().values);
    }
};
CALC_TEST_MAIN(CalcPivotM112UiTest)
#include "tst_calc_pivot_m112_ui.moc"
