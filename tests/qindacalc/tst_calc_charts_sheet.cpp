// SPDX-License-Identifier: GPL-3.0-or-later
// M105 (D-122): charts on the sheet itself — drawn over the cells from the
// live data, selected, moved, resized and deleted with the mouse and the
// keyboard (one undo step each), refused on a protected sheet, kept by crash
// recovery — and the contextual Chart Design and Format tabs. The gallery
// test lays one chart of every family (with the elements that make them
// different) on a sheet and saves grabs at 1280 and 520 px, light and dark
// (QQO_GRAB_DIR), the pictures the reviewer looks at.
#include "calc_m78_support.h"

#include "chart_data.h"
#include "chart_doc.h"
#include "desktop_appearance.h"
#include "ooxml_xml.h"

#include <QUndoStack>

#include <functional>

using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace Chart = QindaOffice::Chart;
namespace Ooxml = QindaOffice::Ooxml;

namespace {

void fillData(CalcTest::Scene &scene)
{
    for (int c = 0; c < 3; ++c) {
        type(scene, 0, 1 + c, QStringList{QStringLiteral("North"), QStringLiteral("South"), QStringLiteral("West")}.at(c));
    }
    for (int r = 0; r < 6; ++r) {
        type(scene, 1 + r, 0, QStringLiteral("M%1").arg(r + 1));
        for (int c = 0; c < 3; ++c) {
            type(scene, 1 + r, 1 + c, QString::number(20 + r * (c + 2) + c * 7 + (r % 3) * 4));
        }
    }
}

QPoint inWindow(CalcTest::Scene &scene, const QPointF &itemPoint)
{
    return scene.grid->mapToScene(itemPoint).toPoint();
}

int insert(CalcTest::Scene &scene, const QString &kind, const QString &range, int row, int col, int widthPx = 480)
{
    QVariantMap request{{QStringLiteral("kindId"), kind}, {QStringLiteral("range"), range}};
    const QString problem = scene.host.chartTools()->insertChart(request);
    if (!problem.isEmpty()) {
        qWarning() << kind << problem;
        return -1;
    }
    const int index = int(scene.doc->workbook()->charts.size()) - 1;
    scene.doc->setChartGeometry(index, row, col, 0, 0, widthPx, 288);
    return index;
}

bool edit(CalcTest::Scene &scene, int index, const std::function<bool(Chart::Doc &)> &fn)
{
    return scene.doc->editChart(index, QStringLiteral("test"), fn);
}

} // namespace

class CalcChartsSheetTest : public QObject {
    Q_OBJECT
private slots:
    void aChartPaintsOverTheCellsAndFollowsThem()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fillData(scene);
        const int index = insert(scene, QStringLiteral("column.clustered"), QStringLiteral("A1:D7"), 9, 1);
        QCOMPARE(index, 0);
        QTest::qWait(100);
        const QRectF frame = scene.grid->chartItemRect(0);
        QVERIFY2(frame.width() > 400 && frame.height() > 250, qPrintable(QStringLiteral("%1x%2").arg(frame.width()).arg(frame.height())));
        QImage before = scene.window->grabWindow();
        const QRect inside = QRectF(scene.grid->mapToScene(frame.topLeft()), frame.size()).toRect().adjusted(20, 20, -20, -20);
        QSet<QRgb> colours;
        for (int y = inside.top(); y < inside.bottom(); y += 5) {
            for (int x = inside.left(); x < inside.right(); x += 5) {
                colours.insert(before.pixel(x, y));
            }
        }
        QVERIFY2(colours.size() > 4, "the chart paints bars, grid lines and text over the empty cells");
        // New data moves the bars (the series are formulas, drawn live).
        type(scene, 1, 1, QStringLiteral("900"));
        QTest::qWait(100);
        QVERIFY(scene.window->grabWindow() != before);
    }

    void selectMoveResizeDeleteWithMouseAndKeys()
    {
        // AGENT-NOTE: tall enough that the moved chart's bottom-right handle
        // and the resize drag below it stay inside the window — with every
        // Excel-parity tab merged (M104-M114) the ribbon pushes the grid
        // down, and at 800 px the drag left the window and never resized.
        Scene scene(QSize(1280, 1000));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fillData(scene);
        QCOMPARE(insert(scene, QStringLiteral("column.clustered"), QStringLiteral("A1:D7"), 9, 1), 0);
        scene.grid->selectChart(-1);
        QVERIFY(!scene.host.ribbonContexts().contains(QStringLiteral("chart")));
        const QRectF frame = scene.grid->chartItemRect(0);
        // A click on the chart selects it (and not the cell under it).
        const QPoint center = inWindow(scene, frame.center());
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, center);
        QCOMPARE(scene.grid->selectedChart(), 0);
        QVERIFY(scene.host.ribbonContexts().contains(QStringLiteral("chart")));
        // Drag it by its body: one undo step, the anchor moves.
        const int steps = scene.doc->undoStack()->count();
        const int row = scene.doc->workbook()->charts.first().anchorRow;
        const int col = scene.doc->workbook()->charts.first().anchorCol;
        QTest::mousePress(scene.window, Qt::LeftButton, Qt::NoModifier, center);
        QTest::mouseMove(scene.window, center + QPoint(60, 30));
        QTest::mouseMove(scene.window, center + QPoint(130, 70));
        QTest::mouseRelease(scene.window, Qt::LeftButton, Qt::NoModifier, center + QPoint(130, 70));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        const Calc::ChartSpec moved = scene.doc->workbook()->charts.first();
        QVERIFY(moved.anchorRow > row || moved.anchorCol > col);
        QCOMPARE(moved.widthPx, 480);
        QVERIFY(moved.geometryEdited);
        // Resize by the bottom-right handle.
        const QPoint handle = inWindow(scene, scene.grid->chartHandle(4)) ;
        QTest::mousePress(scene.window, Qt::LeftButton, Qt::NoModifier, handle);
        QTest::mouseMove(scene.window, handle + QPoint(40, 30));
        QTest::mouseMove(scene.window, handle + QPoint(80, 50));
        QTest::mouseRelease(scene.window, Qt::LeftButton, Qt::NoModifier, handle + QPoint(80, 50));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 2);
        QVERIFY(scene.doc->workbook()->charts.first().widthPx >= 540);
        QVERIFY(scene.doc->workbook()->charts.first().heightPx >= 330);
        // The Size group of the Format tab shows it, and sets it.
        QCOMPARE(scene.host.chartTools()->geometry().value(QStringLiteral("widthPx")).toInt(), scene.doc->workbook()->charts.first().widthPx);
        scene.host.chartTools()->setSize(600, 300);
        QCOMPARE(scene.doc->workbook()->charts.first().widthPx, 600);
        // Delete removes the chart, Undo brings it back; Escape lets go.
        scene.grid->forceActiveFocus();
        QTRY_VERIFY(scene.grid->hasActiveFocus());
        QTest::keyClick(scene.window, Qt::Key_Delete);
        QCOMPARE(scene.doc->workbook()->charts.size(), 0);
        QVERIFY(!scene.host.ribbonContexts().contains(QStringLiteral("chart")));
        scene.doc->undoStack()->undo();
        QCOMPARE(scene.doc->workbook()->charts.size(), 1);
        scene.grid->selectChart(0);
        QTest::keyClick(scene.window, Qt::Key_Escape);
        QCOMPARE(scene.grid->selectedChart(), -1);
        // A click on the cells lets go of the chart.
        scene.grid->selectChart(0);
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, inWindow(scene, QPointF(scene.grid->headerWidth() + 20, scene.grid->headerHeight() + 12)));
        QCOMPARE(scene.grid->selectedChart(), -1);
    }

    void aProtectedSheetKeepsItsCharts()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fillData(scene);
        QCOMPARE(insert(scene, QStringLiteral("column.clustered"), QStringLiteral("A1:D7"), 9, 1), 0);
        Calc::SheetProtection protection = scene.doc->workbook()->sheetAt(0).protection();
        protection.enabled = true;
        protection.objects = true;
        scene.doc->workbook()->sheetAt(0).setProtection(protection);
        scene.host.chartTools()->selectElement(QStringLiteral("chartArea"));
        scene.grid->selectChart(0);
        const int steps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcChartLegendTop);
        QCOMPARE(scene.doc->undoStack()->count(), steps);
        QVERIFY(scene.host.statusMessage().contains(QStringLiteral("protected")));
        QVERIFY(!scene.doc->setChartGeometry(0, 12, 3, 0, 0, 400, 300));
        QVERIFY(!scene.doc->deleteChart(0));
        QVERIFY(!scene.doc->moveChart(0, true, QStringLiteral("Protected move")));
        QCOMPARE(scene.doc->workbook()->charts.size(), 1);
    }

    void chartSelectionFollowsIdentity()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); fillData(scene);
        QCOMPARE(insert(scene, QStringLiteral("histogram"), QStringLiteral("B1:B7"), 3, 0), 0);
        QCOMPARE(insert(scene, QStringLiteral("waterfall"), QStringLiteral("A1:B7"), 5, 1), 1);
        scene.grid->selectChart(1); const auto id = scene.doc->workbook()->charts[1].id;
        QVERIFY(scene.doc->deleteChart(0)); QCOMPARE(scene.grid->selectedChart(), 0); QCOMPARE(scene.doc->workbook()->charts[0].id, id);
        QVERIFY(scene.doc->deleteChart(0)); QCOMPARE(scene.grid->selectedChart(), -1);
        scene.doc->undoStack()->undo(); QCOMPARE(scene.grid->selectedChart(), -1);
    }

    void crashRecoveryKeepsTheChartAsEdited()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fillData(scene);
        QCOMPARE(insert(scene, QStringLiteral("line.markers"), QStringLiteral("A1:D7"), 9, 1), 0);
        scene.grid->selectChart(0);
        trigger(scene, ActionId::kCalcChartLegendTop);
        trigger(scene, ActionId::kCalcChartTrendLinear);
        SpreadsheetDocument restored;
        QString error;
        QVERIFY2(restored.loadRecovery(scene.doc->recoverySnapshot(), &error), qPrintable(error));
        QCOMPARE(restored.workbook()->charts.size(), 1);
        const Calc::ChartSpec &a = scene.doc->workbook()->charts.first();
        const Calc::ChartSpec &b = restored.workbook()->charts.first();
        QVERIFY(b.part && b.part->tree);
        QCOMPARE(Ooxml::serializeFragment(*b.part->tree), Ooxml::serializeFragment(*a.part->tree));
        QCOMPARE(b.anchorRow, a.anchorRow);
        QCOMPARE(b.widthPx, a.widthPx);
        QCOMPARE(b.part->edited, a.part->edited);
        const Chart::Model model = Calc::chartModel(b, *restored.workbook());
        QCOMPARE(model.legend.position, QStringLiteral("t"));
        QCOMPARE(model.series.first().trendlines.size(), 1);
    }

    void theChartTabsFollowTheSelection_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("wide") << 1280;
        QTest::newRow("narrow") << 520;
    }
    void theChartTabsFollowTheSelection()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        fillData(scene);
        QCOMPARE(insert(scene, QStringLiteral("column.clustered"), QStringLiteral("A1:D7"), 9, 1), 0);
        scene.grid->selectChart(0);
        QVERIFY(scene.host.ribbonContexts().contains(QStringLiteral("chart")));
        QQuickItem *ribbon = scene.item(QStringLiteral("officeRibbon"));
        QVERIFY(ribbon != nullptr);
        for (const char *tab : {"chartDesign", "chartFormat"}) {
            QVariant ok;
            QMetaObject::invokeMethod(ribbon, "activateTab", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, QString::fromLatin1(tab)));
            QVERIFY2(ok.toBool(), tab);
            grab(scene, QStringLiteral("qindacalc_m105_%1_%2").arg(QString::fromLatin1(tab)).arg(width));
        }
        // Without the chart the tabs go.
        scene.grid->selectChart(-1);
        QVERIFY(!scene.host.ribbonContexts().contains(QStringLiteral("chart")));
        // Every Chart Design command is an ActionEntry (the ribbon shows them all); off without a chart.
        for (const QString &id : {QStringLiteral("calcChartAxisPrimaryHAction"), QStringLiteral("calcChartMoreTrendlineAction"),
                                  QStringLiteral("calcChartLayout_11"), QStringLiteral("calcChartColors_11"), QStringLiteral("calcChartStyle_14"),
                                  QStringLiteral("calcChartSelectDataAction")}) {
            QVERIFY2(scene.host.actions()->entry(id) != nullptr, qPrintable(id));
            QVERIFY2(!scene.host.actions()->entry(id)->isEnabled(), qPrintable(id + QStringLiteral(" is off without a chart")));
        }
    }

    // The exported menu tree is capped (1,024 items, each id once) and QindaCalc's is close to it:
    // the Chart Tools menu holds one entry per dialog and a submenu of "More … Options", nothing per
    // option or gallery item (those are ribbon-only, D-122).
    void theChartMenuStaysLean()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        const QindaOffice::Quick::MenuNode *menu = scene.host.menuTree()->find(QStringLiteral("calcChartMenu"));
        QVERIFY(menu != nullptr);
        std::function<int(const QindaOffice::Quick::MenuNode &)> count = [&count](const QindaOffice::Quick::MenuNode &node) {
            int n = 1;
            for (const QindaOffice::Quick::MenuNode &child : node.children) {
                n += count(child);
            }
            return n;
        };
        QVERIFY2(count(*menu) <= 24, qPrintable(QStringLiteral("the Chart Tools menu has %1 nodes").arg(count(*menu))));
        // The dialogs and panes are in it, by their stable ids (an action id anywhere under the menu).
        std::function<bool(const QindaOffice::Quick::MenuNode &, const QString &)> has =
            [&has](const QindaOffice::Quick::MenuNode &node, const QString &id) {
                if (node.id == id) {
                    return true;
                }
                for (const QindaOffice::Quick::MenuNode &child : node.children) {
                    if (has(child, id)) {
                        return true;
                    }
                }
                return false;
            };
        for (const char *id : {"calcChartSelectDataAction", "calcChartChangeTypeAction", "calcChartMoveAction",
                               "calcChartFormatSelectionAction", "calcChartMoreTrendlineAction", "calcChartDeleteAction"}) {
            QVERIFY2(has(*menu, QString::fromLatin1(id)), id);
        }
        // The galleries and options are not (the ribbon has them).
        QVERIFY(!has(*menu, QStringLiteral("calcChartLayout_1")));
        QVERIFY(!has(*menu, QStringLiteral("calcChartLabelsCenterAction")));
    }

    // One chart of every family, with the elements that make each one itself.
    void galleryOfEveryChartType_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<QString>("theme");
        QTest::newRow("wide light") << 1280 << QStringLiteral("qinda-light");
        QTest::newRow("wide dark") << 1280 << QStringLiteral("qinda-dark");
        QTest::newRow("narrow light") << 520 << QStringLiteral("qinda-light");
        QTest::newRow("narrow dark") << 520 << QStringLiteral("qinda-dark");
    }
    void galleryOfEveryChartType()
    {
        QFETCH(int, width);
        QFETCH(QString, theme);
        Scene scene(QSize(width, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QString error;
        if (!QindaOffice::Quick::DesktopAppearance::publishTheme(scene.engine, theme, false, &error)) {
            QSKIP(qPrintable(QStringLiteral("theme %1 is not installed: %2").arg(theme, error)));
        }
        fillData(scene);
        // XY and stock data.
        for (int r = 0; r < 7; ++r) {
            type(scene, 1 + r, 6, QString::number(r + 1));
            type(scene, 1 + r, 7, QString::number(5 + (r * 7) % 11));
            type(scene, 1 + r, 8, QString::number(2 + r % 4));
        }
        type(scene, 0, 6, QStringLiteral("X"));
        type(scene, 0, 7, QStringLiteral("Y"));
        type(scene, 0, 8, QStringLiteral("Size"));
        const QStringList stockNames{QStringLiteral("Volume"), QStringLiteral("Open"), QStringLiteral("High"), QStringLiteral("Low"), QStringLiteral("Close")};
        for (int i = 0; i < 5; ++i) {
            type(scene, 0, 11 + i, stockNames.at(i));
        }
        for (int r = 0; r < 6; ++r) {
            type(scene, 1 + r, 10, QStringLiteral("D%1").arg(r + 1));
            const int base = 40 + r * 2;
            const int values[] = {1000 + r * 90, base - 1, base + 6, base - 5, base + 2};
            for (int i = 0; i < 5; ++i) {
                type(scene, 1 + r, 11 + i, QString::number(values[i]));
            }
        }
        struct Item {
            const char *kind;
            const char *range;
            std::function<bool(Chart::Doc &)> elements;
        };
        const auto labels = [](bool percent) {
            return [percent](Chart::Doc &d) {
                Chart::DataLabelOptions options;
                options.value = !percent;
                options.percent = percent;
                options.category = percent;
                options.position = percent ? QStringLiteral("bestFit") : QStringLiteral("outEnd");
                options.leaderLines = percent;
                return d.setDataLabels(-1, options) && d.setChartTitle(Chart::TitleMode::Above, percent ? QStringLiteral("Share by region") : QStringLiteral("Sales by month"));
            };
        };
        const QList<Item> items{
            {"column.clustered", "A1:D7", [&](Chart::Doc &d) { return labels(false)(d) && d.setLegend(Chart::LegendMode::Bottom); }},
            {"bar.stacked", "A1:D7", [](Chart::Doc &d) { return d.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Stacked bars")) && d.setGridlines(Chart::AxisRole::PrimaryHorizontal, true, false); }},
            {"line.markers", "A1:D7", [](Chart::Doc &d) {
                 Chart::Trendline line;
                 line.type = QStringLiteral("linear");
                 line.forward = 2;
                 return d.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Trend")) && d.setTrendline(0, line);
             }},
            {"pie.exploded", "A1:B7", [&](Chart::Doc &d) { return labels(true)(d) && d.setLegend(Chart::LegendMode::Right); }},
            {"doughnut.standard", "A1:C7", [](Chart::Doc &d) { return d.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Doughnut")) && d.setPieOptions(0, 30, 60, std::nullopt); }},
            {"area.stacked", "A1:D7", [](Chart::Doc &d) { return d.applyQuickLayout(5) && d.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Stacked area")); }},
            {"scatter.smoothMarkers", "G1:H8", [](Chart::Doc &d) {
                 Chart::Trendline line;
                 line.type = QStringLiteral("poly");
                 line.order = 2;
                 line.displayEquation = true;
                 line.displayRSquared = true;
                 return d.setTrendline(0, line) && d.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Scatter + polynomial"));
             }},
            {"bubble.standard", "G1:I8", [](Chart::Doc &d) { return d.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Bubbles")); }},
            {"radar.filled", "A1:D7", [](Chart::Doc &d) { return d.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Filled radar")); }},
            {"stock.vohlc", "K1:P7", [](Chart::Doc &d) { return d.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Open-high-low-close")); }},
            {"surface.contour", "A1:D7", [](Chart::Doc &d) { return d.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Contour (drawn flat)")); }},
            {"combo.columnLineSecondary", "A1:D7", [](Chart::Doc &d) { return d.setDataTable(true, true) && d.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Combo with a data table")); }},
            {"column.clustered", "A1:C7", [](Chart::Doc &d) {
                 Chart::ErrorBarOptions bars;
                 bars.valueType = QStringLiteral("percentage");
                 bars.value = 10;
                 return d.setErrorBars(-1, bars) && d.setAxisTitle(Chart::AxisRole::PrimaryVertical, QStringLiteral("Units")) && d.setAxisTitle(Chart::AxisRole::PrimaryHorizontal, QStringLiteral("Month"));
             }},
            {"column3d.clustered", "A1:D7", [](Chart::Doc &d) { return d.setChartTitle(Chart::TitleMode::Above, QStringLiteral("3-D column (drawn flat)")); }},
            {"pie.ofPie", "A1:B7", [](Chart::Doc &d) { return d.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Pie of pie")); }},
            {"line.stackedMarkers", "A1:D7", [](Chart::Doc &d) { return d.setAxisLogBase(Chart::AxisRole::PrimaryVertical, 10) && d.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Log axis")); }},
        };
        // Two charts abreast in a wide window, one in a narrow one (a 520 px window shows
        // 450 px of cells), so every chart is whole in some grab.
        const int columns = width >= 1000 ? 2 : 1;
        const int chartWidth = width >= 1000 ? 480 : 420;
        int placed = 0;
        for (const Item &item : items) {
            const int row = 10 + (placed / columns) * 17;
            // (A column is 96 px: a 480 px chart is five columns, so the second one starts at column 7.)
            const int col = columns == 1 ? 0 : 1 + (placed % columns) * 6;
            const int index = insert(scene, QString::fromLatin1(item.kind), QString::fromLatin1(item.range), row, col, chartWidth);
            QVERIFY2(index >= 0, item.kind);
            QVERIFY2(edit(scene, index, item.elements), item.kind);
            ++placed;
        }
        // The stock chart also gets its up/down bars, the combo its second axis.
        QVERIFY(edit(scene, 9, [](Chart::Doc &d) { return d.setUpDownBars(true); }));
        QCOMPARE(int(scene.doc->workbook()->charts.size()), int(items.size()));
        scene.grid->selectChart(0);
        QTest::qWait(150);
        const int shots = width >= 1000 ? 6 : 8;
        for (int shot = 0; shot < shots; ++shot) {
            scene.grid->setProperty("scrollY", shot * (width >= 1000 ? 520 : 680));
            scene.grid->setProperty("scrollX", 0);
            grab(scene, QStringLiteral("M105-xl-charts-gallery-%1-%2-%3").arg(width).arg(theme == u"qinda-dark" ? u"dark" : u"light").arg(shot + 1));
        }
    }
};

CALC_TEST_MAIN(CalcChartsSheetTest)
#include "tst_calc_charts_sheet.moc"
