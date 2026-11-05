// SPDX-License-Identifier: GPL-3.0-or-later
// M105 (D-122): Excel's charts through the real QindaCalc window — Insert
// Chart (every kind, with the dialog), Select Data, Change Chart Type, Add
// Chart Element, Quick Layout / Change Colors / Chart Styles, Move Chart and
// the Format pane's changes, each one undo step. QQO_GRAB_DIR saves the
// windows (the grabs the reviewer looks at).
#include "calc_m78_support.h"

#include "chart_data.h"
#include "drawing_geometry.h"
#include "chart_doc.h"
#include "chart_ex.h"
#include "chart_paint.h"
#include "office_chart/chart_validate.h"

#include <QImage>
#include <QPainter>
#include <QUndoStack>

using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace Chart = QindaOffice::Chart;
namespace Ooxml = QindaOffice::Ooxml;

namespace {

// A1 blank, B1:D1 names, A2:A7 categories, B2:D7 numbers; X/Y/size for the
// XY kinds at AM1:AO8; the four stock layouts to the right.
void fillData(CalcTest::Scene &scene)
{
    const QStringList names{QStringLiteral("North"), QStringLiteral("South"), QStringLiteral("West")};
    for (int c = 0; c < 3; ++c) {
        type(scene, 0, 1 + c, names.at(c));
    }
    for (int r = 0; r < 6; ++r) {
        type(scene, 1 + r, 0, QStringLiteral("M%1").arg(r + 1));
        for (int c = 0; c < 3; ++c) {
            type(scene, 1 + r, 1 + c, QString::number(20 + r * (c + 2) + c * 7 + (r % 3) * 4));
        }
    }
    // XY: x, y, size.
    type(scene, 0, 38, QStringLiteral("X"));
    type(scene, 0, 39, QStringLiteral("Y"));
    type(scene, 0, 40, QStringLiteral("Size"));
    for (int r = 0; r < 7; ++r) {
        type(scene, 1 + r, 38, QString::number(r + 1));
        type(scene, 1 + r, 39, QString::number(5 + (r * 7) % 11));
        type(scene, 1 + r, 40, QString::number(2 + r % 4));
    }
    // Stock blocks: category, then Volume / Open / High / Low / Close as the kind needs.
    const QList<QStringList> stock{{QStringLiteral("High"), QStringLiteral("Low"), QStringLiteral("Close")},
                                   {QStringLiteral("Open"), QStringLiteral("High"), QStringLiteral("Low"), QStringLiteral("Close")},
                                   {QStringLiteral("Volume"), QStringLiteral("High"), QStringLiteral("Low"), QStringLiteral("Close")},
                                   {QStringLiteral("Volume"), QStringLiteral("Open"), QStringLiteral("High"), QStringLiteral("Low"), QStringLiteral("Close")}};
    int col = 5;
    for (const QStringList &block : stock) {
        for (int i = 0; i < block.size(); ++i) {
            type(scene, 0, col + 1 + i, block.at(i));
        }
        for (int r = 0; r < 6; ++r) {
            type(scene, 1 + r, col, QStringLiteral("D%1").arg(r + 1));
            for (int i = 0; i < block.size(); ++i) {
                const bool volume = block.at(i) == u"Volume";
                const int base = 40 + r * 2;
                const int value = volume ? 1000 + r * 90 : (block.at(i) == u"High" ? base + 6 : block.at(i) == u"Low" ? base - 5
                                                           : block.at(i) == u"Open" ? base - 1 : base + 2);
                type(scene, 1 + r, col + 1 + i, QString::number(value));
            }
        }
        col += block.size() + 2;
    }
}

QString rangeFor(const QString &kindId)
{
    if (kindId.startsWith(QLatin1String("scatter")) || kindId.startsWith(QLatin1String("bubble"))) {
        return QStringLiteral("AM1:AO8");
    }
    if (kindId == u"stock.hlc") return QStringLiteral("F1:I7");
    if (kindId == u"stock.ohlc") return QStringLiteral("K1:O7");
    if (kindId == u"stock.vhlc") return QStringLiteral("Q1:U7");
    if (kindId == u"stock.vohlc") return QStringLiteral("W1:AB7");
    return QStringLiteral("A1:D7");
}

void click(CalcTest::Scene &scene, QQuickItem *item)
{
    const QPointF p = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
    QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, p.toPoint());
}

Chart::Model modelOf(CalcTest::Scene &scene, int index = 0)
{
    const Calc::Workbook &book = *scene.doc->workbook();
    return Calc::chartModel(book.charts.at(index), book);
}

QQuickItem *waitItem(CalcTest::Scene &scene, const char *name)
{
    // Found, laid out (a Grid places its cells a moment after a Repeater makes them) and still.
    QQuickItem *item = nullptr;
    static_cast<void>(QTest::qWaitFor([&] {
        item = scene.item(QString::fromLatin1(name));
        return item != nullptr && item->isVisible() && item->width() > 20 && item->height() > 10;
    }, 3000));
    QTest::qWait(120);
    return item;
}

} // namespace

class CalcChartsUiTest : public QObject {
    Q_OBJECT
private slots:
    void insertChartThroughTheDialog_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("wide") << 1280;
        QTest::newRow("narrow") << 520;
    }
    void insertChartThroughTheDialog()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fillData(scene);
        scene.grid->setCursorCell(0, 0);
        scene.grid->setCursorCell(6, 3, true);
        const int steps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kInsertChart);
        QVERIFY(dialogOpened(scene, "chartDialog"));
        QCOMPARE(text(scene, "chartRange"), QStringLiteral("A1:D7"));
        QQuickItem *headerRow = scene.item(QStringLiteral("chartHeaderRow"));
        QVERIFY(headerRow != nullptr && headerRow->property("checked").toBool()); // names in row 1
        QQuickItem *family = scene.item(QStringLiteral("chartFamily_line"));
        QVERIFY(family != nullptr);
        click(scene, family);
        QQuickItem *kind = waitItem(scene, "chartKind_line.markers");
        QVERIFY(kind != nullptr);
        click(scene, kind);
        QVERIFY(setText(scene, "chartTitle", QStringLiteral("Sales by region")));
        grab(scene, QStringLiteral("qindacalc_m105_insert_dialog_%1").arg(width));
        QVERIFY(answer(scene, "chartDialog", true));
        QCOMPARE(scene.doc->workbook()->charts.size(), 1);
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        const Chart::Model model = modelOf(scene);
        QCOMPARE(model.title.text, QStringLiteral("Sales by region"));
        QCOMPARE(model.series.size(), 3);
        QCOMPARE(model.series.first().name, QStringLiteral("North"));
        QCOMPARE(Chart::kindIdOf(model, 0), QStringLiteral("line.markers"));
        QCOMPARE(scene.grid->selectedChart(), 0);
        QVERIFY(scene.host.ribbonContexts().contains(QStringLiteral("chart")));
        // Series are formulas: editing the cells moves the chart.
        type(scene, 1, 1, QStringLiteral("500"));
        QCOMPARE(modelOf(scene).series.first().values.first(), 500.0);
        grab(scene, QStringLiteral("qindacalc_m105_inserted_%1").arg(width));
        scene.doc->undoStack()->undo(); // the cell
        QCOMPARE(scene.doc->workbook()->charts.size(), 1);
        scene.doc->undoStack()->undo(); // the chart
        QCOMPARE(scene.doc->workbook()->charts.size(), 0);
        QVERIFY(!scene.host.ribbonContexts().contains(QStringLiteral("chart")));
        scene.doc->undoStack()->redo();
        QCOMPARE(scene.doc->workbook()->charts.size(), 1);
    }

    // Insert ▸ Chart offers every kind (the catalogue's 49 and the combo
    // presets); each one draws from the cells.
    void everyKindInsertsAndPaints()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fillData(scene);
        int made = 0;
        QMap<QString, Ooxml::XmlElementPtr> parts;
        for (const QVariant &familyValue : scene.host.chartTools()->families()) {
            for (const QVariant &kindValue : familyValue.toMap().value(QStringLiteral("kinds")).toList()) {
                const QString id = kindValue.toMap().value(QStringLiteral("id")).toString();
                const QVariantMap request{{QStringLiteral("kindId"), id}, {QStringLiteral("range"), rangeFor(id)}};
                QVERIFY2(scene.host.chartTools()->insertProblem(request).isEmpty(), qPrintable(id));
                const QString problem = scene.host.chartTools()->insertChart(request);
                QVERIFY2(problem.isEmpty(), qPrintable(id + QLatin1Char(' ') + problem));
                ++made;
                QCOMPARE(scene.doc->workbook()->charts.size(), made);
                const Chart::Model model = modelOf(scene, made - 1);
                QVERIFY2(!model.isEmpty() && !model.series.isEmpty(), qPrintable(id));
                if (id.startsWith(QLatin1String("combo."))) {
                    QVERIFY2(model.plots.size() == 2, qPrintable(id));
                } else if (id.startsWith(QLatin1String("stock."))) {
                    QVERIFY2(model.plots.last().kind == Chart::PlotKind::Stock, qPrintable(id)); // volume kinds add a column plot first
                } else {
                    QCOMPARE(Chart::kindIdOf(model, 0), id);
                }
                // It draws something from the cells.
                QImage image(480, 288, QImage::Format_ARGB32);
                image.fill(Qt::white);
                QPainter painter(&image);
                Chart::PaintOptions options;
                options.pointScale = 96.0 / 72.0;
                Chart::paint(&painter, QRectF(0, 0, 480, 288), model, options);
                painter.end();
                QSet<QRgb> colours;
                for (int y = 0; y < image.height(); y += 3) {
                    for (int x = 0; x < image.width(); x += 3) {
                        colours.insert(image.pixel(x, y));
                    }
                }
                QVERIFY2(colours.size() > 4, qPrintable(id));
                parts.insert(id, Calc::chartTree(scene.doc->workbook()->charts.at(made - 1), *scene.doc->workbook()));
            }
        }
        QVERIFY(made >= 52);
        const QMap<QString, QString> failures = QindaOffice::Test::validateCharts(parts);
        QVERIFY2(failures.isEmpty(), qPrintable(failures.keys().join(QLatin1Char(' ')) + failures.values().join(QLatin1Char('\n'))));
    }

    void modernChartControls_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("wide") << 1280;
        QTest::newRow("narrow") << 520;
    }
    void modernChartControls()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fillData(scene);
        auto *tools = scene.host.chartTools();
        const auto recommendations = tools->recommended(QStringLiteral("B1:B7"));
        QVERIFY(!recommendations.isEmpty());
        QCOMPARE(recommendations.first().toMap().value(QStringLiteral("id")).toString(), QStringLiteral("histogram"));
        QVERIFY(tools->insertChart({{QStringLiteral("kindId"), QStringLiteral("histogram")}, {QStringLiteral("range"), QStringLiteral("B1:B7")}}).isEmpty());
        tools->selectElement(QStringLiteral("series:0"));
        trigger(scene, ActionId::kCalcChartFormatSelection);
        QVERIFY(waitItem(scene, "chartBinMode"));
        const int before = scene.doc->undoStack()->index();
        QVERIFY(tools->applyFormat(QStringLiteral("series:0"), {{QStringLiteral("binMode"), 2}, {QStringLiteral("binCount"), 3}}).isEmpty());
        QCOMPARE(modelOf(scene).plots.first().modern.binCount, 3);
        QCOMPARE(scene.doc->undoStack()->index(), before + 1);
        scene.doc->undoStack()->undo();
        QCOMPARE(modelOf(scene).plots.first().modern.binCount, 0);
        scene.doc->undoStack()->redo();
        QVERIFY(waitItem(scene, "chartBinCount"));
        grab(scene, QStringLiteral("qindacalc_m110_histogram_%1").arg(width));
        QVERIFY(tools->applyChangeType(QStringLiteral("waterfall"), {}).isEmpty());
        tools->selectElement(QStringLiteral("series:0"));
        QVERIFY(tools->applyFormat(QStringLiteral("series:0"), {{QStringLiteral("totals"), QStringLiteral("1, 6")}}).isEmpty());
        QCOMPARE(modelOf(scene).plots.first().modern.totals, QList<int>({0, 5}));
        auto *connectors = waitItem(scene, "chartWaterfallConnectors"); QVERIFY(connectors);
        click(scene, connectors);
        QTRY_VERIFY(!modelOf(scene).plots.first().modern.connectors);
        QVERIFY(waitItem(scene, "chartWaterfallTotals"));
        grab(scene, QStringLiteral("qindacalc_m110_waterfall_%1").arg(width));
    }

    void modernFormattingPreservesSeriesOptions_data() { modernChartControls_data(); }
    void modernFormattingPreservesSeriesOptions()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("North")); type(scene, 0, 1, QStringLiteral("South"));
        for (int r = 1; r <= 5; ++r) { type(scene, r, 0, QString::number(r)); type(scene, r, 1, QString::number(r * 2)); }
        auto *tools = scene.host.chartTools();
        QVERIFY(tools->insertChart({{QStringLiteral("kindId"), QStringLiteral("boxWhisker")}, {QStringLiteral("range"), QStringLiteral("A1:B6")}}).isEmpty());
        QCOMPARE(modelOf(scene).series.size(), 2);
        auto &chart = scene.doc->workbook()->charts[0];
        auto tree = chart.part->tree->clone();
        auto *layout = Chart::Ex::series(*tree, 1)->child(Chart::Ex::ns(), u"layoutPr");
        layout->child(Chart::Ex::ns(), u"statistics")->setAttribute({}, QStringLiteral("quartileMethod"), QStringLiteral("inclusive"));
        const auto original = Ooxml::serializeFragment(*layout);
        Calc::setChartTree(chart, tree, false);
        QVERIFY(tools->applyFormat(QStringLiteral("series:1"), {{QStringLiteral("fillMode"), QStringLiteral("solid")}, {QStringLiteral("fillColor"), QStringLiteral("#d32f2f")}}).isEmpty());
        QCOMPARE(Ooxml::serializeFragment(*Chart::Ex::series(*scene.doc->workbook()->charts[0].part->tree, 1)->child(Chart::Ex::ns(), u"layoutPr")), original);
        QVERIFY(modelOf(scene).series[1].modern->inclusiveMedian); QVERIFY(!modelOf(scene).series[0].modern->inclusiveMedian);
        QVERIFY(tools->applyFormat(QStringLiteral("series:1"), {{QStringLiteral("showMean"), false}}).isEmpty());
        QVERIFY(!modelOf(scene).series[1].modern->showMean); QVERIFY(modelOf(scene).series[0].modern->showMean);
        tools->selectElement(QStringLiteral("series:1")); trigger(scene, ActionId::kCalcChartFormatSelection);
        grab(scene, QStringLiteral("qindacalc_m110_box_options_%1").arg(width));
        scene.doc->undoStack()->undo(); QVERIFY(modelOf(scene).series[1].modern->showMean);
        scene.doc->undoStack()->redo(); QVERIFY(!modelOf(scene).series[1].modern->showMean);
    }

    void nativeLabelControls_data() { modernChartControls_data(); }
    void nativeLabelControls()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 800)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("Category")); type(scene, 0, 1, QStringLiteral("Amount"));
        for (int row = 1; row <= 3; ++row) { type(scene, row, 0, QStringLiteral("Region %1").arg(row)); type(scene, row, 1, QString::number(row * 4)); }
        auto *tools = scene.host.chartTools();
        QVERIFY(tools->insertChart({{QStringLiteral("kindId"), QStringLiteral("treemap")}, {QStringLiteral("range"), QStringLiteral("A1:B4")}}).isEmpty());
        tools->selectElement(QStringLiteral("labels:0")); trigger(scene, ActionId::kCalcChartFormatSelection);
        auto *show = waitItem(scene, "chartLabelsShow"); QVERIFY(show); QVERIFY(show->property("checked").toBool());
        click(scene, show); QTRY_VERIFY(!modelOf(scene).series[0].labels.anyShown());
        QCOMPARE(tools->element(), QStringLiteral("labels:0"));
        scene.doc->undoStack()->undo(); QTRY_VERIFY(modelOf(scene).series[0].labels.anyShown()); QTRY_VERIFY(show->property("checked").toBool());
        scene.doc->undoStack()->redo(); QTRY_VERIFY(!modelOf(scene).series[0].labels.anyShown());
        show = waitItem(scene, "chartLabelsShow"); QVERIFY(show); QTRY_VERIFY(!show->property("checked").toBool());
        click(scene, show); QTRY_VERIFY(modelOf(scene).series[0].labels.format.showCategory);
        QVERIFY(tools->applyFormat(QStringLiteral("labels:0"), {{QStringLiteral("value"), true}, {QStringLiteral("separator"), QStringLiteral("\n")}, {QStringLiteral("numberFormat"), QStringLiteral("0.00")}}).isEmpty());
        QVERIFY(waitItem(scene, "chartLabelValue"));
        const auto *key = scene.item(QStringLiteral("chartLabelKey")); QVERIFY(key); QVERIFY(!key->isVisible());
        grab(scene, QStringLiteral("qindacalc_m110_native_labels_%1").arg(width));
        const auto errors = QindaOffice::Test::validateCharts({{QStringLiteral("labels"), Calc::chartTree(scene.doc->workbook()->charts[0], *scene.doc->workbook())}});
        QVERIFY2(errors.isEmpty(), qPrintable(errors.values().join(u'\n')));
    }

    void chartPlacementControls_data() { modernChartControls_data(); }
    void chartPlacementControls()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 800)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        for (int row = 0; row < 8; ++row) type(scene, row, 0, QString::number(row + 1));
        auto *tools = scene.host.chartTools();
        QVERIFY(tools->insertChart({{QStringLiteral("kindId"), QStringLiteral("histogram")}, {QStringLiteral("range"), QStringLiteral("A1:A8")}}).isEmpty());
        QVERIFY(scene.doc->setChartGeometry(0, 3, 1, 5, 7, 300, 200));
        tools->selectElement(QStringLiteral("chartArea")); trigger(scene, ActionId::kCalcChartFormatSelection);
        auto *mode = waitItem(scene, "chartPlacementMode"); QVERIFY(mode);
        auto *aspect = waitItem(scene, "chartLockAspect"); QVERIFY(aspect); QVERIFY(!aspect->property("checked").toBool());
        click(scene, aspect); QTRY_VERIFY(scene.doc->workbook()->charts[0].lockAspect);
        tools->setSize(450, 200); QCOMPARE(scene.doc->workbook()->charts[0].heightPx, 300.0);
        const auto before = scene.grid->chartItemRect(0);
        const auto steps = scene.doc->undoStack()->index();
        QVERIFY(QMetaObject::invokeMethod(mode, "activated", Q_ARG(int, 1)));
        QTRY_COMPARE(scene.doc->workbook()->charts[0].placement, Calc::DrawingAnchor::Placement::MoveAndSize);
        QCOMPARE(scene.doc->undoStack()->index(), steps + 1); QCOMPARE(scene.grid->chartItemRect(0), before);
        scene.doc->undoStack()->undo(); QTRY_COMPARE(mode->property("currentIndex").toInt(), 0);
        scene.doc->undoStack()->redo(); QTRY_COMPARE(mode->property("currentIndex").toInt(), 1);
        scene.doc->setColumnWidths({2}, scene.doc->workbook()->sheetAt(0).columnWidth(2) + 30);
        QCOMPARE(scene.grid->chartItemRect(0).width(), before.width() + 30);
        tools->setPlacement({{QStringLiteral("placement"), 2}, {QStringLiteral("locked"), false}, {QStringLiteral("printable"), false}});
        const auto fixed = scene.grid->chartItemRect(0);
        scene.doc->setColumnWidths({0}, scene.doc->workbook()->sheetAt(0).columnWidth(0) + 40);
        QCOMPARE(scene.grid->chartItemRect(0), fixed);
        SpreadsheetDocument restored; QString error;
        QVERIFY2(restored.loadRecovery(scene.doc->recoverySnapshot(), &error), qPrintable(error));
        const auto saved = scene.doc->workbook()->charts[0]; const auto recovered = restored.workbook()->charts[0];
        QCOMPARE(static_cast<const Calc::DrawingAnchor &>(recovered), static_cast<const Calc::DrawingAnchor &>(saved));
        auto protection = scene.doc->workbook()->sheetAt(0).protection(); protection.enabled = true; protection.objects = true;
        scene.doc->protectSheet(protection, {});
        QVERIFY(scene.doc->editChart(0, QStringLiteral("Unlocked edit"), [](Chart::Doc &doc) { return doc.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Unlocked chart")); }));
        QVERIFY(scene.doc->setChartPlacement(0, {{QStringLiteral("locked"), true}}));
        QVERIFY(!scene.doc->setChartGeometry(0, 3, 2, 0, 0, 300, 200));
        QVERIFY(!scene.doc->setChartPlacement(0, {{QStringLiteral("locked"), false}}));
        QVERIFY(scene.doc->unprotectSheet({}));
        grab(scene, QStringLiteral("qindacalc_m110_placement_%1").arg(width));
    }

    void selectDataChangesTheSeries()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fillData(scene);
        QVERIFY(scene.host.chartTools()->insertChart({{QStringLiteral("kindId"), QStringLiteral("column.clustered")},
                                                      {QStringLiteral("range"), QStringLiteral("A1:D7")}}).isEmpty());
        QCOMPARE(modelOf(scene).series.size(), 3);
        const int steps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcChartSelectData);
        QVERIFY(dialogOpened(scene, "chartSelectDataDialog"));
        QCOMPARE(text(scene, "chartDataRange"), QStringLiteral("Sheet1!$A$1:$D$7"));
        QCOMPARE(text(scene, "chartSeriesValues"), QStringLiteral("Sheet1!$B$2:$B$7"));
        // Series 2 now plots the West column and a typed name; Hidden and Empty Cells.
        QQuickItem *row = scene.item(QStringLiteral("chartSeriesRow_1"));
        QVERIFY(row != nullptr);
        click(scene, row);
        QTRY_COMPARE(text(scene, "chartSeriesValues"), QStringLiteral("Sheet1!$C$2:$C$7"));
        QObject *dialog = popup(scene, "chartSelectDataDialog");
        QVERIFY(QMetaObject::invokeMethod(dialog, "setField", Q_ARG(QVariant, QStringLiteral("valueFormula")),
                                          Q_ARG(QVariant, QStringLiteral("Sheet1!$D$2:$D$7"))));
        QVERIFY(QMetaObject::invokeMethod(dialog, "setField", Q_ARG(QVariant, QStringLiteral("name")), Q_ARG(QVariant, QStringLiteral("Western"))));
        QQuickItem *showHidden = scene.item(QStringLiteral("chartShowHidden"));
        QVERIFY(showHidden != nullptr);
        showHidden->setProperty("checked", true);
        grab(scene, QStringLiteral("qindacalc_m105_select_data"));
        QVERIFY(answer(scene, "chartSelectDataDialog", true));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        Chart::Model model = modelOf(scene);
        QCOMPARE(model.series.at(1).name, QStringLiteral("Western"));
        QCOMPARE(model.series.at(1).valueFormula, QStringLiteral("Sheet1!$D$2:$D$7"));
        QVERIFY(!model.plotVisibleOnly);
        scene.doc->undoStack()->undo();
        QCOMPARE(modelOf(scene).series.at(1).name, QStringLiteral("South"));
        scene.doc->undoStack()->redo();
        QCOMPARE(modelOf(scene).series.at(1).name, QStringLiteral("Western"));
        scene.doc->undoStack()->undo(); // the original block again, for Switch Row/Column
        // A bad reference is refused, not applied.
        QVariantMap bad{{QStringLiteral("series"), QVariantList{QVariantMap{{QStringLiteral("index"), 0}, {QStringLiteral("valueFormula"), QStringLiteral("Nowhere!A1:A3")}}}}};
        QVERIFY(!scene.host.chartTools()->applySelectData(bad).isEmpty());
        // Switch Row/Column: the three columns of six points become six series of three.
        trigger(scene, ActionId::kCalcChartSwitchRowColumn);
        QCOMPARE(modelOf(scene).series.size(), 6);
        QCOMPARE(modelOf(scene).series.first().name, QStringLiteral("M1"));
        trigger(scene, ActionId::kCalcChartSwitchRowColumn);
        QCOMPARE(modelOf(scene).series.size(), 3);
    }

    void nativeStoredDataEditing_data() { modernChartControls_data(); }
    void nativeStoredDataEditing()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 800)); QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("First")); type(scene, 0, 1, QStringLiteral("Second"));
        for (int row = 1; row <= 3; ++row) { type(scene, row, 0, QString::number(row)); type(scene, row, 1, QString::number(row * 10)); }
        auto *tools = scene.host.chartTools();
        QVERIFY(tools->insertChart({{QStringLiteral("kindId"), QStringLiteral("boxWhisker")}, {QStringLiteral("range"), QStringLiteral("A1:B4")}}).isEmpty());
        QVERIFY(scene.doc->editChart(0, QStringLiteral("Imported stored series"), [](Chart::Doc &doc) {
            auto root = doc.tree(); auto *region = root->child(Chart::Ex::ns(), u"chart")->child(Chart::Ex::ns(), u"plotArea")->child(Chart::Ex::ns(), u"plotAreaRegion");
            auto hidden = Chart::Ex::series(*root, 0)->clone(); hidden->setAttribute({}, QStringLiteral("hidden"), QStringLiteral("1")); region->children.prepend({hidden, {}});
            auto *dimension = root->child(Chart::Ex::ns(), u"chartData")->child(Chart::Ex::ns(), u"data")->child(Chart::Ex::ns(), u"numDim");
            dimension->removeChildren(Chart::Ex::ns(), u"f"); return true;
        }));
        QCOMPARE(modelOf(scene).series.size(), 2); QCOMPARE(modelOf(scene).series[0].values, QList<double>({1, 2, 3}));
        const auto before = Ooxml::serializeDocument(*scene.doc->workbook()->charts[0].part->tree);
        const auto index = scene.doc->undoStack()->index();
        trigger(scene, ActionId::kCalcChartSelectData); QVERIFY(dialogOpened(scene, "chartSelectDataDialog"));
        const auto *values = waitItem(scene, "chartSeriesValues"); QVERIFY(values); QVERIFY(values->property("text").toString().isEmpty());
        QVERIFY(values->property("placeholderText").toString().contains(QStringLiteral("stored"), Qt::CaseInsensitive));
        QVERIFY(QMetaObject::invokeMethod(popup(scene, "chartSelectDataDialog"), "setField", Q_ARG(QVariant, QStringLiteral("name")), Q_ARG(QVariant, QStringLiteral("Stored sample"))));
        grab(scene, QStringLiteral("qindacalc_m110_stored_series_%1").arg(width));
        QVERIFY(answer(scene, "chartSelectDataDialog", true));
        QCOMPARE(scene.doc->undoStack()->index(), index + 1); QCOMPARE(modelOf(scene).series[0].name, QStringLiteral("Stored sample"));
        QCOMPARE(modelOf(scene).series[0].values, QList<double>({1, 2, 3})); QCOMPARE(modelOf(scene).series[1].values, QList<double>({10, 20, 30}));
        const auto *region = scene.doc->workbook()->charts[0].part->tree->child(Chart::Ex::ns(), u"chart")->child(Chart::Ex::ns(), u"plotArea")->child(Chart::Ex::ns(), u"plotAreaRegion");
        QCOMPARE(region->elements(Chart::Ex::ns(), u"series").size(), 3); QCOMPARE(region->elements(Chart::Ex::ns(), u"series")[0]->attr(u"hidden"), QStringLiteral("1"));
        const auto count = scene.doc->undoStack()->index(); QVERIFY(tools->applySelectData(tools->selectDataState()).isEmpty()); QCOMPARE(scene.doc->undoStack()->index(), count);
        scene.doc->undoStack()->undo(); QCOMPARE(Ooxml::serializeDocument(*scene.doc->workbook()->charts[0].part->tree), before);
        scene.doc->undoStack()->redo(); QCOMPARE(modelOf(scene).series[0].name, QStringLiteral("Stored sample"));
        Calc::RangeRef named; named.sheet = QStringLiteral("Sheet1"); named.range = {{1, 1}, {3, 1}};
        scene.doc->workbook()->defineName(QStringLiteral("ChartValues"), named);
        auto state = tools->selectDataState(); auto entries = state.value(QStringLiteral("series")).toList();
        auto first = entries[0].toMap(); first[QStringLiteral("valueFormula")] = QStringLiteral("ChartValues"); entries[0] = first; state[QStringLiteral("series")] = entries;
        QVERIFY(tools->applySelectData(state).isEmpty()); QCOMPARE(modelOf(scene).series[0].values, QList<double>({10, 20, 30}));
        state = tools->selectDataState(); entries = state.value(QStringLiteral("series")).toList(); first = entries[0].toMap();
        first[QStringLiteral("valueFormula")] = QStringLiteral("{3,7,11}"); entries[0] = first; state[QStringLiteral("series")] = entries;
        QVERIFY(tools->applySelectData(state).isEmpty()); QCOMPARE(modelOf(scene).series[0].values, QList<double>({3, 7, 11}));
    }

    void changeChartTypeAndCombo()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fillData(scene);
        QVERIFY(scene.host.chartTools()->insertChart({{QStringLiteral("kindId"), QStringLiteral("column.clustered")},
                                                      {QStringLiteral("range"), QStringLiteral("A1:D7")}}).isEmpty());
        const int steps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcChartChangeType);
        QVERIFY(dialogOpened(scene, "chartTypeDialog"));
        QQuickItem *family = scene.item(QStringLiteral("chartTypeFamily_bar"));
        QVERIFY(family != nullptr);
        click(scene, family);
        QQuickItem *kind = waitItem(scene, "chartTypeKind_bar.stacked");
        QVERIFY(kind != nullptr);
        click(scene, kind);
        grab(scene, QStringLiteral("qindacalc_m105_change_type"));
        QVERIFY(answer(scene, "chartTypeDialog", true));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        QCOMPARE(Chart::kindIdOf(modelOf(scene), 0), QStringLiteral("bar.stacked"));
        // Combo: the last series as a line on a secondary value axis.
        const QVariantMap state = scene.host.chartTools()->changeTypeState();
        QVariantList combo = state.value(QStringLiteral("series")).toList();
        QVariantMap last = combo.last().toMap();
        for (int i = 0; i < combo.size(); ++i) {
            QVariantMap entry = combo.at(i).toMap();
            entry.insert(QStringLiteral("kindId"), i == combo.size() - 1 ? QStringLiteral("line.markers") : QStringLiteral("column.clustered"));
            entry.insert(QStringLiteral("secondary"), i == combo.size() - 1);
            combo[i] = entry;
        }
        QVERIFY(scene.host.chartTools()->applyChangeType(QString(), combo).isEmpty());
        Chart::Model model = modelOf(scene);
        QCOMPARE(model.plots.size(), 2);
        QVERIFY(Chart::axisOfRole(model, Chart::AxisRole::SecondaryVertical) != nullptr);
        QCOMPARE(model.series.last().plot, 1);
        scene.doc->undoStack()->undo();
        QCOMPARE(modelOf(scene).plots.size(), 1);
    }

    void addChartElementsAreUndoSteps()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fillData(scene);
        QVERIFY(scene.host.chartTools()->insertChart({{QStringLiteral("kindId"), QStringLiteral("column.clustered")},
                                                      {QStringLiteral("range"), QStringLiteral("A1:D7")},
                                                      {QStringLiteral("title"), QStringLiteral("T")}}).isEmpty());
        const auto step = [&](const char *id) {
            const int before = scene.doc->undoStack()->count();
            trigger(scene, id);
            QVERIFY2(scene.doc->undoStack()->count() == before + 1, id);
        };
        step(ActionId::kCalcChartTitleOverlay);
        QVERIFY(modelOf(scene).title.overlay);
        step(ActionId::kCalcChartLegendBottom);
        QCOMPARE(modelOf(scene).legend.position, QStringLiteral("b"));
        step(ActionId::kCalcChartLabelsOutsideEnd);
        QCOMPARE(modelOf(scene).series.first().labels.format.position, QStringLiteral("outEnd"));
        QVERIFY(scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcChartLabelsOutsideEnd))->isChecked());
        step(ActionId::kCalcChartTrendLinear);
        QCOMPARE(modelOf(scene).series.first().trendlines.size(), 1);
        step(ActionId::kCalcChartErrorStdErr);
        QCOMPARE(modelOf(scene).series.first().errorBars.first().valueType, QStringLiteral("stdErr"));
        step(ActionId::kCalcChartGridMinorH);
        QVERIFY(Chart::axisOfRole(modelOf(scene), Chart::AxisRole::PrimaryVertical)->minorGridlines);
        step(ActionId::kCalcChartAxisTitlePrimaryV);
        QVERIFY(Chart::axisOfRole(modelOf(scene), Chart::AxisRole::PrimaryVertical)->title.present);
        step(ActionId::kCalcChartTableKeys);
        QVERIFY(modelOf(scene).dataTable.present);
        step("calcChartLayout_5");
        step("calcChartColors_7");
        step("calcChartStyle_8");
        // Excel refuses what does not apply: no up/down bars on a column chart.
        QVERIFY(!scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcChartUpDownBars))->isEnabled());
        // A trendline is refused on a stacked chart.
        QVERIFY(scene.host.chartTools()->applyChangeType(QStringLiteral("column.stacked"), {}).isEmpty());
        QVERIFY(!scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcChartTrendLinear))->isEnabled());
        // Every step leaves a chart dml-chart.xsd accepts.
        const QMap<QString, QString> failures = QindaOffice::Test::validateCharts(
            {{QStringLiteral("edited"), Calc::chartTree(scene.doc->workbook()->charts.first(), *scene.doc->workbook())}});
        QVERIFY2(failures.isEmpty(), qPrintable(failures.values().join(QLatin1Char('\n'))));
        grab(scene, QStringLiteral("qindacalc_m105_elements"));
    }

    void moveChartToAChartSheetAndBack()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fillData(scene);
        QVERIFY(scene.host.chartTools()->insertChart({{QStringLiteral("kindId"), QStringLiteral("line.standard")},
                                                      {QStringLiteral("range"), QStringLiteral("A1:D7")}}).isEmpty());
        const int row = scene.doc->workbook()->charts.first().anchorRow;
        const int col = scene.doc->workbook()->charts.first().anchorCol;
        const int steps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcChartMove);
        QVERIFY(dialogOpened(scene, "chartMoveDialog"));
        QVERIFY(setText(scene, "chartMoveSheetName", QStringLiteral("Trend")));
        grab(scene, QStringLiteral("qindacalc_m105_move_dialog"));
        QVERIFY(answer(scene, "chartMoveDialog", true));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        QCOMPARE(scene.doc->workbook()->sheetCount(), 2);
        QVERIFY(scene.doc->workbook()->sheetAt(1).isChartSheet());
        QCOMPARE(scene.doc->workbook()->sheetName(1), QStringLiteral("Trend"));
        QCOMPARE(scene.doc->activeSheet(), 1);
        QVERIFY(scene.host.chartSheetActive());
        QTRY_VERIFY(scene.item(QStringLiteral("chartSheetView"))->isVisible());
        // The chart sheet's chart is editable (Chart Design applies there).
        QVERIFY(scene.host.ribbonContexts().contains(QStringLiteral("chart")));
        trigger(scene, ActionId::kCalcChartLegendTop);
        QCOMPARE(modelOf(scene).legend.position, QStringLiteral("t"));
        grab(scene, QStringLiteral("qindacalc_m105_chart_sheet"));
        scene.doc->undoStack()->undo(); // the legend
        scene.doc->undoStack()->undo(); // the move: back on the worksheet
        QCOMPARE(scene.doc->workbook()->sheetCount(), 1);
        QCOMPARE(scene.doc->workbook()->charts.first().anchorRow, row);
        QCOMPARE(scene.doc->workbook()->charts.first().anchorCol, col);
        scene.doc->undoStack()->redo();
        QCOMPARE(scene.doc->workbook()->sheetCount(), 2);
        // And back onto Sheet1 as an object: the chart sheet goes.
        QVERIFY(scene.host.chartTools()->moveChart(false, QString(), 0).isEmpty());
        QCOMPARE(scene.doc->workbook()->sheetCount(), 1);
        QCOMPARE(scene.doc->workbook()->charts.first().sheet, 0);
        QVERIFY(!scene.host.chartSheetActive());
        // A name that is taken is refused, with Excel's wording.
        QVERIFY(!scene.host.chartTools()->moveChart(true, QStringLiteral("Sheet1"), -1).isEmpty());
        // Onto another worksheet as an object: it keeps its place there, and undo brings it back.
        scene.doc->insertSheet(QStringLiteral("Second"));
        scene.doc->setActiveSheet(0);
        scene.grid->selectChart(0);
        const int placedRow = scene.doc->workbook()->charts.first().anchorRow;
        QVERIFY(scene.host.chartTools()->moveChart(false, QString(), 1).isEmpty());
        QCOMPARE(scene.doc->workbook()->charts.first().sheet, 1);
        QCOMPARE(scene.doc->workbook()->charts.first().anchorRow, placedRow);
        QCOMPARE(scene.doc->activeSheet(), 1);
        scene.doc->undoStack()->undo();
        QCOMPARE(scene.doc->workbook()->charts.first().sheet, 0);
    }

    void formatPaneChangesAreUndoSteps()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fillData(scene);
        QVERIFY(scene.host.chartTools()->insertChart({{QStringLiteral("kindId"), QStringLiteral("column.clustered")},
                                                      {QStringLiteral("range"), QStringLiteral("A1:D7")},
                                                      {QStringLiteral("title"), QStringLiteral("T")}}).isEmpty());
        auto *tools = scene.host.chartTools();
        // The elements Current Selection lists.
        QStringList ids;
        for (const QVariant &entry : tools->elements()) {
            ids << entry.toMap().value(QStringLiteral("id")).toString();
        }
        QVERIFY(ids.contains(QStringLiteral("chartArea")) && ids.contains(QStringLiteral("axis:pv")) && ids.contains(QStringLiteral("series:2")));
        const int steps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcChartFormatSelection);
        QQuickItem *pane = scene.item(QStringLiteral("chartFormatPane"));
        QVERIFY(pane != nullptr);
        tools->selectElement(QStringLiteral("axis:pv"));
        QTRY_COMPARE(pane->property("kind").toString(), QStringLiteral("axis"));
        QVERIFY(tools->applyFormat(QStringLiteral("axis:pv"), {{QStringLiteral("min"), 5}, {QStringLiteral("max"), 90}, {QStringLiteral("logScale"), false},
                                                               {QStringLiteral("numberFormat"), QStringLiteral("0.0")}, {QStringLiteral("sourceLinked"), false}}).isEmpty());
        const Chart::Axis *axis = Chart::axisOfRole(modelOf(scene), Chart::AxisRole::PrimaryVertical);
        QVERIFY(axis != nullptr && axis->min && *axis->min == 5 && axis->max && *axis->max == 90);
        QCOMPARE(axis->numFmt.code, QStringLiteral("0.0"));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        QVERIFY(tools->applyFormat(QStringLiteral("series:0"), {{QStringLiteral("fillColor"), QStringLiteral("#c00000")}, {QStringLiteral("gapWidth"), 40}}).isEmpty());
        const Chart::Model model = modelOf(scene);
        QCOMPARE(model.series.first().shape.fill.color, QColor(QStringLiteral("#c00000")));
        QCOMPARE(model.plots.first().gapWidth, 40);
        QVERIFY(tools->applyFormat(QStringLiteral("chartArea"), {{QStringLiteral("fillMode"), QStringLiteral("solid")}, {QStringLiteral("fillColor"), QStringLiteral("#fff2cc")}}).isEmpty());
        QVERIFY(tools->applyFormat(QStringLiteral("title"), {{QStringLiteral("text"), QStringLiteral("Renamed")}}).isEmpty());
        QCOMPARE(modelOf(scene).title.text, QStringLiteral("Renamed"));
        QVERIFY(tools->applyFormat(QStringLiteral("legend"), {{QStringLiteral("position"), QStringLiteral("t")}}).isEmpty());
        QCOMPARE(modelOf(scene).legend.position, QStringLiteral("t"));
        scene.doc->undoStack()->undo();
        QCOMPARE(modelOf(scene).legend.position, QStringLiteral("b")); // Excel's default for a column chart
        QCOMPARE(modelOf(scene).title.text, QStringLiteral("Renamed"));  // only the legend step was undone
        // A control of the pane itself: a click on "Values in reverse order" reverses the axis.
        tools->selectElement(QStringLiteral("axis:pv"));
        QQuickItem *reversed = waitItem(scene, "chartAxisReversed");
        QVERIFY(reversed != nullptr);
        const int before = scene.doc->undoStack()->index(); // (count() would not grow: the undone legend step is dropped)
        click(scene, reversed);
        QTRY_VERIFY(Chart::axisOfRole(modelOf(scene), Chart::AxisRole::PrimaryVertical)->reversed);
        QCOMPARE(scene.doc->undoStack()->index(), before + 1);
        scene.doc->undoStack()->undo();
        QVERIFY(!Chart::axisOfRole(modelOf(scene), Chart::AxisRole::PrimaryVertical)->reversed);
        grab(scene, QStringLiteral("qindacalc_m105_format_pane"));
    }
};

CALC_TEST_MAIN(CalcChartsUiTest)
#include "tst_calc_charts_ui.moc"
