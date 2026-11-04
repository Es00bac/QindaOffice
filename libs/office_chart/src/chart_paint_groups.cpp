// SPDX-License-Identifier: GPL-3.0-or-later
// Axis groups of the painter (chart_paint_internal.h; M105, D-122): which
// plots share which pair of axes, the data ranges they span and the scales
// fitted to them (Excel's automatic bounds and step unless the axis fixes
// them), and the mapping of data to the plot area.

#include "chart_paint_internal.h"

#include <algorithm>
#include <cmath>

namespace QindaOffice::Chart::Paint {

double valueAt(const Series &series, int i)
{
    return i >= 0 && i < series.values.size() ? series.values.at(i) : kNaN;
}

int categoryCountOf(const Model &model, int plot)
{
    int count = 0;
    for (const Series &series : model.series) {
        if (series.plot == plot) {
            count = qMax(count, series.pointCount());
        }
    }
    return count;
}

QString categoryLabel(const Env &env, int plot, int i, const Axis *axis)
{
    for (const Series &series : env.m->series) {
        if (series.plot != plot) {
            continue;
        }
        const double number = i < series.categoryNumbers.size() ? series.categoryNumbers.at(i) : kNaN;
        if (std::isfinite(number)) {
            QString code = QStringLiteral("General");
            if (axis != nullptr && axis->numFmt.present && !axis->numFmt.sourceLinked && !axis->numFmt.code.isEmpty()) {
                code = axis->numFmt.code;
            } else if (!series.categoryFormat.isEmpty()) {
                code = series.categoryFormat;
            }
            return env.format(number, code);
        }
        if (i < series.categories.size() && !series.categories.at(i).isEmpty()) {
            return series.categories.at(i);
        }
    }
    return QString::number(i + 1);
}

double Group::xFraction(double position) const
{
    double f;
    if (xNumeric) {
        return xScale.fraction(position);
    }
    const int n = qMax(1, categories);
    f = between ? (position + 0.5) / n : (n > 1 ? position / (n - 1.0) : 0.5);
    return x != nullptr && x->reversed ? 1.0 - f : f;
}

QPointF Group::map(const QRectF &plot, double xPosition, double yValue) const
{
    const double fx = xFraction(xPosition);
    const double fy = yScale.fraction(yValue);
    return swap ? QPointF(plot.left() + fy * plot.width(), plot.bottom() - fx * plot.height())
                : QPointF(plot.left() + fx * plot.width(), plot.bottom() - fy * plot.height());
}

namespace {

const Axis &fallbackAxis(bool value)
{
    static const Axis category = [] {
        Axis a;
        a.kind = Axis::Kind::Category;
        a.position = QStringLiteral("b");
        return a;
    }();
    static const Axis values = [] {
        Axis a;
        a.kind = Axis::Kind::Value;
        a.position = QStringLiteral("l");
        a.majorGridlines = true;
        return a;
    }();
    return value ? values : category;
}

// The y range plot `p` spans (cumulative for stacks, 0..1 for percent).
void spanOf(const Model &m, int p, double *lo, double *hi, double *xlo, double *xhi)
{
    const Plot &plot = m.plots.at(p);
    const QList<int> members = m.seriesOfPlot(p);
    const bool xy = plot.kind == PlotKind::Scatter || plot.kind == PlotKind::Bubble;
    const auto include = [](double v, double *a, double *b) {
        if (std::isfinite(v)) {
            *a = qMin(*a, v);
            *b = qMax(*b, v);
        }
    };
    if (plot.percent()) {
        *lo = qMin(*lo, 0.0);
        *hi = qMax(*hi, 1.0);
        return;
    }
    if (plot.stacked() && !xy) {
        int count = 0;
        for (const int s : members) {
            count = qMax(count, m.series.at(s).pointCount());
        }
        for (int i = 0; i < count; ++i) {
            double up = 0;
            double down = 0;
            for (const int s : members) {
                const double v = valueAt(m.series.at(s), i);
                if (std::isfinite(v)) {
                    (v >= 0 ? up : down) += v;
                }
            }
            include(up, lo, hi);
            include(down, lo, hi);
        }
        return;
    }
    for (const int s : members) {
        const Series &series = m.series.at(s);
        for (const double v : series.values) {
            include(v, lo, hi);
        }
        // Error bars may reach past the data; the axis leaves them room.
        for (const ErrorBars &bars : series.errorBars) {
            if (bars.direction == u"x" && xy) {
                continue;
            }
            double reach = bars.valueType == u"fixedVal" ? bars.value : 0;
            if (bars.valueType == u"cust") {
                for (const QList<double> *list : {&bars.plus, &bars.minus}) {
                    for (const double v : *list) {
                        reach = qMax(reach, std::isfinite(v) ? v : 0.0);
                    }
                }
            }
            if (reach > 0) {
                for (const double v : series.values) {
                    if (std::isfinite(v)) {
                        include(v + reach, lo, hi);
                        include(v - reach, lo, hi);
                    }
                }
            }
        }
        if (xy) {
            for (const double v : series.xValues) {
                include(v, xlo, xhi);
            }
            if (series.xValues.isEmpty()) {
                include(1, xlo, xhi);
                include(series.values.size(), xlo, xhi);
            }
        }
    }
}

} // namespace

QList<Group> buildGroups(const Env &env, const QSizeF &plotSize)
{
    const Model &m = *env.m;
    QList<Group> groups;
    QList<QPair<int, int>> keys;
    for (int p = 0; p < m.plots.size(); ++p) {
        const Plot &plot = m.plots.at(p);
        if (!plot.hasAxes() || plot.kind == PlotKind::Radar || plot.kind == PlotKind::Surface) {
            continue;
        }
        const Axis *a0 = m.axis(plot.axisIds.value(0, -1));
        const Axis *a1 = m.axis(plot.axisIds.value(1, -1));
        const QPair<int, int> key{plot.axisIds.value(0, -1), plot.axisIds.value(1, -1)};
        int found = keys.indexOf(key);
        if (found < 0) {
            Group g;
            const bool xy = plot.kind == PlotKind::Scatter || plot.kind == PlotKind::Bubble;
            if (a0 != nullptr && a1 != nullptr) {
                const bool firstIsX = xy ? a0->horizontal() || !a1->horizontal() : a0->kind != Axis::Kind::Value;
                g.x = firstIsX ? a0 : a1;
                g.y = firstIsX ? a1 : a0;
            } else {
                g.x = a0 != nullptr ? a0 : &fallbackAxis(xy);
                g.y = a1 != nullptr ? a1 : &fallbackAxis(true);
            }
            g.xNumeric = xy;
            g.swap = !xy && !g.x->horizontal() && g.x->kind != Axis::Kind::Value;
            g.secondary = !groups.isEmpty();
            g.between = g.y->crossBetween != u"midCat";
            keys.append(key);
            groups.append(g);
            found = int(groups.size()) - 1;
        }
        groups[found].plots.append(p);
    }
    for (Group &g : groups) {
        double lo = std::numeric_limits<double>::infinity();
        double hi = -std::numeric_limits<double>::infinity();
        double xlo = lo;
        double xhi = hi;
        bool zeroBased = false;
        bool bubbles = false;
        for (const int p : g.plots) {
            spanOf(m, p, &lo, &hi, &xlo, &xhi);
            const PlotKind kind = m.plots.at(p).kind;
            zeroBased = zeroBased || kind == PlotKind::Bar || kind == PlotKind::Area || m.plots.at(p).percent();
            bubbles = bubbles || kind == PlotKind::Bubble;
            if (!g.xNumeric) {
                g.categories = qMax(g.categories, categoryCountOf(m, p));
            }
        }
        if (!std::isfinite(lo)) {
            lo = 0;
            hi = 1;
        }
        if (bubbles) {
            const double padY = (hi - lo) * 0.1 + (hi == lo ? 1 : 0);
            lo -= padY;
            hi += padY;
            const double padX = (xhi - xlo) * 0.1 + (xhi == xlo ? 1 : 0);
            xlo -= padX;
            xhi += padX;
        }
        const qreal yLength = g.swap ? plotSize.width() : plotSize.height();
        // A percent-stacked axis is 0..100 %, not an automatic 0..120 %.
        Axis effective = *g.y;
        bool percent = false;
        for (const int p : g.plots) {
            percent = percent || m.plots.at(p).percent();
        }
        if (percent) {
            effective.min = effective.min ? effective.min : std::optional<double>(lo < 0 ? -1.0 : 0.0);
            effective.max = effective.max ? effective.max : std::optional<double>(1.0);
            if (!effective.majorUnit) {
                effective.majorUnit = yLength > 200 ? 0.1 : 0.2;
            }
        }
        g.yScale = makeScale(lo, hi, effective, yLength, zeroBased);
        if (g.xNumeric) {
            if (!std::isfinite(xlo)) {
                xlo = 0;
                xhi = 1;
            }
            g.xScale = makeScale(xlo, xhi, *g.x, plotSize.width(), false);
        }
    }
    return groups;
}

} // namespace QindaOffice::Chart::Paint
