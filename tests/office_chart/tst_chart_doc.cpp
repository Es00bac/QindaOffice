// SPDX-License-Identifier: GPL-3.0-or-later
// office_chart gate (M105, D-122): every edit operation of chart_doc.h on
// generated charts, each result validated against dml-chart.xsd and read
// back through the model — titles, the legend, axes, data labels, error
// bars, trendlines, lines and bars, formatting, Change Chart Type (the
// matrix of kinds), combo charts, Select Data, Change Colors, Chart Styles
// and Quick Layout.

#include "chart_doc.h"
#include "chart_new.h"
#include "chart_samples.h"
#include "chart_validate.h"

#include <QGuiApplication>
#include <QtTest>

using namespace QindaOffice;
using namespace QindaOffice::Chart;

class ChartDocTest : public QObject {
    Q_OBJECT
private slots:
    void titlesAndLegend();
    void axes();
    void dataLabels();
    void errorBarsTrendlinesAndLines();
    void formatting();
    void changeKindMatrix();
    void combos();
    void selectData();
    void paletteStyleLayout();

private:
    static Doc docOf(const QString &kindId)
    {
        return Doc(*newChartSpace(Test::ChartSamples::sample(kindId)));
    }
    static void check(const QMap<QString, Ooxml::XmlElementPtr> &parts)
    {
        const QMap<QString, QString> failures = Test::validateCharts(parts);
        for (auto it = failures.cbegin(); it != failures.cend(); ++it) {
            QFAIL(qPrintable(it.key() + ": " + it.value()));
        }
    }
};

void ChartDocTest::titlesAndLegend()
{
    QMap<QString, Ooxml::XmlElementPtr> out;
    Doc doc = docOf(QStringLiteral("column.clustered"));
    QVERIFY(doc.setChartTitle(TitleMode::Above, QStringLiteral("Sales by quarter")));
    Model m = doc.model();
    QVERIFY(m.title.present);
    QCOMPARE(m.title.text, QStringLiteral("Sales by quarter"));
    QVERIFY(!m.title.overlay);
    out.insert(QStringLiteral("title"), doc.tree());
    QVERIFY(doc.setChartTitle(TitleMode::Overlay));
    QVERIFY(doc.model().title.overlay);
    QVERIFY(doc.setChartTitle(TitleMode::None));
    QVERIFY(!doc.model().title.present);
    QVERIFY(doc.model().autoTitleDeleted);
    QVERIFY(doc.setAxisTitle(AxisRole::PrimaryHorizontal, QStringLiteral("Quarter")));
    QVERIFY(doc.setAxisTitle(AxisRole::PrimaryVertical, QStringLiteral("Units")));
    m = doc.model();
    QCOMPARE(m.axes.at(0).title.text, QStringLiteral("Quarter"));
    QCOMPARE(m.axes.at(1).title.text, QStringLiteral("Units"));
    QVERIFY(!doc.setAxisTitle(AxisRole::SecondaryVertical, QStringLiteral("none here")));
    out.insert(QStringLiteral("axisTitles"), doc.tree());
    for (const LegendMode mode : {LegendMode::Right, LegendMode::Top, LegendMode::Left, LegendMode::Bottom, LegendMode::TopRight,
                                  LegendMode::OverlayRight, LegendMode::OverlayLeft, LegendMode::None}) {
        QVERIFY(doc.setLegend(mode));
        const Model now = doc.model();
        QCOMPARE(now.legend.present, mode != LegendMode::None);
        if (mode == LegendMode::Top) {
            QCOMPARE(now.legend.position, QStringLiteral("t"));
        }
        if (mode == LegendMode::OverlayLeft) {
            QVERIFY(now.legend.overlay);
        }
        out.insert(QStringLiteral("legend%1").arg(int(mode)), doc.tree());
    }
    check(out);
}

void ChartDocTest::axes()
{
    QMap<QString, Ooxml::XmlElementPtr> out;
    Doc doc = docOf(QStringLiteral("column.clustered"));
    QVERIFY(doc.setAxisMin(AxisRole::PrimaryVertical, 2));
    QVERIFY(doc.setAxisMax(AxisRole::PrimaryVertical, 40));
    QVERIFY(doc.setAxisMajorUnit(AxisRole::PrimaryVertical, 5));
    QVERIFY(doc.setAxisMinorUnit(AxisRole::PrimaryVertical, 1));
    Model m = doc.model();
    const Axis *value = m.valueAxisOf(0);
    QVERIFY(value != nullptr);
    QCOMPARE(*value->min, 2.0);
    QCOMPARE(*value->max, 40.0);
    QCOMPARE(*value->majorUnit, 5.0);
    QCOMPARE(*value->minorUnit, 1.0);
    out.insert(QStringLiteral("scale"), doc.tree());
    QVERIFY(doc.setAxisMin(AxisRole::PrimaryVertical, std::nullopt));
    QVERIFY(!doc.model().valueAxisOf(0)->min);
    QVERIFY(doc.setAxisLogBase(AxisRole::PrimaryVertical, 10));
    QCOMPARE(doc.model().valueAxisOf(0)->logBase, 10.0);
    QVERIFY(doc.setAxisLogBase(AxisRole::PrimaryVertical, 0));
    QVERIFY(doc.setAxisReversed(AxisRole::PrimaryHorizontal, true));
    QVERIFY(doc.model().categoryAxisOf(0)->reversed);
    QVERIFY(doc.setAxisCrosses(AxisRole::PrimaryHorizontal, QStringLiteral("max")));
    QCOMPARE(doc.model().categoryAxisOf(0)->crosses, QStringLiteral("max"));
    QVERIFY(doc.setAxisCrosses(AxisRole::PrimaryHorizontal, QString(), 12.5));
    QCOMPARE(*doc.model().categoryAxisOf(0)->crossesAt, 12.5);
    QVERIFY(doc.setAxisNumberFormat(AxisRole::PrimaryVertical, QStringLiteral("#,##0.0"), false));
    QCOMPARE(doc.model().valueAxisOf(0)->numFmt.code, QStringLiteral("#,##0.0"));
    QVERIFY(doc.setAxisTickLabels(AxisRole::PrimaryVertical, QStringLiteral("high")));
    QVERIFY(!doc.setAxisTickLabels(AxisRole::PrimaryVertical, QStringLiteral("sideways")));
    QVERIFY(doc.setAxisTickMarks(AxisRole::PrimaryVertical, QStringLiteral("out"), QStringLiteral("in")));
    QVERIFY(doc.setDisplayUnits(AxisRole::PrimaryVertical, QStringLiteral("thousands"), true));
    QCOMPARE(doc.model().valueAxisOf(0)->displayUnit, QStringLiteral("thousands"));
    QVERIFY(doc.model().valueAxisOf(0)->displayUnitLabel);
    QVERIFY(!doc.setDisplayUnits(AxisRole::PrimaryHorizontal, QStringLiteral("thousands"), false));
    QVERIFY(doc.setGridlines(AxisRole::PrimaryVertical, true, true));
    QVERIFY(doc.model().valueAxisOf(0)->minorGridlines);
    QVERIFY(doc.setGridlines(AxisRole::PrimaryHorizontal, true, false));
    QVERIFY(doc.setAxisVisible(AxisRole::PrimaryVertical, false));
    QVERIFY(doc.model().valueAxisOf(0)->deleted);
    out.insert(QStringLiteral("axes"), doc.tree());
    check(out);
}

void ChartDocTest::dataLabels()
{
    QMap<QString, Ooxml::XmlElementPtr> out;
    for (const QString &kind : {QStringLiteral("column.clustered"), QStringLiteral("column.stacked"), QStringLiteral("line.markers"),
                                QStringLiteral("area.standard"), QStringLiteral("pie.standard"), QStringLiteral("doughnut.standard"),
                                QStringLiteral("scatter.markers"), QStringLiteral("bubble.standard"), QStringLiteral("radar.standard")}) {
        Doc doc = docOf(kind);
        const Model before = doc.model();
        for (const QString &position : {QString(), QStringLiteral("ctr"), QStringLiteral("inEnd"), QStringLiteral("inBase"),
                                        QStringLiteral("outEnd"), QStringLiteral("bestFit"), QStringLiteral("l"), QStringLiteral("t")}) {
            DataLabelOptions options;
            options.position = position;
            options.category = true;
            options.percent = true;
            options.legendKey = true;
            QVERIFY(doc.setDataLabels(-1, options));
            out.insert(kind + QStringLiteral("/") + position, doc.tree());
            const Model now = doc.model();
            QVERIFY(now.series.first().labels.present);
            QVERIFY(now.series.first().labels.format.showValue);
            const QStringList allowed = [&] {
                // The position survives only where the kind takes it.
                return QStringList{now.series.first().labels.format.position};
            }();
            QVERIFY2(allowed.first().isEmpty() || allowed.first() == position, qPrintable(kind + position));
        }
        QVERIFY(doc.setDataLabels(0, std::nullopt));
        QVERIFY(!doc.model().series.first().labels.present);
    }
    check(out);
    // Labels of one series only.
    Doc doc = docOf(QStringLiteral("column.clustered"));
    QVERIFY(doc.setDataLabels(1, DataLabelOptions{}));
    const Model m = doc.model();
    QVERIFY(!m.series.at(0).labels.present);
    QVERIFY(m.series.at(1).labels.present);
}

void ChartDocTest::errorBarsTrendlinesAndLines()
{
    QMap<QString, Ooxml::XmlElementPtr> out;
    Doc doc = docOf(QStringLiteral("column.clustered"));
    for (const QString &type : {QStringLiteral("fixedVal"), QStringLiteral("percentage"), QStringLiteral("stdDev"), QStringLiteral("stdErr"),
                                QStringLiteral("cust")}) {
        ErrorBarOptions options;
        options.valueType = type;
        options.plusFormula = QStringLiteral("Sheet1!$E$2:$E$5");
        options.minusFormula = QStringLiteral("Sheet1!$F$2:$F$5");
        QVERIFY(doc.setErrorBars(-1, options));
        const Model m = doc.model();
        QCOMPARE(m.series.first().errorBars.size(), 1);
        QCOMPARE(m.series.first().errorBars.first().valueType, type);
        out.insert(QStringLiteral("err/") + type, doc.tree());
    }
    QVERIFY(doc.setErrorBars(-1, std::nullopt));
    QVERIFY(doc.model().series.first().errorBars.isEmpty());
    // Trendlines of every type.
    Doc scatter = docOf(QStringLiteral("scatter.markers"));
    for (const QString &type : {QStringLiteral("linear"), QStringLiteral("exp"), QStringLiteral("log"), QStringLiteral("poly"),
                                QStringLiteral("power"), QStringLiteral("movingAvg")}) {
        Trendline line;
        line.type = type;
        line.order = 3;
        line.period = 3;
        line.forward = 1;
        line.backward = 0.5;
        line.displayEquation = true;
        line.displayRSquared = true;
        line.intercept = type == u"linear" ? std::optional<double>(0) : std::nullopt;
        QVERIFY2(scatter.setTrendline(0, line), qPrintable(type));
        const Model m = scatter.model();
        QCOMPARE(m.series.first().trendlines.size(), 1);
        QCOMPARE(m.series.first().trendlines.first().type, type);
        out.insert(QStringLiteral("trend/") + type, scatter.tree());
    }
    QVERIFY(scatter.setTrendline(0, std::nullopt));
    Doc stacked = docOf(QStringLiteral("column.stacked"));
    Trendline plain;
    QVERIFY(!stacked.setTrendline(0, plain)); // Excel refuses it on a stack
    // Lines and bars.
    Doc line = docOf(QStringLiteral("line.markers"));
    QVERIFY(line.setUpDownBars(true));
    QVERIFY(line.model().plots.first().upDownBars);
    QVERIFY(line.setHighLowLines(true));
    QVERIFY(line.setDropLines(true));
    out.insert(QStringLiteral("lines"), line.tree());
    QVERIFY(line.setUpDownBars(false));
    QVERIFY(!line.model().plots.first().upDownBars);
    Doc stack = docOf(QStringLiteral("column.stacked"));
    QVERIFY(stack.setSeriesLines(true));
    QVERIFY(stack.model().plots.first().serLines);
    out.insert(QStringLiteral("serLines"), stack.tree());
    Doc table = docOf(QStringLiteral("column.clustered"));
    QVERIFY(table.setDataTable(true, true));
    QVERIFY(table.model().dataTable.present);
    out.insert(QStringLiteral("dataTable"), table.tree());
    QVERIFY(!docOf(QStringLiteral("pie.standard")).setDataTable(true));
    check(out);
}

void ChartDocTest::formatting()
{
    QMap<QString, Ooxml::XmlElementPtr> out;
    Doc doc = docOf(QStringLiteral("line.markers"));
    Fill red;
    red.kind = Fill::Kind::Solid;
    red.color = QColor(0xC0, 0x39, 0x2B);
    Stroke stroke;
    stroke.kind = Stroke::Kind::Solid;
    stroke.color = QColor(0x20, 0x80, 0x40);
    stroke.width = 3.5;
    stroke.dash = Qt::DashLine;
    QVERIFY(doc.setSeriesLine(0, stroke));
    Model m = doc.model();
    QCOMPARE(m.series.first().shape.line.color, stroke.color);
    QCOMPARE(m.series.first().shape.line.width, 3.5);
    QCOMPARE(m.series.first().shape.line.dash, Qt::DashLine);
    QVERIFY(doc.setSeriesMarker(0, QStringLiteral("diamond"), 9));
    QCOMPARE(doc.model().series.first().marker.symbol, QStringLiteral("diamond"));
    QCOMPARE(doc.model().series.first().marker.size, 9);
    QVERIFY(doc.setSeriesSmooth(0, true));
    QVERIFY(doc.model().series.first().smooth);
    QVERIFY(doc.setChartAreaFill(red));
    QCOMPARE(doc.model().chartShape.fill.color, red.color);
    Fill gradient;
    gradient.kind = Fill::Kind::Gradient;
    gradient.stops = {{0, QColor(Qt::white)}, {1, QColor(0x44, 0x72, 0xC4)}};
    QVERIFY(doc.setPlotAreaFill(gradient));
    QCOMPARE(doc.model().plotShape.fill.kind, Fill::Kind::Gradient);
    out.insert(QStringLiteral("line"), doc.tree());
    Doc bars = docOf(QStringLiteral("column.clustered"));
    QVERIFY(bars.setSeriesFill(1, red));
    QCOMPARE(bars.model().series.at(1).shape.fill.color, red.color);
    QVERIFY(bars.setPointFill(0, 2, red));
    QVERIFY(bars.model().series.first().pointFormat(2) != nullptr);
    QVERIFY(bars.setPlotGap(0, 80, -10));
    QCOMPARE(bars.model().plots.first().gapWidth, 80);
    QCOMPARE(bars.model().plots.first().overlap, -10);
    QVERIFY(bars.setVaryColors(0, true));
    out.insert(QStringLiteral("bars"), bars.tree());
    Doc pie = docOf(QStringLiteral("doughnut.standard"));
    QVERIFY(pie.setPieOptions(0, 90, 60, 15));
    QCOMPARE(pie.model().plots.first().firstSliceAngle, 90);
    QCOMPARE(pie.model().plots.first().holeSize, 60);
    QCOMPARE(pie.model().series.first().explosion, 15);
    out.insert(QStringLiteral("doughnut"), pie.tree());
    check(out);
}

void ChartDocTest::changeKindMatrix()
{
    QMap<QString, Ooxml::XmlElementPtr> out;
    const QStringList sources{QStringLiteral("column.clustered"), QStringLiteral("line.markers"), QStringLiteral("pie.standard"),
                              QStringLiteral("scatter.markers"), QStringLiteral("area.stacked"), QStringLiteral("bar.stacked")};
    for (const QString &source : sources) {
        for (const ChartKind &target : chartKinds()) {
            if (target.volume) {
                continue; // a volume plot is a combo: see combos()
            }
            Doc doc = docOf(source);
            const bool done = doc.changeKind(0, target.id);
            // A stock chart needs exactly three (or four) series.
            const int have = int(Test::ChartSamples::sample(source).series.size());
            const bool expected = target.family != u"stock" || have == (target.open ? 4 : 3);
            QCOMPARE(done, expected);
            if (!done) {
                continue;
            }
            const Model m = doc.model();
            QVERIFY2(!m.isEmpty(), qPrintable(source + " -> " + target.id));
            QCOMPARE(m.plots.first().element, target.element);
            QCOMPARE(m.series.size(), Test::ChartSamples::sample(source).series.size());
            const QString back = kindIdOf(m, 0);
            const ChartKind *backKind = kindById(back);
            QVERIFY2(backKind != nullptr && backKind->element == target.element, qPrintable(source + " -> " + target.id + " = " + back));
            if (backKind->family != u"pie") {
                QCOMPARE(m.series.first().values, Test::ChartSamples::sample(source).series.first().values);
            }
            out.insert(source + QStringLiteral(" -> ") + target.id, doc.tree());
        }
    }
    check(out);
}

void ChartDocTest::combos()
{
    QMap<QString, Ooxml::XmlElementPtr> out;
    Doc doc = docOf(QStringLiteral("column.clustered"));
    // The second series as a line on the secondary axis.
    QVERIFY(doc.setSeriesKind(1, QStringLiteral("line.markers"), true));
    Model m = doc.model();
    QCOMPARE(int(m.plots.size()), 2);
    QCOMPARE(m.plots.at(0).kind, PlotKind::Bar);
    QCOMPARE(m.plots.at(1).kind, PlotKind::Line);
    QCOMPARE(m.series.at(1).plot, 1);
    QVERIFY(m.axes.size() == 4);
    QVERIFY(doc.setAxisVisible(AxisRole::SecondaryVertical, true));
    QVERIFY(doc.setAxisTitle(AxisRole::SecondaryVertical, QStringLiteral("Share")));
    QCOMPARE(doc.model().axis(m.plots.at(1).axisIds.last())->title.text, QStringLiteral("Share"));
    out.insert(QStringLiteral("combo-secondary"), doc.tree());
    // The third series joins the line plot on the same axes.
    QVERIFY(doc.setSeriesKind(2, QStringLiteral("line.markers"), true));
    QCOMPARE(int(doc.model().plots.size()), 2);
    QCOMPARE(doc.model().series.at(2).plot, 1);
    out.insert(QStringLiteral("combo-two-lines"), doc.tree());
    // Back to one kind.
    QVERIFY(doc.setSeriesKind(1, QStringLiteral("column.clustered"), false));
    QVERIFY(doc.setSeriesKind(2, QStringLiteral("column.clustered"), false));
    QCOMPARE(int(doc.model().plots.size()), 1);
    QCOMPARE(int(doc.model().axes.size()), 2);
    out.insert(QStringLiteral("combo-back"), doc.tree());
    // A pie cannot be combined.
    QVERIFY(!doc.setSeriesKind(1, QStringLiteral("pie.standard"), false));
    // The same series as an area on the primary axes.
    QVERIFY(doc.setSeriesKind(0, QStringLiteral("area.standard"), false));
    QCOMPARE(int(doc.model().plots.size()), 2);
    out.insert(QStringLiteral("combo-area"), doc.tree());
    check(out);
}

void ChartDocTest::selectData()
{
    QMap<QString, Ooxml::XmlElementPtr> out;
    Doc doc = docOf(QStringLiteral("column.clustered"));
    QList<SeriesRef> refs = seriesRefs(*doc.tree());
    QCOMPARE(int(refs.size()), 3);
    QCOMPARE(refs.first().valueFormula, QStringLiteral("Sheet1!$B$2:$B$5"));
    // Reorder, drop the middle one, add a new one.
    SeriesRef added;
    added.name = QStringLiteral("Typed");
    added.valueFormula = QStringLiteral("Sheet1!$E$2:$E$5");
    added.categoryFormula = QStringLiteral("Sheet1!$A$2:$A$5");
    const QList<SeriesRef> next{refs.at(2), refs.at(0), added};
    QVERIFY(doc.setSeries(next));
    const Model m = doc.model();
    QCOMPARE(int(m.series.size()), 3);
    QCOMPARE(m.series.at(0).valueFormula, QStringLiteral("Sheet1!$D$2:$D$5"));
    QCOMPARE(m.series.at(1).valueFormula, QStringLiteral("Sheet1!$B$2:$B$5"));
    QCOMPARE(m.series.at(2).valueFormula, QStringLiteral("Sheet1!$E$2:$E$5"));
    QCOMPARE(m.series.at(2).name, QStringLiteral("Typed"));
    // The new series copies the look of the last one in the next accent.
    QVERIFY(m.series.at(2).shape.fill.kind == Fill::Kind::Solid || m.series.at(2).shape.fill.kind == Fill::Kind::Auto);
    out.insert(QStringLiteral("select"), doc.tree());
    // Blanks and hidden cells.
    QVERIFY(doc.setBlanks(QStringLiteral("span")));
    QCOMPARE(doc.model().blanksAs, QStringLiteral("span"));
    QVERIFY(doc.setPlotVisibleOnly(false));
    QVERIFY(!doc.model().plotVisibleOnly);
    QVERIFY(!doc.setBlanks(QStringLiteral("nonsense")));
    out.insert(QStringLiteral("blanks"), doc.tree());
    // Scatter: x and y.
    Doc xy = docOf(QStringLiteral("scatter.markers"));
    const QList<SeriesRef> xyRefs = seriesRefs(*xy.tree());
    QCOMPARE(xyRefs.first().xFormula, QStringLiteral("Sheet1!$A$2:$A$7"));
    QVERIFY(xy.setSeries({xyRefs.first()}));
    QCOMPARE(int(xy.model().series.size()), 1);
    out.insert(QStringLiteral("xy"), xy.tree());
    // Switch Row/Column over a block B2:D5 with names in row 1.
    const QList<SeriesRef> switched = switchedRefs(refs, false);
    QCOMPARE(int(switched.size()), 4); // four quarters become the series
    QCOMPARE(switched.first().valueFormula, QStringLiteral("Sheet1!$B$2:$D$2"));
    QCOMPARE(switched.first().nameFormula, QStringLiteral("Sheet1!$A$2"));
    QCOMPARE(switched.first().categoryFormula, QStringLiteral("Sheet1!$B$1:$D$1"));
    QCOMPARE(switchedRefs(switched, false).first().valueFormula, QStringLiteral("Sheet1!$B$2:$B$5"));
    Doc sw = docOf(QStringLiteral("column.clustered"));
    QVERIFY(sw.setSeries(switched));
    QCOMPARE(int(sw.model().series.size()), 4);
    out.insert(QStringLiteral("switched"), sw.tree());
    check(out);
}

void ChartDocTest::paletteStyleLayout()
{
    QMap<QString, Ooxml::XmlElementPtr> out;
    for (const QString &kind : {QStringLiteral("column.clustered"), QStringLiteral("line.markers"), QStringLiteral("pie.standard"),
                                QStringLiteral("area.standard"), QStringLiteral("scatter.markers")}) {
        for (int palette = 1; palette <= 11; ++palette) {
            Doc doc = docOf(kind);
            QVERIFY2(doc.applyColors(palette), qPrintable(kind));
            out.insert(kind + QStringLiteral("/colors%1").arg(palette), doc.tree());
        }
        for (int style = 1; style <= 14; ++style) {
            Doc doc = docOf(kind);
            QVERIFY2(doc.applyStyle(style), qPrintable(kind));
            QVERIFY(!doc.model().isEmpty());
            out.insert(kind + QStringLiteral("/style%1").arg(style), doc.tree());
        }
        for (int layout = 1; layout <= 11; ++layout) {
            Doc doc = docOf(kind);
            QVERIFY2(doc.applyQuickLayout(layout), qPrintable(kind));
            out.insert(kind + QStringLiteral("/layout%1").arg(layout), doc.tree());
        }
    }
    QVERIFY(!docOf(QStringLiteral("column.clustered")).applyColors(99));
    QVERIFY(!docOf(QStringLiteral("column.clustered")).applyStyle(0));
    QVERIFY(!docOf(QStringLiteral("column.clustered")).applyQuickLayout(12));
    QCOMPARE(int(colorPalettes({}).size()), 11);
    QVERIFY(!styleName(3).isEmpty());
    QVERIFY(!quickLayoutName(3).isEmpty());
    check(out);
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    ChartDocTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_chart_doc.moc"
