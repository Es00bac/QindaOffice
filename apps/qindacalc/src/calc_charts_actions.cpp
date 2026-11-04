// SPDX-License-Identifier: GPL-3.0-or-later
// Charts in QindaCalc (calc_charts.h, M105, D-122): the Add Chart Element
// actions, the Quick Layout, Change Colors and Chart Styles galleries, and the
// lean Insert ▸ Chart Tools menu (the ribbon's tabs show every entry; see insertMenus).

#include "calc_charts.h"
#include "calc_charts_tables.h"

#include "calc_host.h"
#include "spreadsheet_document.h"

#include <tuple>

namespace QindaOffice::Apps::QindaCalc {

namespace Chart = QindaOffice::Chart;
using Quick::ActionEntry;
using Quick::MenuNode;
using namespace ChartTables;

void CalcCharts::createElementActions(Quick::ActionModel *model)
{
    const auto toggle = [this, model](const char *actionId, const QString &text, const char *icon, const std::function<void(bool)> &run) {
        ActionEntry *entry = model->add(id(actionId), text, {}, id(icon));
        entry->setCheckable(true);
        connect(entry, &ActionEntry::toggled, this, [this, run](bool on) {
            if (!m_host->m_syncing) {
                run(on);
            }
        });
        return entry;
    };
    const auto radio = [this, model](const char *actionId, const QString &text, const char *icon, const QString &group,
                                     const std::function<void()> &run) {
        ActionEntry *entry = model->add(id(actionId), text, {}, id(icon));
        entry->setCheckable(true);
        entry->setRadioGroup(group);
        connect(entry, &ActionEntry::triggered, this, [this, run] {
            if (!m_host->m_syncing) {
                run();
            }
        });
        return entry;
    };
    for (const RoleId &axis : kAxes) {
        const Chart::AxisRole role = axis.role;
        toggle(axis.id, tr(axis.text), "ruler", [this, role](bool on) {
            change([role, on](Chart::Doc &doc) { return doc.setAxisVisible(role, on); }, tr("Chart axes"));
        });
    }
    for (const RoleId &axis : kAxisTitles) {
        const Chart::AxisRole role = axis.role;
        toggle(axis.id, tr(axis.text), "type", [this, role](bool on) {
            change([role, on](Chart::Doc &doc) { return doc.setAxisTitle(role, on ? tr("Axis Title") : QString()); }, tr("Axis title"));
        });
    }
    const std::tuple<const char *, Chart::TitleMode, const char *> titles[] = {
        {ActionId::kCalcChartTitleNone, Chart::TitleMode::None, QT_TR_NOOP("&None")},
        {ActionId::kCalcChartTitleAbove, Chart::TitleMode::Above, QT_TR_NOOP("&Above Chart")},
        {ActionId::kCalcChartTitleOverlay, Chart::TitleMode::Overlay, QT_TR_NOOP("&Centered Overlay")}};
    for (const auto &[actionId, mode, text] : titles) {
        const Chart::TitleMode titleMode = mode;
        radio(actionId, tr(text), "type", QStringLiteral("calcChartTitle"), [this, titleMode] {
            change([titleMode](Chart::Doc &doc) { return doc.setChartTitle(titleMode); }, tr("Chart title"));
        });
    }
    for (const LabelId &label : kLabels) {
        const QString position = QString::fromLatin1(label.position);
        radio(label.id, tr(label.text), "tag", QStringLiteral("calcChartLabels"), [this, position] { addLabels(position); });
    }
    const std::tuple<const char *, bool, bool, const char *> tables[] = {
        {ActionId::kCalcChartTableNone, false, false, QT_TR_NOOP("&None")},
        {ActionId::kCalcChartTableKeys, true, true, QT_TR_NOOP("With Legend &Keys")},
        {ActionId::kCalcChartTableNoKeys, true, false, QT_TR_NOOP("&No Legend Keys")}};
    for (const auto &[actionId, on, keys, text] : tables) {
        const bool tableOn = on;
        const bool legendKeys = keys;
        radio(actionId, tr(text), "table-2", QStringLiteral("calcChartTable"), [this, tableOn, legendKeys] {
            change([tableOn, legendKeys](Chart::Doc &doc) { return doc.setDataTable(tableOn, legendKeys); }, tr("Data table"));
        });
    }
    const std::pair<const char *, const char *> errors[] = {
        {ActionId::kCalcChartErrorNone, ""}, {ActionId::kCalcChartErrorStdErr, "stdErr"},
        {ActionId::kCalcChartErrorPercentage, "percentage"}, {ActionId::kCalcChartErrorStdDev, "stdDev"}};
    const QStringList errorTexts{tr("&None"), tr("Standard &Error"), tr("&Percentage"), tr("Standard &Deviation")};
    for (int i = 0; i < 4; ++i) {
        const QString type = QString::fromLatin1(errors[i].second);
        radio(errors[i].first, errorTexts.at(i), "sigma", QStringLiteral("calcChartErrors"), [this, type] { addErrorBars(type); });
    }
    for (const GridId &grid : kGrids) {
        const GridId g = grid;
        toggle(grid.id, tr(grid.text), "grid-3x3", [this, g](bool on) {
            change([g, on](Chart::Doc &doc) {
                const Chart::Model m = doc.model();
                const Chart::Axis *axis = Chart::axisOfRole(m, g.role);
                const bool major = g.major ? on : (axis != nullptr && axis->majorGridlines);
                const bool minor = g.major ? (axis != nullptr && axis->minorGridlines) : on;
                return doc.setGridlines(g.role, major, minor);
            }, tr("Chart gridlines"));
        });
    }
    for (const LegendId &legend : kLegends) {
        const Chart::LegendMode mode = legend.mode;
        radio(legend.id, tr(legend.text), "list", QStringLiteral("calcChartLegend"), [this, mode] {
            change([mode](Chart::Doc &doc) { return doc.setLegend(mode); }, tr("Chart legend"));
        });
    }
    radio(ActionId::kCalcChartLinesNone, tr("&None"), "minus", QStringLiteral("calcChartLines"), [this] {
        change([](Chart::Doc &doc) {
            const bool any = doc.setDropLines(false) | doc.setHighLowLines(false) | doc.setSeriesLines(false);
            return any;
        }, tr("Chart lines"));
    });
    toggle(ActionId::kCalcChartDropLines, tr("&Drop Lines"), "arrow-down-to-line",
           [this](bool on) { change([on](Chart::Doc &doc) { return doc.setDropLines(on); }, tr("Drop lines")); });
    toggle(ActionId::kCalcChartHighLowLines, tr("&High-Low Lines"), "move-vertical",
           [this](bool on) { change([on](Chart::Doc &doc) { return doc.setHighLowLines(on); }, tr("High-low lines")); });
    toggle(ActionId::kCalcChartSeriesLines, tr("&Series Lines"), "spline",
           [this](bool on) { change([on](Chart::Doc &doc) { return doc.setSeriesLines(on); }, tr("Series lines")); });
    const std::pair<const char *, const char *> trends[] = {
        {ActionId::kCalcChartTrendNone, ""}, {ActionId::kCalcChartTrendLinear, "linear"}, {ActionId::kCalcChartTrendExponential, "exp"},
        {ActionId::kCalcChartTrendForecast, "forecast"}, {ActionId::kCalcChartTrendMovingAverage, "movingAvg"}};
    const QStringList trendTexts{tr("&None"), tr("&Linear"), tr("&Exponential"), tr("Linear &Forecast"), tr("&Moving Average")};
    for (int i = 0; i < 5; ++i) {
        const QString type = QString::fromLatin1(trends[i].second);
        radio(trends[i].first, trendTexts.at(i), "trending-up", QStringLiteral("calcChartTrend"), [this, type] { addTrendline(type); });
    }
    radio(ActionId::kCalcChartUpDownNone, tr("&None"), "minus", QStringLiteral("calcChartUpDown"), [this] {
        change([](Chart::Doc &doc) { return doc.setUpDownBars(false); }, tr("Up/down bars"));
    });
    radio(ActionId::kCalcChartUpDownBars, tr("&Up/Down Bars"), "arrow-up-down", QStringLiteral("calcChartUpDown"), [this] {
        change([](Chart::Doc &doc) { return doc.setUpDownBars(true); }, tr("Up/down bars"));
    });
}

void CalcCharts::createGalleryActions(Quick::ActionModel *model)
{
    const auto make = [this, model](const QString &actionId, const QString &text, const char *icon, const QString &group,
                                    const std::function<void()> &run) {
        ActionEntry *entry = model->add(actionId, text, {}, id(icon));
        if (!group.isEmpty()) {
            entry->setCheckable(true);
            entry->setRadioGroup(group);
        }
        connect(entry, &ActionEntry::triggered, this, [this, run] {
            if (!m_host->m_syncing) {
                run();
            }
        });
    };
    for (int n = 1; n <= 11; ++n) {
        make(QStringLiteral("calcChartLayout_%1").arg(n), Chart::quickLayoutName(n), "layout-template", {}, [this, n] {
            change([n](Chart::Doc &doc) { return doc.applyQuickLayout(n); }, tr("Quick layout"));
        });
    }
    const QList<Chart::ColorPalette> palettes = Chart::colorPalettes({});
    for (const Chart::ColorPalette &palette : palettes) {
        const int n = palette.id;
        make(QStringLiteral("calcChartColors_%1").arg(n), palette.name, "palette", {}, [this, n] {
            change([n](Chart::Doc &doc) { return doc.applyColors(n); }, tr("Change chart colors"));
        });
    }
    for (int n = 1; n <= 14; ++n) {
        make(QStringLiteral("calcChartStyle_%1").arg(n), Chart::styleName(n), "paintbrush", {}, [this, n] {
            change([n](Chart::Doc &doc) { return doc.applyStyle(n); }, tr("Chart style"));
        });
    }
}

// ---- menus -----------------------------------------------------------------------------------

// AGENT-NOTE (D-122): the exported menu tree is capped — at most
// QindaQt::Shell::GlobalMenu::Protocol::kMaxTotalItems (1,024) items, each id
// once (menu_limits.h) — and QindaCalc's is close to it. So the Chart Tools menu is
// lean: one entry per dialog or pane, plus one submenu of "More … Options"
// that open the Format pane on an element. Add Chart Element's options, Quick
// Layout, Change Colors and Chart Styles are ActionEntries on the ribbon
// (CalcRibbonLayout.qml's Chart Design tab) only: the panel cannot activate
// them and the command palette, which lists the tree, does not find them.
// Do not add a menu entry per option or per gallery item; tst_calc_charts_sheet
// keeps the Chart Tools menu under a budget.
void CalcCharts::insertMenus(Quick::MenuTree *tree)
{
    const auto a = [](const char *actionId) { return MenuNode::action(id(actionId)); };
    const QList<MenuNode> elements{a(ActionId::kCalcChartMoreAxes),       a(ActionId::kCalcChartMoreAxisTitles),
                                   a(ActionId::kCalcChartMoreTitle),      a(ActionId::kCalcChartMoreDataLabels),
                                   a(ActionId::kCalcChartMoreDataTable),  a(ActionId::kCalcChartMoreErrorBars),
                                   a(ActionId::kCalcChartMoreGridlines),  a(ActionId::kCalcChartMoreLegend),
                                   a(ActionId::kCalcChartMoreTrendline)};
    const QList<MenuNode> items{a(ActionId::kCalcChartSelectData),
                                a(ActionId::kCalcChartChangeType),
                                a(ActionId::kCalcChartMove),
                                a(ActionId::kCalcChartSwitchRowColumn),
                                MenuNode::separator(),
                                a(ActionId::kCalcChartFormatSelection),
                                MenuNode::submenu(QStringLiteral("calcChartFormatMenu"), tr("Format &Element"), elements),
                                a(ActionId::kCalcChartResetStyle),
                                MenuNode::separator(),
                                a(ActionId::kCalcChartDelete)};
    // Under Insert, with Charts: a top-level menu of its own would change every
    // Calc window's menu bar (and its structural fixtures) for one contextual set.
    tree->appendTo(QStringLiteral("calcInsertMenu"), MenuNode::separator());
    tree->appendTo(QStringLiteral("calcInsertMenu"), MenuNode::submenu(QStringLiteral("calcChartMenu"), tr("Chart &Tools"), items));
}

} // namespace QindaOffice::Apps::QindaCalc
