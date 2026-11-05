// SPDX-License-Identifier: GPL-3.0-or-later
// The legend of the painter (chart_paint_internal.h; M105, D-122): one entry
// per series — or per category where the chart colours by point — and per
// trendline, laid out beside or above the plot with keys that match what the
// series draws (a box, a line with its marker).

#include "chart_paint_internal.h"

#include "chart_stats.h"
#include "chart_modern_stats.h"
#include <QCoreApplication>

#include <QFontMetricsF>

#include <algorithm>
#include <cmath>

namespace QindaOffice::Chart::Paint {

QList<LegendEntry> legendEntries(const Env &env)
{
    const Model &m = *env.m;
    QList<LegendEntry> entries;
    if (m.plots.isEmpty()) {
        return entries;
    }
    const Plot &first = m.plots.first();
    if ((first.kind == PlotKind::Treemap || first.kind == PlotKind::Sunburst) && !m.series.isEmpty()) {
        const auto nodes = Modern::hierarchy(m.series.first());
        if (nodes.isEmpty()) return entries;
        for (int i = 0; i < nodes[0].children.size(); ++i) {
            LegendEntry e; e.text = nodes[nodes[0].children[i]].label;
            e.look.fill = automaticSeriesColor(m, i); e.look.line = e.look.fill; entries.append(e);
        }
        return entries;
    }
    if (first.kind == PlotKind::Waterfall) {
        const QStringList labels{QCoreApplication::translate("Chart", "Increase"), QCoreApplication::translate("Chart", "Decrease"), QCoreApplication::translate("Chart", "Total")};
        for (int i = 0; i < labels.size(); ++i) { LegendEntry e; e.text = labels[i]; e.look.fill = automaticSeriesColor(m, i); e.look.line = e.look.fill; entries.append(e); }
        return entries;
    }
    const bool byPoint = first.kind == PlotKind::Pie || first.kind == PlotKind::Doughnut || first.kind == PlotKind::OfPie || first.kind == PlotKind::Funnel
        || (first.varyColors && m.series.size() == 1 && first.kind != PlotKind::Line && first.kind != PlotKind::Scatter);
    if (first.kind == PlotKind::Surface) {
        // One entry per band of the value scale, lowest first.
        double lo = 0;
        double hi = 0;
        for (const Series &series : m.series) {
            for (const double v : series.values) {
                if (std::isfinite(v)) {
                    lo = qMin(lo, v);
                    hi = qMax(hi, v);
                }
            }
        }
        const Axis *axis = m.valueAxisOf(0);
        Axis fallback;
        const Scale scale = makeScale(lo, hi, axis != nullptr ? *axis : fallback, 200, false);
        const QList<double> ticks = scale.majorTicks();
        for (int i = 0; i + 1 < ticks.size(); ++i) {
            LegendEntry e;
            e.text = QStringLiteral("%1-%2").arg(env.format(ticks.at(i), QString()), env.format(ticks.at(i + 1), QString()));
            e.look.fill = i < first.bandColors.size() && first.bandColors.at(i).isValid() ? first.bandColors.at(i) : automaticSeriesColor(m, i);
            e.look.line = e.look.fill;
            entries.append(e);
        }
        return entries;
    }
    if (byPoint && !m.series.isEmpty()) {
        const Series &series = m.series.first();
        for (int i = 0; i < series.pointCount(); ++i) {
            LegendEntry e;
            e.text = categoryLabel(env, series.plot, i, m.categoryAxisOf(series.plot));
            e.look.fill = pointColor(env, 0, i);
            e.look.line = e.look.fill;
            entries.append(e);
        }
        return entries;
    }
    for (int s = 0; s < m.series.size(); ++s) {
        const Series &series = m.series.at(s);
        const Plot &plot = m.plots.value(series.plot);
        LegendEntry e;
        e.series = s;
        e.text = series.name.isEmpty() ? QStringLiteral("Series%1").arg(s + 1) : series.name;
        e.look = lookOf(env, s);
        const bool lineLike = plot.kind == PlotKind::Line || plot.kind == PlotKind::Scatter || plot.kind == PlotKind::Radar
            || plot.kind == PlotKind::Stock;
        if (lineLike && !(plot.kind == PlotKind::Radar && plot.radarStyle == u"filled")) {
            const bool marker = series.marker.present ? series.marker.symbol != u"none"
                                                      : (plot.kind == PlotKind::Scatter ? plot.scatterStyle != u"line" && plot.scatterStyle != u"smooth" : plot.lineMarkers);
            e.kind = marker ? 1 : 2;
            e.marker = series.marker;
            if (!e.look.stroked && !marker) {
                e.kind = 0;
            }
        }
        entries.append(e);
    }
    // Trendlines follow the series, as in Excel.
    for (int s = 0; s < m.series.size(); ++s) {
        for (const Trendline &line : m.series.at(s).trendlines) {
            LegendEntry e;
            e.series = s;
            e.text = trendlineName(line, m.series.at(s).name.isEmpty() ? QStringLiteral("Series%1").arg(s + 1) : m.series.at(s).name);
            e.look = lookOf(env, s);
            e.look.line = line.line.line.kind == Stroke::Kind::Solid && line.line.line.color.isValid() ? line.line.line.color : seriesColor(m, s);
            e.look.dash = line.line.present && line.line.line.dash != Qt::SolidLine ? line.line.line.dash : Qt::DotLine;
            e.kind = 2;
            entries.append(e);
        }
    }
    // c:legendEntry/c:delete removes entries by their position.
    QList<LegendEntry> kept;
    for (int i = 0; i < entries.size(); ++i) {
        if (!m.legend.deletedEntries.contains(i)) {
            kept.append(entries.at(i));
        }
    }
    return kept;
}

namespace {

constexpr qreal kKeyWidth = 16;   // points: the key of a line series
constexpr qreal kBoxSide = 7;

qreal keyWidth(const Env &env, const LegendEntry &e)
{
    return env.pt(e.kind == 0 ? kBoxSide + 5 : kKeyWidth + 4);
}

} // namespace

QSizeF legendSize(const Env &env, const QList<LegendEntry> &entries, bool vertical, qreal maxExtent)
{
    const QFont font = env.font(env.m->legend.text, 10);
    const QFontMetricsF fm(font);
    const qreal row = fm.lineSpacing() + env.pt(3);
    if (vertical) {
        qreal width = 0;
        qreal height = 0;
        for (const LegendEntry &e : entries) {
            width = qMax(width, keyWidth(env, e) + fm.horizontalAdvance(e.text));
            height += row;
        }
        return {width + env.pt(8), qMin(height + env.pt(4), maxExtent)};
    }
    // Horizontal: rows that wrap at maxExtent.
    qreal x = 0;
    qreal widest = 0;
    int rows = 1;
    for (const LegendEntry &e : entries) {
        const qreal w = keyWidth(env, e) + fm.horizontalAdvance(e.text) + env.pt(10);
        if (x > 0 && x + w > maxExtent) {
            widest = qMax(widest, x);
            x = 0;
            ++rows;
        }
        x += w;
    }
    widest = qMax(widest, x);
    return {widest + env.pt(8), rows * row + env.pt(2)};
}

void paintLegend(const Env &env, const QRectF &box, const QList<LegendEntry> &entries, bool vertical)
{
    const Legend &legend = env.m->legend;
    const QFont font = env.font(legend.text, 10);
    const QFontMetricsF fm(font);
    const QColor ink = env.textColor(legend.text);
    const qreal row = fm.lineSpacing() + env.pt(3);
    env.p->save();
    env.p->setClipRect(box.adjusted(-1, -1, 1, 1), Qt::IntersectClip);
    if (legend.shape.present) {
        drawShape(env, box, legend.shape, Qt::transparent, Qt::transparent, 0.75);
    }
    qreal x = box.left() + env.pt(4);
    qreal y = box.top() + env.pt(2);
    for (const LegendEntry &e : entries) {
        const qreal textWidth = fm.horizontalAdvance(e.text);
        const qreal w = keyWidth(env, e) + textWidth + env.pt(10);
        if (!vertical && x > box.left() + env.pt(4) && x + w - env.pt(10) > box.right()) {
            x = box.left() + env.pt(4);
            y += row;
        }
        const QPointF mid(x, y + row / 2);
        if (e.kind == 0) {
            const qreal side = env.pt(kBoxSide);
            const QRectF key(mid.x(), mid.y() - side / 2, side, side);
            env.p->fillRect(key, e.look.fill);
            if (e.look.stroked && e.look.line.isValid() && e.look.line != e.look.fill) {
                env.p->setPen(QPen(e.look.line, env.pt(0.75)));
                env.p->setBrush(Qt::NoBrush);
                env.p->drawRect(key);
            }
        } else {
            QPen pen(e.look.line, qMax<qreal>(env.pt(1.5), env.pt(qMin(e.look.lineWidth, 3.0))));
            pen.setStyle(e.look.dash);
            env.p->setPen(pen);
            env.p->drawLine(QPointF(mid.x(), mid.y()), QPointF(mid.x() + env.pt(kKeyWidth), mid.y()));
            if (e.kind == 1) {
                paintMarker(env, QPointF(mid.x() + env.pt(kKeyWidth) / 2, mid.y()), e.marker, e.look.line, e.look.line, qMax(0, e.series), e.marker.size > 0 ? qMin(e.marker.size, 7) : 5);
            }
        }
        drawText(env, QRectF(x + keyWidth(env, e), y, textWidth + env.pt(4), row), e.text, font, ink, Qt::AlignLeft | Qt::AlignVCenter);
        if (vertical) {
            y += row;
        } else {
            x += w;
        }
    }
    env.p->restore();
}

} // namespace QindaOffice::Chart::Paint
