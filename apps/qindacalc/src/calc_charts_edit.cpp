// SPDX-License-Identifier: GPL-3.0-or-later
// Charts in QindaCalc (calc_charts.h, M105, D-122): the Add Chart Element
// commands that carry a choice — data labels, trendlines, error bars — and
// Switch Row/Column.

#include "calc_charts.h"

#include "calc_host.h"
#include "spreadsheet_document.h"

namespace QindaOffice::Apps::QindaCalc {

namespace Chart = QindaOffice::Chart;

void CalcCharts::addLabels(const QString &position)
{
    const int series = targetSeries();
    if (position.isEmpty()) {
        change([series](Chart::Doc &doc) { return doc.setDataLabels(series, std::nullopt); }, tr("Data labels"));
        return;
    }
    change([series, position](Chart::Doc &doc) {
        // A position keeps what the labels already show; none yet: the value.
        Chart::DataLabelOptions options;
        const Chart::Model model = doc.model();
        const bool hierarchy = !model.plots.isEmpty() && (model.plots.first().kind == Chart::PlotKind::Treemap || model.plots.first().kind == Chart::PlotKind::Sunburst);
        options.category = hierarchy; options.value = !hierarchy;
        for (const Chart::Series &s : model.series) {
            if ((series < 0 || &s == &model.series.at(qMin(series, int(model.series.size()) - 1))) && s.labels.anyShown()) {
                options.value = s.labels.format.showValue;
                options.category = s.labels.format.showCategory;
                options.series = s.labels.format.showSeries;
                options.percent = s.labels.format.showPercent;
                options.bubbleSize = s.labels.format.showBubbleSize;
                options.legendKey = s.labels.format.showLegendKey;
                options.separator = s.labels.format.separator;
                options.numberFormat = s.labels.format.numFmt.code;
                options.leaderLines = s.labels.leaderLines;
                break;
            }
        }
        options.position = position;
        return doc.setDataLabels(series, options);
    }, tr("Data labels"));
}

void CalcCharts::addTrendline(const QString &type)
{
    const int series = targetSeries();
    change([series, type](Chart::Doc &doc) {
        const int count = int(doc.model().series.size());
        bool any = false;
        for (int i = 0; i < count; ++i) {
            if (series >= 0 && i != series) {
                continue;
            }
            if (type.isEmpty()) {
                any = doc.setTrendline(i, std::nullopt) || any;
                continue;
            }
            Chart::Trendline line;
            line.type = type == u"forecast" ? QStringLiteral("linear") : type;
            line.forward = type == u"forecast" ? 2 : 0;
            line.period = 2;
            any = doc.setTrendline(i, line) || any;
        }
        return any;
    }, tr("Trendline"));
}

void CalcCharts::addErrorBars(const QString &valueType)
{
    const int series = targetSeries();
    change([series, valueType](Chart::Doc &doc) {
        if (valueType.isEmpty()) {
            return doc.setErrorBars(series, std::nullopt);
        }
        Chart::ErrorBarOptions options;
        options.valueType = valueType;
        options.value = valueType == u"percentage" ? 5 : 1;
        return doc.setErrorBars(series, options);
    }, tr("Error bars"));
}

void CalcCharts::switchRowColumn()
{
    const bool done = change([](Chart::Doc &doc) {
        const Chart::Model model = doc.model();
        const bool xy = !model.plots.isEmpty()
            && (model.plots.first().kind == Chart::PlotKind::Scatter || model.plots.first().kind == Chart::PlotKind::Bubble);
        const QList<Chart::SeriesRef> switched = Chart::switchedRefs(Chart::seriesRefs(*doc.tree()), xy);
        return !switched.isEmpty() && doc.setSeries(switched);
    }, tr("Switch row/column"));
    if (!done) {
        m_host->showStatusMessage(tr("This chart's data cannot be switched: its series are not one block of cells."), 8000);
    }
}

} // namespace QindaOffice::Apps::QindaCalc
