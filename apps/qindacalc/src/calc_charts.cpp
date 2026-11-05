// SPDX-License-Identifier: GPL-3.0-or-later
// Charts in QindaCalc (calc_charts.h, M105, D-122): the actions, menus and
// enabled/checked state of the contextual Chart Design and Format tabs.

#include "calc_charts.h"
#include "calc_charts_tables.h"

#include "calc_host.h"
#include "spreadsheet_document.h"
#include "standard_actions.h"

#include "chart_data.h"
#include "drawing_geometry.h"
#include "workbook.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
namespace Chart = QindaOffice::Chart;
using Quick::ActionEntry;
using Quick::MenuNode;
namespace ActionId = Quick::ActionId;

using namespace ChartTables;

CalcCharts::CalcCharts(CalcHost *host)
    : QObject(host)
    , m_host(host)
{
}

int CalcCharts::current() const
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    const qint32 active = m_host->spreadsheetDocument()->activeSheet();
    if (book->sheetAt(active).isChartSheet()) {
        for (int i = 0; i < book->charts.size(); ++i) {
            if (book->charts.at(i).sheet == active) {
                return i;
            }
        }
        return -1;
    }
    // AGENT-GUARD: the grid's selection can outlive its chart for a moment —
    // deleting the selected chart pushes an undo step whose redo re-syncs the
    // host (M104's after-change hook) before the grid hears of the deletion.
    // An index past the list is no selection; without this, charts.at()
    // aborted in sync() (tst_calc_charts_sheet, after merging M104 and M105).
    const int selected = m_host->m_grid != nullptr ? m_host->m_grid->selectedChart() : -1;
    return selected >= 0 && selected < book->charts.size() ? selected : -1;
}

Chart::Model CalcCharts::currentModel() const
{
    const int index = current();
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    // With the live data: the names the Current Selection lists are the cells'.
    return index >= 0 && index < book->charts.size() ? chartModel(book->charts.at(index), *book) : Chart::Model();
}

int CalcCharts::targetSeries() const
{
    const QStringList parts = m_element.split(QLatin1Char(':'));
    if (parts.size() == 2 && (parts.first() == u"series" || parts.first() == u"labels" || parts.first() == u"trend" || parts.first() == u"errbars")) {
        return parts.at(1).toInt();
    }
    return -1;
}

bool CalcCharts::change(const Edit &edit, const QString &undoText)
{
    const int index = current();
    if (index < 0 || m_host->m_syncing) {
        return false;
    }
    SpreadsheetDocument *document = m_host->spreadsheetDocument();
    bool refused = false;
    const auto connection = connect(document, &SpreadsheetDocument::editRefused, this, [&refused] { refused = true; });
    const bool done = document->editChart(index, undoText, edit);
    disconnect(connection);
    if (done) {
        emit formatChanged();
    } else if (!refused) {
        // A protected sheet said why itself; an operation that does not apply
        // (a trendline on a stacked chart — Excel refuses it too) says so here.
        m_host->showStatusMessage(tr("That does not apply to this chart."), 6000);
    }
    return done;
}

void CalcCharts::setSize(int widthPx, int heightPx)
{
    const int index = current();
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    if (index < 0 || index >= book->charts.size() || book->sheetAt(book->charts.at(index).sheet).isChartSheet()) {
        return;
    }
    ChartSpec chart = book->charts.at(index);
    const auto &sheet = book->sheetAt(chart.sheet);
    const auto filtered = sheet.filteredOutRows();
    setDrawingFrame(chart, sheet, drawingFrame(chart, sheet, {}, filtered), filtered);
    if (chart.lockAspect && chart.widthPx > 0 && chart.heightPx > 0) {
        if (widthPx != qRound(chart.widthPx)) heightPx = qRound(chart.heightPx * widthPx / chart.widthPx);
        else if (heightPx != qRound(chart.heightPx)) widthPx = qRound(chart.widthPx * heightPx / chart.heightPx);
    }
    QRectF frame = drawingFrame(chart, sheet, {}, filtered);
    frame.setSize(QSizeF(qBound(60, widthPx, 4000), qBound(40, heightPx, 4000)));
    static_cast<void>(m_host->spreadsheetDocument()->setChartFrame(index, frame));
    m_host->refreshGrid();
}

void CalcCharts::setPlacement(const QVariantMap &options)
{
    if (m_host->spreadsheetDocument()->setChartPlacement(current(), options)) m_host->refreshGrid();
}

void CalcCharts::selectElement(const QString &element)
{
    const QString wanted = element.isEmpty() ? QStringLiteral("chartArea") : element;
    bool known = false;
    for (const QVariant &entry : elements()) {
        known = known || entry.toMap().value(QStringLiteral("id")).toString() == wanted;
    }
    const QString next = known ? wanted : QStringLiteral("chartArea");
    if (next != m_element) {
        m_element = next;
        emit elementChanged();
        m_host->syncFromCursor(); // the Add Chart Element entries follow the series on show
    }
}

// ---- actions -----------------------------------------------------------------------------

void CalcCharts::createActions(Quick::ActionModel *model)
{
    createElementActions(model);
    createGalleryActions(model);
    const auto make = [this, model](const char *actionId, const QString &text, const char *icon, const std::function<void()> &run) {
        ActionEntry *entry = model->add(id(actionId), text, {}, id(icon));
        connect(entry, &ActionEntry::triggered, this, [this, run] {
            if (!m_host->m_syncing) {
                run();
            }
        });
        return entry;
    };
    make(ActionId::kCalcChartSwitchRowColumn, tr("S&witch Row/Column"), "arrow-left-right", [this] { switchRowColumn(); });
    make(ActionId::kCalcChartSelectData, tr("Select &Data…"), "database", [this] { emit selectDataRequested(); });
    make(ActionId::kCalcChartChangeType, tr("Change Chart &Type…"), "chart-column", [this] { emit changeTypeRequested(); });
    make(ActionId::kCalcChartMove, tr("&Move Chart…"), "move", [this] { emit moveRequested(); });
    make(ActionId::kCalcChartFormatSelection, tr("&Format Selection"), "settings-2", [this] { emit formatRequested(m_element); });
    make(ActionId::kCalcChartResetStyle, tr("&Reset to Match Style"), "rotate-ccw", [this] {
        change([](Chart::Doc &doc) {
            // The chart's own style again: the style it carries, applied afresh.
            return doc.applyStyle(doc.model().style >= 1 && doc.model().style <= 14 ? doc.model().style : 2);
        }, tr("Reset chart to match style"));
    });
    make(ActionId::kCalcChartDelete, tr("&Delete Chart"), "trash-2", [this] {
        const int index = current();
        if (index >= 0 && m_host->spreadsheetDocument()->deleteChart(index)) {
            m_host->refreshGrid();
        }
    });
    // "More … Options" open the Format pane on the element in question.
    const auto more = [this, &make](const char *actionId, const QString &text, const QString &prefix) {
        make(actionId, text, "settings-2", [this, prefix] {
            QString target = QStringLiteral("chartArea");
            for (const QVariant &entry : elements()) {
                const QString candidate = entry.toMap().value(QStringLiteral("id")).toString();
                if (candidate == prefix || candidate.startsWith(prefix + QLatin1Char(':'))) {
                    target = candidate;
                    break;
                }
            }
            emit formatRequested(target);
        });
    };
    more(ActionId::kCalcChartMoreAxes, tr("More &Axis Options…"), QStringLiteral("axis"));
    more(ActionId::kCalcChartMoreAxisTitles, tr("More Axis &Title Options…"), QStringLiteral("axisTitle"));
    more(ActionId::kCalcChartMoreTitle, tr("More Title &Options…"), QStringLiteral("title"));
    more(ActionId::kCalcChartMoreDataLabels, tr("More Data Label &Options…"), QStringLiteral("labels"));
    more(ActionId::kCalcChartMoreDataTable, tr("More Data Table &Options…"), QStringLiteral("dataTable"));
    more(ActionId::kCalcChartMoreErrorBars, tr("More Error Bars &Options…"), QStringLiteral("errbars"));
    more(ActionId::kCalcChartMoreGridlines, tr("More Gridline &Options…"), QStringLiteral("grid"));
    more(ActionId::kCalcChartMoreLegend, tr("More Legend &Options…"), QStringLiteral("legend"));
    more(ActionId::kCalcChartMoreTrendline, tr("More Trendline &Options…"), QStringLiteral("trend"));
}

// ---- state ---------------------------------------------------------------------------------------

QVariantList CalcCharts::buildElements(const Chart::Model &model) const
{
    QVariantList out;
    if (model.isEmpty()) {
        return out;
    }
    const auto add = [&out](const QString &elementId, const QString &label) {
        out.append(QVariantMap{{QStringLiteral("id"), elementId}, {QStringLiteral("label"), label}});
    };
    add(QStringLiteral("chartArea"), tr("Chart Area"));
    add(QStringLiteral("plotArea"), tr("Plot Area"));
    if (model.title.present) {
        add(QStringLiteral("title"), tr("Chart Title"));
    }
    if (model.legend.present) {
        add(QStringLiteral("legend"), tr("Legend"));
    }
    if (model.dataTable.present) {
        add(QStringLiteral("dataTable"), tr("Data Table"));
    }
    const struct {
        const char *key;
        Chart::AxisRole role;
    } roles[] = {{"ph", Chart::AxisRole::PrimaryHorizontal}, {"pv", Chart::AxisRole::PrimaryVertical},
                 {"sh", Chart::AxisRole::SecondaryHorizontal}, {"sv", Chart::AxisRole::SecondaryVertical}};
    for (const auto &entry : roles) {
        const Chart::Axis *axis = Chart::axisOfRole(model, entry.role);
        if (axis == nullptr) {
            continue;
        }
        const bool secondary = entry.role == Chart::AxisRole::SecondaryHorizontal || entry.role == Chart::AxisRole::SecondaryVertical;
        const QString name = QStringLiteral("%1 %2 (%3) Axis")
                                 .arg(secondary ? tr("Secondary") : QString(), axis->horizontal() ? tr("Horizontal") : tr("Vertical"),
                                      axis->kind == Chart::Axis::Kind::Value ? tr("Value") : tr("Category"))
                                 .trimmed();
        const QString key = QString::fromLatin1(entry.key);
        if (!axis->deleted) {
            add(QStringLiteral("axis:") + key, name);
        }
        if (axis->title.present) {
            add(QStringLiteral("axisTitle:") + key, name + QLatin1Char(' ') + tr("Title"));
        }
        if (axis->majorGridlines) {
            add(QStringLiteral("grid:%1:major").arg(key), tr("%1 Major Gridlines").arg(name));
        }
        if (axis->minorGridlines) {
            add(QStringLiteral("grid:%1:minor").arg(key), tr("%1 Minor Gridlines").arg(name));
        }
    }
    for (int i = 0; i < model.series.size(); ++i) {
        const Chart::Series &series = model.series.at(i);
        const QString name = series.name.isEmpty() ? tr("Series %1").arg(i + 1) : series.name;
        add(QStringLiteral("series:%1").arg(i), tr("Series “%1”").arg(name));
        // Native visibility hides annotations without removing their stored
        // formatting. Keep the editor available so Show can reverse Hide.
        if (series.labels.anyShown() || (series.labels.present && Chart::isModern(model.plots.value(series.plot).kind))) {
            add(QStringLiteral("labels:%1").arg(i), tr("Series “%1” Data Labels").arg(name));
        }
        if (!series.trendlines.isEmpty()) {
            add(QStringLiteral("trend:%1").arg(i), tr("Series “%1” Trendline").arg(name));
        }
        if (!series.errorBars.isEmpty()) {
            add(QStringLiteral("errbars:%1").arg(i), tr("Series “%1” Error Bars").arg(name));
        }
    }
    return out;
}

bool CalcCharts::sync(Quick::ActionModel *model)
{
    const int index = current();
    QStringList ids{id(ActionId::kCalcChartSwitchRowColumn), id(ActionId::kCalcChartSelectData), id(ActionId::kCalcChartChangeType),
                    id(ActionId::kCalcChartMove), id(ActionId::kCalcChartFormatSelection), id(ActionId::kCalcChartResetStyle),
                    id(ActionId::kCalcChartDelete)};
    for (const auto &more : {ActionId::kCalcChartMoreAxes, ActionId::kCalcChartMoreAxisTitles, ActionId::kCalcChartMoreTitle,
                             ActionId::kCalcChartMoreDataLabels, ActionId::kCalcChartMoreDataTable, ActionId::kCalcChartMoreErrorBars,
                             ActionId::kCalcChartMoreGridlines, ActionId::kCalcChartMoreLegend, ActionId::kCalcChartMoreTrendline}) {
        ids.append(id(more));
    }
    for (int n = 1; n <= 11; ++n) {
        ids.append(QStringLiteral("calcChartLayout_%1").arg(n));
    }
    for (const Chart::ColorPalette &palette : Chart::colorPalettes({})) {
        ids.append(QStringLiteral("calcChartColors_%1").arg(palette.id));
    }
    for (int n = 1; n <= 14; ++n) {
        ids.append(QStringLiteral("calcChartStyle_%1").arg(n));
    }
    const bool on = index >= 0;
    model->setEnabled(ids, on);
    // A chart sheet's chart cannot be deleted (the sheet is); Move Chart is its way back.
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    const bool onChartSheet = on && book->sheetAt(book->charts.at(index).sheet).isChartSheet();
    const bool pivot = on && !book->charts.at(index).pivotSource.isEmpty();
    model->setEnabled(id(ActionId::kCalcChartSwitchRowColumn), on && !pivot);
    model->setEnabled(id(ActionId::kCalcChartSelectData), on && !pivot);
    model->setEnabled(id(ActionId::kCalcChartDelete), on && !onChartSheet);
    // Every element command is off without a chart.
    const Chart::Model chart = on ? currentModel() : Chart::Model();
    const QVariantList list = buildElements(chart);
    QVariantMap geometry;
    if (on) {
        const ChartSpec &spec = book->charts.at(index);
        const auto &sheet = book->sheetAt(spec.sheet);
        const auto frame = drawingFrame(spec, sheet, {}, sheet.filteredOutRows());
        geometry = {{QStringLiteral("widthPx"), frame.width()}, {QStringLiteral("heightPx"), frame.height()},
                    {QStringLiteral("placement"), int(spec.placement)}, {QStringLiteral("locked"), spec.locked},
                    {QStringLiteral("printable"), spec.printable}, {QStringLiteral("lockAspect"), spec.lockAspect},
                    {QStringLiteral("chartSheet"), sheet.isChartSheet()}};
    }
    if (geometry != m_geometry) {
        m_geometry = geometry;
        emit geometryChanged();
    }
    if (index != m_current || list != m_elements) {
        m_current = index;
        m_elements = list;
        // The element on show may be gone (its trendline removed, another chart).
        bool known = false;
        for (const QVariant &entry : m_elements) {
            known = known || entry.toMap().value(QStringLiteral("id")).toString() == m_element;
        }
        if (!known && m_element != u"chartArea") {
            m_element = QStringLiteral("chartArea");
            emit elementChanged();
        }
        emit currentChanged();
    }
    syncElements(model, chart);
    // Undo/redo and workbook edits also change formatting without changing
    // the element inventory. The pane must reread those restored values.
    if (on) emit formatChanged();
    return on;
}

void CalcCharts::syncElements(Quick::ActionModel *model, const Chart::Model &chart)
{
    const bool have = !chart.isEmpty();
    const auto setOne = [model](const char *actionId, bool enabled, bool checked) {
        model->setEnabled(id(actionId), enabled);
        model->setChecked(id(actionId), enabled && checked);
    };
    for (const RoleId &axis : kAxes) {
        const Chart::Axis *a = have ? Chart::axisOfRole(chart, axis.role) : nullptr;
        setOne(axis.id, a != nullptr, a != nullptr && !a->deleted);
    }
    for (const RoleId &axis : kAxisTitles) {
        const Chart::Axis *a = have ? Chart::axisOfRole(chart, axis.role) : nullptr;
        setOne(axis.id, a != nullptr && !a->deleted, a != nullptr && a->title.present);
    }
    const bool overlay = have && chart.title.present && chart.title.overlay;
    setOne(ActionId::kCalcChartTitleNone, have, have && !chart.title.present);
    setOne(ActionId::kCalcChartTitleAbove, have, have && chart.title.present && !overlay);
    setOne(ActionId::kCalcChartTitleOverlay, have, overlay);
    setOne(ActionId::kCalcChartTableNone, have, have && !chart.dataTable.present);
    setOne(ActionId::kCalcChartTableKeys, have, have && chart.dataTable.present && chart.dataTable.legendKeys);
    setOne(ActionId::kCalcChartTableNoKeys, have, have && chart.dataTable.present && !chart.dataTable.legendKeys);
    for (const GridId &grid : kGrids) {
        const Chart::Axis *a = have ? Chart::axisOfRole(chart, grid.role) : nullptr;
        setOne(grid.id, a != nullptr && !a->deleted, a != nullptr && (grid.major ? a->majorGridlines : a->minorGridlines));
    }
    for (const LegendId &legend : kLegends) {
        const bool checked = have && (legend.mode == Chart::LegendMode::None ? !chart.legend.present
                                                                             : chart.legend.present && chart.legend.position == QLatin1String(legend.position));
        setOne(legend.id, have, checked);
    }
    // The plots decide what lines, bars, labels, trendlines and error bars exist.
    bool drop = false, highLow = false, serLines = false, upDown = false;
    bool lineKind = false, stockKind = false, stackedBar = false;
    for (const Chart::Plot &plot : chart.plots) {
        drop = drop || plot.dropLines;
        highLow = highLow || plot.hiLowLines;
        serLines = serLines || plot.serLines;
        upDown = upDown || plot.upDownBars;
        lineKind = lineKind || plot.kind == Chart::PlotKind::Line;
        stockKind = stockKind || plot.kind == Chart::PlotKind::Stock;
        stackedBar = stackedBar || (plot.kind == Chart::PlotKind::Bar && plot.stacked());
    }
    setOne(ActionId::kCalcChartLinesNone, have && (drop || highLow || serLines), false);
    setOne(ActionId::kCalcChartDropLines, have && (lineKind || (!chart.plots.isEmpty() && chart.plots.first().kind == Chart::PlotKind::Area)), drop);
    setOne(ActionId::kCalcChartHighLowLines, have && (lineKind || stockKind), highLow);
    setOne(ActionId::kCalcChartSeriesLines, have && stackedBar, serLines);
    setOne(ActionId::kCalcChartUpDownNone, have && (lineKind || stockKind), !upDown);
    setOne(ActionId::kCalcChartUpDownBars, have && (lineKind || stockKind), upDown);
    model->setEnabled(id(ActionId::kCalcChartLinesNone), have);
    // The series on show: the Current Selection's, else the first.
    const int target = targetSeries();
    const Chart::Series *series = have && !chart.series.isEmpty() ? &chart.series.at(target >= 0 && target < chart.series.size() ? target : 0) : nullptr;
    const Chart::Plot *plot = series != nullptr && series->plot < chart.plots.size() ? &chart.plots.at(series->plot) : nullptr;
    const QStringList positions = plot != nullptr ? Chart::allowedLabelPositions(*plot) : QStringList();
    for (const LabelId &label : kLabels) {
        const QString position = QString::fromLatin1(label.position);
        const bool none = position.isEmpty();
        const bool shown = series != nullptr && series->labels.anyShown();
        setOne(label.id, plot != nullptr && (none || positions.contains(position)),
               plot != nullptr && (none ? !shown : shown && series->labels.format.position == position));
    }
    const bool trends = plot != nullptr && Chart::allowsTrendlines(*plot);
    const Chart::Trendline *line = series != nullptr && !series->trendlines.isEmpty() ? &series->trendlines.first() : nullptr;
    setOne(ActionId::kCalcChartTrendNone, trends, line == nullptr);
    setOne(ActionId::kCalcChartTrendLinear, trends, line != nullptr && line->type == u"linear" && line->forward == 0);
    setOne(ActionId::kCalcChartTrendExponential, trends, line != nullptr && line->type == u"exp");
    setOne(ActionId::kCalcChartTrendForecast, trends, line != nullptr && line->type == u"linear" && line->forward > 0);
    setOne(ActionId::kCalcChartTrendMovingAverage, trends, line != nullptr && line->type == u"movingAvg");
    const bool errors = plot != nullptr && Chart::allowsErrorBars(*plot);
    const Chart::ErrorBars *bars = series != nullptr && !series->errorBars.isEmpty() ? &series->errorBars.first() : nullptr;
    setOne(ActionId::kCalcChartErrorNone, errors, bars == nullptr);
    setOne(ActionId::kCalcChartErrorStdErr, errors, bars != nullptr && bars->valueType == u"stdErr");
    setOne(ActionId::kCalcChartErrorPercentage, errors, bars != nullptr && bars->valueType == u"percentage");
    setOne(ActionId::kCalcChartErrorStdDev, errors, bars != nullptr && bars->valueType == u"stdDev");
}

} // namespace QindaOffice::Apps::QindaCalc
