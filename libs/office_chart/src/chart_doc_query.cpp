// SPDX-License-Identifier: GPL-3.0-or-later
// What a chart allows, and where its axes are (chart_doc.h; M105, D-122): the
// label positions, trendlines and error bars each kind of plot may carry —
// Excel repairs a file that has an invalid one, so the edit operations refuse
// them — and the axis a role names in a read model. The app's menus read the
// same rules to enable and disable their entries.

#include "chart_doc_internal.h"

namespace QindaOffice::Chart {

namespace DocImpl {

QStringList labelPositions(const Plot &plot)
{
    switch (plot.kind) {
    case PlotKind::Histogram:
    case PlotKind::Pareto:
    case PlotKind::Waterfall:
    case PlotKind::Bar:
        return plot.stacked() ? QStringList{QStringLiteral("ctr"), QStringLiteral("inEnd"), QStringLiteral("inBase")}
                              : QStringList{QStringLiteral("ctr"), QStringLiteral("inEnd"), QStringLiteral("inBase"), QStringLiteral("outEnd")};
    case PlotKind::Line:
    case PlotKind::Scatter:
    case PlotKind::Bubble:
        return {QStringLiteral("ctr"), QStringLiteral("l"), QStringLiteral("r"), QStringLiteral("t"), QStringLiteral("b")};
    case PlotKind::Pie:
    case PlotKind::OfPie:
        return {QStringLiteral("ctr"), QStringLiteral("inEnd"), QStringLiteral("outEnd"), QStringLiteral("bestFit")};
    default:
        return {}; // area, doughnut, radar, stock, surface: no position
    }
}

bool trendlineAllowed(const Plot &plot)
{
    switch (plot.kind) {
    case PlotKind::Bar:
    case PlotKind::Line:
    case PlotKind::Area:
        return !plot.stacked() && !plot.threeD;
    case PlotKind::Scatter:
    case PlotKind::Bubble:
        return true;
    default:
        return false;
    }
}

bool errorBarsAllowed(const Plot &plot)
{
    switch (plot.kind) {
    case PlotKind::Bar:
    case PlotKind::Line:
    case PlotKind::Area:
        return !plot.percent() && !plot.threeD;
    case PlotKind::Scatter:
    case PlotKind::Bubble:
        return true;
    default:
        return false;
    }
}

} // namespace DocImpl

QStringList allowedLabelPositions(const Plot &plot)
{
    return DocImpl::labelPositions(plot);
}

bool allowsTrendlines(const Plot &plot)
{
    return DocImpl::trendlineAllowed(plot);
}

bool allowsErrorBars(const Plot &plot)
{
    return DocImpl::errorBarsAllowed(plot);
}

const Axis *axisOfRole(const Model &model, AxisRole role)
{
    if (!model.plots.isEmpty() && isModern(model.plots.first().kind) && role == AxisRole::SecondaryVertical) {
        for (const auto &axis : model.axes) if (axis.position == u"r") return &axis;
    }
    if (role == AxisRole::Depth) {
        for (const Axis &a : model.axes) {
            if (a.kind == Axis::Kind::Series) {
                return &a;
            }
        }
        return nullptr;
    }
    // The axis pairs, in the order their plots first name them (as Doc does).
    QList<QList<int>> pairs;
    for (const Plot &plot : model.plots) {
        if (plot.axisIds.size() >= 2 && !pairs.contains(plot.axisIds.mid(0, 2))) {
            pairs.append(plot.axisIds.mid(0, 2));
        }
    }
    const bool secondary = role == AxisRole::SecondaryHorizontal || role == AxisRole::SecondaryVertical;
    const int pair = secondary ? 1 : 0;
    if (pair >= pairs.size()) {
        return nullptr;
    }
    const bool horizontal = role == AxisRole::PrimaryHorizontal || role == AxisRole::SecondaryHorizontal;
    for (const int id : pairs.at(pair)) {
        if (const Axis *a = model.axis(id); a != nullptr && a->horizontal() == horizontal) {
            return a;
        }
    }
    return nullptr;
}

} // namespace QindaOffice::Chart
