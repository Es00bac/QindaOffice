// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_bridge.h"
#include "calc_io_schema.h"
#include "pivot_fixtures.h"
#include "calc_engine/pivot_fixture.h"
#include "pivot_chart.h"
#include "pivot_workflows.h"
#include "chart_data.h"
#include "chart_doc.h"
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

using namespace PivotTest;
class CalcIoPivotM112Test : public QObject {
    Q_OBJECT
private slots:
    void importedFormatAssociationSurvivesSaveAs()
    {
        auto source = QindaOffice::Test::pivotChartBook();
        for (auto &part : source.parts) {
            if (part.name.endsWith(QStringLiteral("chart1.xml")))
                part.data.replace("<c:fmtId val=\"0\"/>", "<c:fmtId val=\"7\"/>");
            if (part.name.endsWith(QStringLiteral("pivotTable1.xml")))
                part.data.replace("<pivotTableStyleInfo", "<chartFormats count=\"1\"><chartFormat chart=\"7\" format=\"0\"><pivotArea field=\"0\"/></chartFormat></chartFormats><pivotTableStyleInfo");
        }
        QTemporaryDir dir;
        const QString input = dir.filePath(QStringLiteral("regions.xlsx"));
        QFile file(input);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(source.build());
        file.close();
        QQO_VERIFY_XLSX_SCHEMA(input);
        Workbook book;
        QString error;
        QVERIFY2(IO::readXlsxFile(input, &book, &error), qPrintable(error));
        const QString renamed = dir.filePath(QStringLiteral("renamed.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, renamed, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(renamed);
        Workbook read;
        QVERIFY2(IO::readXlsxFile(renamed, &read, &error), qPrintable(error));
        QCOMPARE(read.charts.size(), 1);
        QCOMPARE(read.charts.first().pivotSource, QStringLiteral("[renamed.xlsx]Pivot!PivotTable1"));
        const QString ns = QString::fromUtf16(QindaOffice::Ooxml::Ns::C);
        const auto *pivotSource = read.charts.first().part->tree->child(ns, u"pivotSource");
        QVERIFY(pivotSource);
        QCOMPARE(pivotSource->child(ns, u"fmtId")->attr(u"val"), QStringLiteral("7"));
        QVERIFY(read.sheetAt(1).pivots().first().customFormats);
    }
    void chartAndReportPagesRoundTrip()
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
        const auto chart = makePivotChart(book, ref, QStringLiteral("column.clustered"), &error);
        QVERIFY2(chart.has_value(), qPrintable(error));
        book.charts.append(*chart);
        const auto pages = createPivotReportPages(book, ref, 0, &error);
        QCOMPARE(pages.size(), 3);
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("pivot-chart.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook read;
        QVERIFY2(IO::readXlsxFile(path, &read, &error), qPrintable(error));
        QCOMPARE(read.sheetCount(), 5);
        QCOMPARE(read.charts.size(), 1);
        QCOMPARE(read.charts.first().pivotSource, QStringLiteral("[pivot-chart.xlsx]Pivot!PivotTable1"));
        QCOMPARE(pivotChartRef(read, read.charts.first()), ref);
        QCOMPARE(chartModel(read.charts.first(), read).series.first().values, (QList<double>{30.0, 50.0}));
        QCOMPARE(pivotOf(read, {2, 0})->fields.at(0).pageItem, 0);
        QVERIFY(change(read, ref, [](PivotTable &p, const PivotCache &) { p.fields[0].pageItem = 0; }));
        QCOMPARE(chartModel(read.charts.first(), read).series.first().values, (QList<double>{18.0, 30.0}));
        QindaOffice::Chart::Doc edit(*read.charts.first().part->tree);
        QVERIFY(edit.applyStyle(8));
        const int expectedStyle = edit.model().style;
        setChartTree(read.charts[0], edit.tree());
        const QString edited = dir.filePath(QStringLiteral("pivot-edited.xlsx"));
        QVERIFY2(IO::writeXlsxFile(read, edited, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(edited);
        const QString artifacts = qEnvironmentVariable("QQO_GRAB_DIR");
        if (!artifacts.isEmpty()) {
            QVERIFY(QDir().mkpath(artifacts));
            const QString copy = QDir(artifacts).filePath(QStringLiteral("pivot-edited.xlsx"));
            if (QFile::exists(copy)) QVERIFY(QFile::remove(copy));
            QVERIFY(QFile::copy(edited, copy));
        }
        Workbook again;
        QVERIFY2(IO::readXlsxFile(edited, &again, &error), qPrintable(error));
        QCOMPARE(again.charts.size(), 1);
        QCOMPARE(again.charts.first().pivotSource, QStringLiteral("[pivot-edited.xlsx]Pivot!PivotTable1"));
        QCOMPARE(chartModel(again.charts.first(), again).style, expectedStyle);
        QCOMPARE(chartModel(again.charts.first(), again).series.first().values, (QList<double>{18.0, 30.0}));
        QVERIFY(!again.charts.first().pivotSource.isEmpty());
        again.charts.clear();
        const QString removed = dir.filePath(QStringLiteral("pivot-chart-deleted.xlsx"));
        QVERIFY2(IO::writeXlsxFile(again, removed, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(removed);
        Workbook deleted;
        QVERIFY2(IO::readXlsxFile(removed, &deleted, &error), qPrintable(error));
        QVERIFY(deleted.charts.isEmpty());
    }
};
QTEST_GUILESS_MAIN(CalcIoPivotM112Test)
#include "tst_calc_io_pivot_m112.moc"
