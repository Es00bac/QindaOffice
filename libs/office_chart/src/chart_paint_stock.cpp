// SPDX-License-Identifier: GPL-3.0-or-later
// Scatter, bubble and stock plots of the painter (chart_paint_internal.h;
// M105, D-122): markers and straight or smoothed lines over numeric x,
// bubbles sized by area or width, and open-high-low-close stock charts with
// up/down bars or ticks and high-low lines.

#include "chart_paint_internal.h"

#include <cmath>

namespace QindaOffice::Chart::Paint {

namespace {

// The x of point `i` of a scatter-like series (its position, 1-based, when
// the series has no x values).
double xOf(const Series &series, int i)
{
    return i < series.xValues.size() ? series.xValues.at(i) : double(i + 1);
}

QPainterPath smooth(const QList<QPointF> &pts)
{
    QPainterPath path;
    if (pts.isEmpty()) {
        return path;
    }
    path.moveTo(pts.first());
    for (qsizetype i = 0; i + 1 < pts.size(); ++i) {
        const QPointF p0 = i > 0 ? pts.at(i - 1) : pts.at(i);
        const QPointF p1 = pts.at(i);
        const QPointF p2 = pts.at(i + 1);
        const QPointF p3 = i + 2 < pts.size() ? pts.at(i + 2) : pts.at(i + 1);
        path.cubicTo(p1 + (p2 - p0) / 6.0, p2 - (p3 - p1) / 6.0, p2);
    }
    return path;
}

} // namespace

void paintScatterPlot(const Env &env, const Group &g, int plotIndex, const QRectF &plot, QList<Drawn> *out)
{
    const Model &m = *env.m;
    const Plot &pl = m.plots.at(plotIndex);
    const bool linesAllowed = pl.scatterStyle != u"marker" && pl.scatterStyle != u"none";
    const bool markersAllowed = pl.scatterStyle != u"line" && pl.scatterStyle != u"smooth";
    for (const int s : m.seriesOfPlot(plotIndex)) {
        const Series &series = m.series.at(s);
        const SeriesLook look = lookOf(env, s);
        Drawn drawn;
        drawn.series = s;
        drawn.plot = plotIndex;
        QList<QList<QPointF>> runs;
        QList<QPointF> run;
        const int n = int(qMax(series.values.size(), series.xValues.size()));
        for (int i = 0; i < n; ++i) {
            const double x = xOf(series, i);
            const double y = valueAt(series, i);
            if (!std::isfinite(x) || !std::isfinite(y)) {
                drawn.add({}, {}, {}, false);
                if (m.blanksAs != u"span" && !run.isEmpty()) {
                    runs.append(run);
                    run.clear();
                }
                continue;
            }
            const QPointF at = g.map(plot, x, y);
            run.append(at);
            drawn.add(at, at, QPointF(0, -1), true);
        }
        if (!run.isEmpty()) {
            runs.append(run);
        }
        const bool smoothed = series.hasSmooth ? series.smooth : (pl.scatterStyle == u"smooth" || pl.scatterStyle == u"smoothMarker");
        if (linesAllowed && look.stroked) {
            env.p->save();
            env.p->setClipRect(plot.adjusted(-2, -2, 2, 2), Qt::IntersectClip);
            QPen pen = penOf(env, series.shape.line, look.line, 2.25);
            pen.setCapStyle(Qt::RoundCap);
            env.p->setPen(pen);
            env.p->setBrush(Qt::NoBrush);
            for (const QList<QPointF> &r : runs) {
                if (smoothed && r.size() > 2) {
                    env.p->drawPath(smooth(r));
                } else {
                    env.p->drawPolyline(QPolygonF(r));
                }
            }
            env.p->restore();
        }
        const bool hasMarker = series.marker.present ? series.marker.symbol != u"none" : markersAllowed;
        if (hasMarker) {
            for (int i = 0; i < n; ++i) {
                if (!drawn.valid.value(i)) {
                    continue;
                }
                Marker marker = series.marker;
                if (const PointFormat *pf = series.pointFormat(i)) {
                    if (pf->marker.present) {
                        marker = pf->marker;
                    }
                }
                paintMarker(env, drawn.anchors.at(i), marker, look.line, look.line, s, marker.size > 0 ? marker.size : 5);
            }
        }
        out->append(drawn);
    }
}

void paintBubblePlot(const Env &env, const Group &g, int plotIndex, const QRectF &plot, QList<Drawn> *out)
{
    const Model &m = *env.m;
    const Plot &pl = m.plots.at(plotIndex);
    double largest = 0;
    for (const int s : m.seriesOfPlot(plotIndex)) {
        for (const double v : m.series.at(s).sizes) {
            if (std::isfinite(v)) {
                largest = qMax(largest, std::abs(v));
            }
        }
    }
    const qreal maxRadius = qMin(plot.width(), plot.height()) * 0.125 * (pl.bubbleScale / 100.0);
    for (const int s : m.seriesOfPlot(plotIndex)) {
        const Series &series = m.series.at(s);
        const SeriesLook look = lookOf(env, s);
        Drawn drawn;
        drawn.series = s;
        drawn.plot = plotIndex;
        const int n = int(series.values.size());
        for (int i = 0; i < n; ++i) {
            const double x = xOf(series, i);
            const double y = valueAt(series, i);
            const double size = i < series.sizes.size() ? series.sizes.at(i) : kNaN;
            if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(size) || largest <= 0 || (size < 0 && !pl.showNegativeBubbles)) {
                drawn.add({}, {}, {}, false);
                continue;
            }
            const double ratio = std::abs(size) / largest;
            const qreal radius = maxRadius * (pl.sizeRepresents == u"w" ? ratio : std::sqrt(ratio));
            const QPointF at = g.map(plot, x, y);
            QColor fill = pointColor(env, s, i);
            if (series.shape.fill.kind == Fill::Kind::Auto) {
                fill.setAlphaF(0.75);
            }
            env.p->save();
            env.p->setBrush(brushOf(env, series.shape.fill, fill, QRectF(at - QPointF(radius, radius), QSizeF(2 * radius, 2 * radius))));
            env.p->setPen(series.shape.line.kind == Stroke::Kind::Solid ? penOf(env, series.shape.line, look.line, 0.75) : QPen(look.fill.darker(120), env.pt(0.75)));
            env.p->drawEllipse(at, radius, radius);
            env.p->restore();
            drawn.add(at, at, QPointF(0, -1), true);
        }
        out->append(drawn);
    }
}

void paintStockPlot(const Env &env, const Group &g, int plotIndex, const QRectF &plot, QList<Drawn> *out)
{
    const Model &m = *env.m;
    const Plot &pl = m.plots.at(plotIndex);
    const QList<int> members = m.seriesOfPlot(plotIndex);
    const int n = g.categories;
    const int count = int(members.size());
    if (n <= 0 || count < 3) {
        return;
    }
    // Roles by count: HLC (3) or OHLC (4).
    const bool hasOpen = count >= 4;
    const int openAt = hasOpen ? 0 : -1;
    const int closeAt = count - 1;
    const qreal band = (g.swap ? plot.height() : plot.width()) / n;
    QList<Drawn> drawn;
    for (const int s : members) {
        Drawn d;
        d.series = s;
        d.plot = plotIndex;
        drawn.append(d);
    }
    env.p->save();
    for (int i = 0; i < n; ++i) {
        double hi = -std::numeric_limits<double>::infinity();
        double lo = -hi;
        QList<double> v;
        for (const int s : members) {
            const double x = valueAt(m.series.at(s), i);
            v.append(x);
            if (std::isfinite(x)) {
                hi = qMax(hi, x);
                lo = qMin(lo, x);
            }
        }
        for (int j = 0; j < count; ++j) {
            const double x = v.at(j);
            drawn[j].add(std::isfinite(x) ? g.map(plot, i, x) : QPointF(), QPointF(), QPointF(0, -1), std::isfinite(x));
        }
        if (!std::isfinite(hi)) {
            continue;
        }
        const QColor ink(0x40, 0x40, 0x40);
        env.p->setPen(penOf(env, pl.hiLowLineFormat.line, ink, 1.0));
        env.p->drawLine(g.map(plot, i, hi), g.map(plot, i, lo));
        if (pl.upDownBars && hasOpen && std::isfinite(v.at(openAt)) && std::isfinite(v.at(closeAt))) {
            const qreal width = band / (1 + pl.upDownGapWidth / 100.0);
            const QPointF a = g.map(plot, i, v.at(openAt));
            const QPointF b = g.map(plot, i, v.at(closeAt));
            const QRectF bar(QPointF(a.x() - width / 2, qMin(a.y(), b.y())), QSizeF(width, qMax<qreal>(1, std::abs(b.y() - a.y()))));
            const bool rising = v.at(closeAt) >= v.at(openAt);
            drawShape(env, bar, rising ? pl.upBarFormat : pl.downBarFormat, rising ? QColor(Qt::white) : QColor(0x40, 0x40, 0x40), ink, 0.75);
        } else {
            // Ticks: the open to the left, the close to the right.
            const qreal tick = qMin(band * 0.3, env.pt(8));
            env.p->setPen(penOf(env, pl.hiLowLineFormat.line, ink, 1.0));
            if (hasOpen && std::isfinite(v.at(openAt))) {
                const QPointF o = g.map(plot, i, v.at(openAt));
                env.p->drawLine(QPointF(o.x() - tick, o.y()), o);
            }
            if (std::isfinite(v.at(closeAt))) {
                const QPointF c = g.map(plot, i, v.at(closeAt));
                env.p->drawLine(c, QPointF(c.x() + tick, c.y()));
            }
        }
    }
    env.p->restore();
    out->append(drawn);
}

} // namespace QindaOffice::Chart::Paint
