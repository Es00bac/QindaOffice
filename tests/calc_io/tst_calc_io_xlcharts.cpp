// SPDX-License-Identifier: GPL-3.0-or-later
// M105 (D-122): Excel's charts through calc_io. A workbook holding eleven
// charts as Excel 2016 writes them (a combo with a secondary axis, a
// doughnut, a scatter with trendline and custom error bars, bubbles, a
// filled radar, open-high-low-close stock, a 3-D column, a contour, a bar of
// pie, areas on a date axis, labelled lines) is read into DrawingML parts and
// drawn from live cells; saved untouched, every chart part, the parts it
// names and every anchor come back byte for byte; a moved row only moves the
// references; a changed cell refreshes only the caches that show it; an
// edited chart is a patched copy that keeps what the edit did not touch; a
// chart made here is written as Excel writes one; Move Chart onto a chart
// sheet. Every saved package validates against the ECMA-376 schemas, every
// relationship resolves, and LibreOffice renders the charts to PDF.

#include "xlsx_bridge.h"

#include "calc_io_schema.h"
#include "excel_package.h"
#include "xl_chart_fixtures.h"
#include "xl_chart_support.h"
#include "m69_fixtures.h"
#include "support/soffice_env.h"

#include "chart_catalog.h"
#include "chart_data.h"
#include "chart_doc.h"
#include "chart_paint.h"
#include "structure.h"
#include "workbook.h"

#include <QGuiApplication>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <QtTest>

using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;
namespace Ooxml = QindaOffice::Ooxml;
namespace Chart = QindaOffice::Chart;
using Ooxml::Package;
using namespace XlChartSupport;

class CalcIoXlChartsTest : public QObject {
    Q_OBJECT
private slots:
    void readsEveryChartType();
    void untouchedSaveKeepsPartsAndAnchors();
    void savedPackageIsValid();
    void rowInsertMovesOnlyReferences();
    void changedCellsRefreshOnlyTheirCaches();
    void editedChartIsAPatchedCopy();
    void newChartIsWrittenAsExcelWrites();
    void moveChartOntoAChartSheet();
    void chartSheetChartIsEditable();
    void chartSheetChartMovesBackOntoAWorksheet();
    void libreOfficeRendersTheCharts();

private:
    QTemporaryDir m_dir;
    QString path(const QString &name) const { return m_dir.filePath(name); }
    static ExcelWorkbook book();
    bool open(Workbook *wb, const QByteArray &bytes = book().build());
    std::shared_ptr<const Package> save(const Workbook &wb, const QString &name);
    QByteArray m_source = book().build();
};


ExcelWorkbook CalcIoXlChartsTest::book()
{
    ExcelWorkbook wb;
    ExcelSheet data(QStringLiteral("Data"), XlCharts::dataRows());
    data.rels = {{QStringLiteral("rId1"), officeRel("drawing"), QStringLiteral("xl/drawings/drawing1.xml")}};
    data.afterData = QByteArrayLiteral("<drawing r:id=\"rId1\"/>");
    wb.sheets = {data};
    QByteArray drawing = QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<xdr:wsDr xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\""
        " xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\">");
    QList<ExcelRel> drawingRels;
    const QList<XlCharts::Fixture> fixtures = XlCharts::all();
    for (int i = 0; i < fixtures.size(); ++i) {
        const int col = 6 + (i % 3) * 8;
        const int row = (i / 3) * 16;
        drawing += "<xdr:twoCellAnchor><xdr:from><xdr:col>" + QByteArray::number(col) + "</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>"
            + QByteArray::number(row) + "</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from><xdr:to><xdr:col>" + QByteArray::number(col + 7)
            + "</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>" + QByteArray::number(row + 15) + "</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:to>"
              "<xdr:graphicFrame macro=\"\"><xdr:nvGraphicFramePr><xdr:cNvPr id=\"" + QByteArray::number(i + 2) + "\" name=\"Chart " + QByteArray::number(i + 1)
            + "\"/><xdr:cNvGraphicFramePr/></xdr:nvGraphicFramePr><xdr:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/></xdr:xfrm><a:graphic>"
              "<a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\""
              " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"rId" + QByteArray::number(i + 1)
            + "\"/></a:graphicData></a:graphic></xdr:graphicFrame><xdr:clientData/></xdr:twoCellAnchor>";
        drawingRels.append({QStringLiteral("rId%1").arg(i + 1), officeRel("chart"), QStringLiteral("xl/charts/chart%1.xml").arg(i + 1)});
        QList<ExcelRel> chartRels;
        if (i == 0) {
            // Excel 2013+'s chart style and colour parts.
            chartRels = {{QStringLiteral("rId1"), QStringLiteral("http://schemas.microsoft.com/office/2011/relationships/chartStyle"),
                          QStringLiteral("xl/charts/style1.xml")},
                         {QStringLiteral("rId2"), QStringLiteral("http://schemas.microsoft.com/office/2011/relationships/chartColorStyle"),
                          QStringLiteral("xl/charts/colors1.xml")}};
        }
        wb.parts.append({QStringLiteral("xl/charts/chart%1.xml").arg(i + 1), fixtures.at(i).build(), kChartType, chartRels});
    }
    drawing += "</xdr:wsDr>";
    wb.parts.append({QStringLiteral("xl/drawings/drawing1.xml"), drawing, QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"), drawingRels});
    wb.parts.append({QStringLiteral("xl/charts/style1.xml"), kChartStyle, QStringLiteral("application/vnd.ms-office.chartstyle+xml"), {}});
    wb.parts.append({QStringLiteral("xl/charts/colors1.xml"),
                     QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<cs:colorStyle xmlns:cs=\"http://schemas.microsoft.com/office/drawing/2012/chartStyle\""
                                       " xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" meth=\"cycle\" id=\"10\"/>"),
                     QStringLiteral("application/vnd.ms-office.chartcolorstyle+xml"), {}});
    return wb;
}

bool CalcIoXlChartsTest::open(Workbook *wb, const QByteArray &bytes)
{
    const QString file = path(QStringLiteral("source.xlsx"));
    QFile out(file);
    if (!out.open(QIODevice::WriteOnly)) {
        return false;
    }
    out.write(bytes);
    out.close();
    QString error;
    QStringList warnings;
    const bool ok = IO::readXlsxFile(file, wb, &error, &warnings);
    if (!warnings.isEmpty()) {
        qWarning("open warnings: %s", qPrintable(warnings.join(QLatin1Char(' '))));
    }
    return ok && warnings.isEmpty();
}

std::shared_ptr<const Package> CalcIoXlChartsTest::save(const Workbook &wb, const QString &name)
{
    QString error;
    QStringList warnings;
    if (!IO::writeXlsxFile(wb, path(name), &error, &warnings) || !warnings.isEmpty()) {
        qWarning("write: %s %s", qPrintable(error), qPrintable(warnings.join(QLatin1Char(' '))));
        return nullptr;
    }
    const QString schema = xlsxSchemaErrors(path(name));
    if (!schema.isEmpty()) {
        qWarning("schema: %s", qPrintable(schema));
        return nullptr;
    }
    return Package::load(path(name));
}

void CalcIoXlChartsTest::readsEveryChartType()
{
    Workbook wb;
    QVERIFY(open(&wb));
    QCOMPARE(int(wb.charts.size()), 11);
    const QString dir = qEnvironmentVariable("QQO_GRAB_DIR");
    for (int i = 0; i < wb.charts.size(); ++i) {
        const ChartSpec &spec = wb.charts.at(i);
        QVERIFY2(spec.part && spec.part->tree, qPrintable(QString::number(i)));
        QVERIFY(!spec.part->edited);
        QCOMPARE(spec.part->sourceObject, i);
        QVERIFY(spec.widthPx > 100 && spec.heightPx > 100);
        const Chart::Model m = chartModel(spec, wb);
        QVERIFY2(!m.isEmpty(), XlCharts::all().at(i).name);
        // Drawn from the cells: the first series' values are the sheet's.
        QVERIFY2(!m.series.isEmpty() && !m.series.first().values.isEmpty(), XlCharts::all().at(i).name);
        const QImage image = render(m);
        QSet<QRgb> colours;
        for (int y = 0; y < image.height(); y += 3) {
            for (int x = 0; x < image.width(); x += 3) {
                colours.insert(image.pixel(x, y));
            }
        }
        QVERIFY2(colours.size() > 5, XlCharts::all().at(i).name);
        if (!dir.isEmpty()) {
            QDir().mkpath(dir);
            image.save(dir + QStringLiteral("/M105-xl-%1.png").arg(QLatin1String(XlCharts::all().at(i).name)));
        }
    }
    // The elements each fixture carries.
    const Chart::Model combo = chartModel(wb.charts.at(0), wb);
    QCOMPARE(int(combo.plots.size()), 2);
    QCOMPARE(combo.plots.at(0).kind, Chart::PlotKind::Bar);
    QCOMPARE(combo.plots.at(1).kind, Chart::PlotKind::Line);
    QCOMPARE(int(combo.axes.size()), 4);
    QCOMPARE(combo.title.text, QStringLiteral("Quarterly sales"));
    QCOMPARE(combo.series.at(0).values, QList<double>({10, 14, 9, 17}));
    QCOMPARE(combo.series.at(1).marker.symbol, QStringLiteral("circle"));
    QCOMPARE(combo.legend.position, QStringLiteral("b"));
    const Chart::Model doughnut = chartModel(wb.charts.at(1), wb);
    QCOMPARE(doughnut.plots.first().kind, Chart::PlotKind::Doughnut);
    QCOMPARE(doughnut.plots.first().holeSize, 60);
    QCOMPARE(int(doughnut.series.first().points.size()), 4);
    QVERIFY(doughnut.series.first().labels.format.showPercent);
    const Chart::Model scatter = chartModel(wb.charts.at(2), wb);
    QCOMPARE(scatter.series.first().trendlines.first().type, QStringLiteral("poly"));
    QVERIFY(scatter.series.first().trendlines.first().displayEquation);
    QCOMPARE(scatter.series.first().errorBars.first().valueType, QStringLiteral("cust"));
    QCOMPARE(scatter.series.first().errorBars.first().plus, QList<double>({4, 5, 3, 9}));
    QCOMPARE(scatter.series.first().xValues, QList<double>({20, 40, 30, 50}));
    const Chart::Model bubble = chartModel(wb.charts.at(3), wb);
    QCOMPARE(bubble.series.first().sizes, QList<double>({20, 40, 30, 50}));
    QCOMPARE(chartModel(wb.charts.at(4), wb).plots.first().radarStyle, QStringLiteral("filled"));
    const Chart::Model stock = chartModel(wb.charts.at(5), wb);
    QCOMPARE(int(stock.series.size()), 4);
    QVERIFY(stock.plots.first().upDownBars && stock.plots.first().hiLowLines);
    QVERIFY(chartModel(wb.charts.at(6), wb).plots.first().threeD);
    QVERIFY(chartModel(wb.charts.at(6), wb).view3D.present);
    QCOMPARE(chartModel(wb.charts.at(7), wb).plots.first().kind, Chart::PlotKind::Surface);
    const Chart::Model ofPie = chartModel(wb.charts.at(8), wb);
    QCOMPARE(ofPie.plots.first().ofPieType, QStringLiteral("bar"));
    QCOMPARE(ofPie.plots.first().splitPos, 2.0);
    const Chart::Model dates = chartModel(wb.charts.at(9), wb);
    QCOMPARE(dates.axes.first().kind, Chart::Axis::Kind::Date);
    QCOMPARE(dates.plots.first().grouping, QStringLiteral("stacked"));
    const Chart::Model lines = chartModel(wb.charts.at(10), wb);
    QVERIFY(lines.series.first().smooth);
    QCOMPARE(lines.series.first().labels.format.position, QStringLiteral("t"));
    QVERIFY(lines.series.first().labels.points.first().deleted);
    QVERIFY(lines.plots.first().dropLines);
}

void CalcIoXlChartsTest::untouchedSaveKeepsPartsAndAnchors()
{
    Workbook wb;
    QVERIFY(open(&wb));
    const auto saved = save(wb, QStringLiteral("untouched.xlsx"));
    QVERIFY(saved);
    const auto source = Package::fromData(m_source);
    const QList<Placed> before = chartsOn(*source, firstSheetPart(*source));
    const QList<Placed> after = chartsOn(*saved, firstSheetPart(*saved));
    QCOMPARE(int(before.size()), 11);
    QCOMPARE(int(after.size()), 11);
    for (int i = 0; i < before.size(); ++i) {
        const QByteArray name = XlCharts::all().at(i).name;
        QVERIFY2(after.at(i).bytes == before.at(i).bytes, name.constData());
        QVERIFY2(after.at(i).anchor == before.at(i).anchor, name.constData());
        QCOMPARE(int(after.at(i).related.size()), int(before.at(i).related.size()));
        for (int k = 0; k < before.at(i).related.size(); ++k) {
            QCOMPARE(after.at(i).related.at(k).first, before.at(i).related.at(k).first);
            QVERIFY2(after.at(i).related.at(k).second == before.at(i).related.at(k).second, name.constData());
        }
    }
    // The style and colour parts travelled with the first chart.
    QCOMPARE(int(after.first().related.size()), 2);
}

void CalcIoXlChartsTest::savedPackageIsValid()
{
    Workbook wb;
    QVERIFY(open(&wb));
    const auto saved = save(wb, QStringLiteral("valid.xlsx")); // schema-checked inside save()
    QVERIFY(saved);
    QCOMPARE(brokenRelationships(*saved), QString());
    for (const Placed &placed : chartsOn(*saved, firstSheetPart(*saved))) {
        QCOMPARE(saved->contentType(placed.part), kChartType);
    }
}

void CalcIoXlChartsTest::rowInsertMovesOnlyReferences()
{
    Workbook wb;
    QVERIFY(open(&wb));
    applyStructureEdit(wb, {StructureOp::InsertRows, 0, 0, 1});
    const auto saved = save(wb, QStringLiteral("rows.xlsx"));
    QVERIFY(saved);
    const auto source = Package::fromData(m_source);
    const QList<Placed> before = chartsOn(*source, firstSheetPart(*source));
    const QList<Placed> after = chartsOn(*saved, firstSheetPart(*saved));
    QCOMPARE(int(after.size()), 11);
    static const QRegularExpression row(QStringLiteral("(\\$[A-Z]+\\$)(\\d+)"));
    static const QRegularExpression formula(QStringLiteral("<c:f>([^<]*)</c:f>"));
    for (int i = 0; i < before.size(); ++i) {
        // The source's references with every row one lower, and nothing else changed.
        QString expected = QString::fromUtf8(before.at(i).bytes);
        QString moved;
        qsizetype copied = 0;
        for (auto it = formula.globalMatch(expected); it.hasNext();) {
            const auto m = it.next();
            QString text = m.captured(1);
            text.replace(row, QStringLiteral("\\1%1"));
            QString shifted = m.captured(1);
            for (auto r = row.globalMatch(m.captured(1)); r.hasNext();) {
                const auto rm = r.next();
                shifted.replace(rm.captured(0), rm.captured(1) + QString::number(rm.captured(2).toInt() + 1));
            }
            moved += QStringView(expected).mid(copied, m.capturedStart(1) - copied) + shifted;
            copied = m.capturedEnd(1);
        }
        moved += QStringView(expected).mid(copied);
        QVERIFY2(QString::fromUtf8(after.at(i).bytes) == moved, XlCharts::all().at(i).name);
    }
}

void CalcIoXlChartsTest::changedCellsRefreshOnlyTheirCaches()
{
    Workbook wb;
    QVERIFY(open(&wb));
    wb.setCellInput(0, {1, 2}, QStringLiteral("99")); // C2: South, Q1
    const auto saved = save(wb, QStringLiteral("caches.xlsx"));
    QVERIFY(saved);
    const auto source = Package::fromData(m_source);
    const QList<Placed> before = chartsOn(*source, firstSheetPart(*source));
    const QList<Placed> after = chartsOn(*saved, firstSheetPart(*saved));
    int changed = 0;
    for (int i = 0; i < before.size(); ++i) {
        const bool usesC2 = before.at(i).bytes.contains("Data!$C$2:$C$5");
        if (usesC2) {
            ++changed;
            QVERIFY2(after.at(i).bytes != before.at(i).bytes, XlCharts::all().at(i).name);
            QVERIFY2(after.at(i).bytes.contains("<c:v>99</c:v>"), XlCharts::all().at(i).name);
        } else {
            QVERIFY2(after.at(i).bytes == before.at(i).bytes, XlCharts::all().at(i).name);
        }
        // The anchors never change with a cache.
        QVERIFY(after.at(i).anchor == before.at(i).anchor);
    }
    QVERIFY(changed >= 4);
}

void CalcIoXlChartsTest::editedChartIsAPatchedCopy()
{
    Workbook wb;
    QVERIFY(open(&wb));
    Chart::Doc doc(*wb.charts[0].part->tree);
    QVERIFY(doc.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Edited title")));
    Chart::DataLabelOptions labels;
    QVERIFY(doc.setDataLabels(0, labels));
    QVERIFY(doc.setAxisMax(Chart::AxisRole::PrimaryVertical, 40));
    setChartTree(wb.charts[0], doc.tree());
    QVERIFY(wb.charts[0].part->edited);
    QCOMPARE(wb.charts[0].title, QStringLiteral("Edited title"));
    const auto saved = save(wb, QStringLiteral("edited.xlsx"));
    QVERIFY(saved);
    const auto source = Package::fromData(m_source);
    const QList<Placed> before = chartsOn(*source, firstSheetPart(*source));
    const QList<Placed> after = chartsOn(*saved, firstSheetPart(*saved));
    QVERIFY(after.at(0).bytes != before.at(0).bytes);
    const QString text = QString::fromUtf8(after.at(0).bytes);
    QVERIFY(text.contains(QStringLiteral("Edited title")));
    QVERIFY(text.contains(QStringLiteral("c16:uniqueId"))); // the extension lists survive
    QVERIFY(text.contains(QStringLiteral("<c:max val=\"40\"/>")));
    QCOMPARE(int(after.at(0).related.size()), 2); // the style and colour parts are still related
    QVERIFY(after.at(0).related.at(0).second == before.at(0).related.at(0).second);
    QVERIFY(after.at(0).anchor == before.at(0).anchor);
    // Edited and read back.
    Workbook again;
    QVERIFY(open(&again, fileBytes(path(QStringLiteral("edited.xlsx")))));
    QCOMPARE(again.charts.at(0).title, QStringLiteral("Edited title"));
    QCOMPARE(chartModel(again.charts.at(0), again).series.first().labels.format.showValue, true);
    // The other ten are untouched.
    for (int i = 1; i < before.size(); ++i) {
        QVERIFY2(after.at(i).bytes == before.at(i).bytes, XlCharts::all().at(i).name);
    }
}

void CalcIoXlChartsTest::newChartIsWrittenAsExcelWrites()
{
    for (const QString &kindId : {QStringLiteral("column.clustered"), QStringLiteral("line.markers"), QStringLiteral("pie.standard"),
                                  QStringLiteral("scatter.markers"), QStringLiteral("stock.ohlc"), QStringLiteral("radar.filled"),
                                  QStringLiteral("area.stacked"), QStringLiteral("doughnut.standard"), QStringLiteral("bubble.standard")}) {
        Workbook wb;
        QVERIFY(open(&wb));
        const CellRange range{{0, 0}, {4, 4}};
        const ChartLayout layout = guessChartLayout(wb, 0, range, kindId);
        ChartSpec chart = makeChart(wb, kindId, 0, range, layout, QStringLiteral("Made here"), 20, 0);
        QVERIFY2(chart.part, qPrintable(kindId));
        chart.widthPx = 480;
        chart.heightPx = 288;
        wb.charts.append(chart);
        const auto saved = save(wb, QStringLiteral("new.xlsx"));
        QVERIFY2(saved, qPrintable(kindId));
        QCOMPARE(brokenRelationships(*saved), QString());
        const QList<Placed> placed = chartsOn(*saved, firstSheetPart(*saved));
        QCOMPARE(int(placed.size()), 12);
        int made = -1;
        for (int i = 0; i < placed.size(); ++i) {
            made = placed.at(i).bytes.contains("Made here") ? i : made;
        }
        QVERIFY2(made >= 0, qPrintable(kindId));
        QCOMPARE(saved->contentType(placed.at(made).part), kChartType);
        QVERIFY(placed.at(made).bytes.contains("Data!$"));
        Workbook back;
        QVERIFY(open(&back, fileBytes(path(QStringLiteral("new.xlsx")))));
        QCOMPARE(int(back.charts.size()), 12);
        qsizetype madeBack = -1;
        for (qsizetype i = 0; i < back.charts.size(); ++i) {
            madeBack = back.charts.at(i).title == u"Made here" ? i : madeBack;
        }
        QVERIFY(madeBack >= 0);
        const Chart::Model m = chartModel(back.charts.at(madeBack), back);
        QVERIFY2(!m.isEmpty(), qPrintable(kindId));
        const QString read = Chart::kindIdOf(m, 0);
        QVERIFY2(Chart::kindById(read) != nullptr && Chart::kindById(read)->element == Chart::kindById(kindId)->element, qPrintable(kindId + " -> " + read));
    }
}

void CalcIoXlChartsTest::moveChartOntoAChartSheet()
{
    Workbook wb;
    QVERIFY(open(&wb));
    wb.addSheet(QStringLiteral("Combo chart"));
    const int sheet = wb.sheetCount() - 1;
    wb.sheetAt(sheet).setChartSheet(true);
    wb.charts[0].sheet = sheet;
    const auto saved = save(wb, QStringLiteral("moved.xlsx"));
    QVERIFY(saved);
    QCOMPARE(brokenRelationships(*saved), QString());
    QCOMPARE(int(chartsOn(*saved, firstSheetPart(*saved)).size()), 10);
    // The new chart sheet is a chartsheet part with its drawing and chart.
    int chartSheets = 0;
    for (const QString &name : saved->partNames()) {
        chartSheets += name.startsWith(QLatin1String("xl/chartsheets/sheet")) && name.endsWith(QLatin1String(".xml")) ? 1 : 0;
    }
    QCOMPARE(chartSheets, 1);
    Workbook back;
    QVERIFY(open(&back, fileBytes(path(QStringLiteral("moved.xlsx")))));
    QVERIFY(back.sheetAt(1).isChartSheet());
    QCOMPARE(int(back.charts.size()), 11);
    int onSheet = 0;
    for (const ChartSpec &chart : back.charts) {
        onSheet += chart.sheet == 1 ? 1 : 0;
    }
    QCOMPARE(onSheet, 1);
    for (const ChartSpec &chart : back.charts) {
        if (chart.sheet == 1) {
            QCOMPARE(chartModel(chart, back).title.text, QStringLiteral("Quarterly sales"));
        }
    }
}

void CalcIoXlChartsTest::chartSheetChartIsEditable()
{
    Workbook wb;
    QVERIFY(open(&wb, chartBook().build()));
    QCOMPARE(int(wb.charts.size()), 1);
    Chart::Doc doc(*wb.charts[0].part->tree);
    QVERIFY(doc.setLegend(Chart::LegendMode::Top));
    QVERIFY(doc.setChartTitle(Chart::TitleMode::Above, QStringLiteral("A new title")));
    setChartTree(wb.charts[0], doc.tree());
    const auto saved = save(wb, QStringLiteral("chartsheet.xlsx"));
    QVERIFY(saved);
    QCOMPARE(brokenRelationships(*saved), QString());
    QString part;
    for (const QString &name : saved->partNames()) {
        if (name.startsWith(QLatin1String("xl/charts/chart"))) {
            part = name;
        }
    }
    QVERIFY(!part.isEmpty());
    const QByteArray bytes = saved->data(part);
    QVERIFY(bytes.contains("A new title"));
    QVERIFY(bytes.contains("<c:legendPos val=\"t\"/>"));
    // Its style part is still related, byte for byte.
    QCOMPARE(int(saved->relationships(part).size()), 1);
    QVERIFY(saved->data(saved->targetPart(part, saved->relationships(part).first())) == kChartStyle);
}

// Move Chart from a chart sheet onto a worksheet (the document removes the
// chart sheet): the saved package has no chartsheet part, the chart sits in
// the worksheet's drawing with its parts, and everything resolves.
void CalcIoXlChartsTest::chartSheetChartMovesBackOntoAWorksheet()
{
    Workbook wb;
    QVERIFY(open(&wb, chartBook().build()));
    QCOMPARE(int(wb.charts.size()), 1);
    const int from = wb.charts[0].sheet;
    QVERIFY(wb.sheetAt(from).isChartSheet());
    wb.charts[0].sheet = 0;
    // A chart-sheet frame imports as absolute. Move Chart onto a worksheet
    // explicitly chooses cell-attached placement before setting its markers.
    wb.charts[0].placement = DrawingAnchor::Placement::Move;
    wb.charts[0].anchorRow = 3;
    wb.charts[0].anchorCol = 4;
    wb.charts[0].widthPx = 480;
    wb.charts[0].heightPx = 288;
    wb.charts[0].geometryEdited = true;
    QVERIFY(removeSheet(wb, from));
    const auto saved = save(wb, QStringLiteral("moved-back.xlsx"));
    QVERIFY(saved);
    QCOMPARE(brokenRelationships(*saved), QString());
    for (const QString &name : saved->partNames()) {
        QVERIFY2(!name.startsWith(QLatin1String("xl/chartsheets/")), qPrintable(name));
    }
    Workbook back;
    QVERIFY(open(&back, fileBytes(path(QStringLiteral("moved-back.xlsx")))));
    QCOMPARE(int(back.charts.size()), 1);
    QCOMPARE(back.charts[0].sheet, 0);
    QVERIFY(!back.sheetAt(0).isChartSheet());
    QCOMPARE(back.charts[0].anchorRow, 3);
    QCOMPARE(back.charts[0].anchorCol, 4);
    QCOMPARE(chartModel(back.charts[0], back).title.text, QStringLiteral("Quarter sales"));
}

void CalcIoXlChartsTest::libreOfficeRendersTheCharts()
{
    if (QStandardPaths::findExecutable(QStringLiteral("soffice")).isEmpty() || QStandardPaths::findExecutable(QStringLiteral("pdftotext")).isEmpty()) {
        QSKIP("soffice or pdftotext is not installed");
    }
    Workbook wb;
    QVERIFY(open(&wb));
    const auto saved = save(wb, QStringLiteral("render.xlsx"));
    QVERIFY(saved);
    const QString out = path(QStringLiteral("pdf"));
    QDir().mkpath(out);
    QProcess soffice;
    startSoffice(soffice, {QStringLiteral("-env:UserInstallation=file://") + path(QStringLiteral("lo-profile")), QStringLiteral("--headless"),
                           QStringLiteral("--convert-to"), QStringLiteral("pdf"), QStringLiteral("--outdir"), out, path(QStringLiteral("render.xlsx"))});
    if (!soffice.waitForFinished(180000) || !QFile::exists(out + QStringLiteral("/render.pdf"))) {
        QSKIP("LibreOffice could not convert the workbook in this environment");
    }
    QProcess text;
    text.start(QStringLiteral("pdftotext"), {QStringLiteral("-layout"), out + QStringLiteral("/render.pdf"), QStringLiteral("-")});
    QVERIFY(text.waitForFinished(60000));
    const QString content = QString::fromUtf8(text.readAllStandardOutput());
    // Titles and axis labels of charts on the first page(s).
    QVERIFY2(content.contains(QStringLiteral("Quarterly sales")), qPrintable(content.left(400)));
    QVERIFY(content.contains(QStringLiteral("Share")));
    QVERIFY(content.contains(QStringLiteral("Trend")));
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    CalcIoXlChartsTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_io_xlcharts.moc"
