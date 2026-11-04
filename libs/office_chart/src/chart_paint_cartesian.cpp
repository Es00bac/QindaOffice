// SPDX-License-Identifier: GPL-3.0-or-later
// Bars, lines and areas of the painter (chart_paint_internal.h; M105,
// D-122): clustered, stacked and percent-stacked columns and bars with
// Excel's gap width and overlap, straight and smoothed lines with markers,
// stacked and percent-stacked lines, areas, drop lines, high-low lines and
// up/down bars; each plot hands where its points landed to the overlays.

#include "chart_paint_internal.h"

#include <cmath>

namespace QindaOffice::Chart::Paint {

namespace {

// The value the category axis crosses at (bars start there).
double baselineOf(const Group &g)
{
    const Axis &axis = *g.x;
    double v = g.yScale.min;
    if (axis.crossesAt) {
        v = *axis.crossesAt;
    } else if (axis.crosses == u"max") {
        v = g.yScale.max;
    } else if (!g.yScale.log && g.yScale.min <= 0 && g.yScale.max >= 0) {
        v = 0;
    }
    return qBound(g.yScale.min, v, g.yScale.max);
}

// A value as the chart draws it: gaps as dispBlanksAs says.
double shown(const Model &m, const Series &series, int i, bool *gap)
{
    double v = valueAt(series, i);
    *gap = !std::isfinite(v);
    if (*gap && m.blanksAs == u"zero") {
        *gap = false;
        v = 0;
    }
    return v;
}

// Percent-stacked: a value as a fraction of its category's total.
double percentOf(const Model &m, const QList<int> &members, int i, double v)
{
    double total = 0;
    for (const int s : members) {
        const double x = valueAt(m.series.at(s), i);
        total += std::isfinite(x) ? std::abs(x) : 0.0;
    }
    return total > 0 ? v / total : 0.0;
}

void paintBars(const Env &env, const Group &g, int plotIndex, const QRectF &plot, QList<Drawn> *out)
{
    const Model &m = *env.m;
    const Plot &pl = m.plots.at(plotIndex);
    const QList<int> members = m.seriesOfPlot(plotIndex);
    const int n = g.categories;
    if (n <= 0 || members.isEmpty()) {
        return;
    }
    const qreal length = g.swap ? plot.height() : plot.width();
    const qreal band = length / n;
    const int clusters = pl.stacked() ? 1 : int(members.size());
    const double overlap = qBound(-100, pl.stacked() ? 100 : pl.overlap, 100) / 100.0;
    const double gap = qBound(0, pl.gapWidth, 500) / 100.0;
    const qreal barWidth = band / (clusters - (clusters - 1) * overlap + gap);
    const qreal clusterWidth = barWidth * (clusters - (clusters - 1) * overlap);
    const double baseline = baselineOf(g);
    QList<double> up(n, 0.0);
    QList<double> down(n, 0.0);
    for (int j = 0; j < members.size(); ++j) {
        const int s = members.at(j);
        const Series &series = m.series.at(s);
        const SeriesLook look = lookOf(env, s);
        Drawn drawn;
        drawn.series = s;
        drawn.plot = plotIndex;
        for (int i = 0; i < n; ++i) {
            bool gapPoint = false;
            double v = shown(m, series, i, &gapPoint);
            if (gapPoint) {
                drawn.add({}, {}, {}, false);
                continue;
            }
            if (pl.percent()) {
                v = percentOf(m, members, i, v);
            }
            double from = baseline;
            double to = v;
            if (pl.stacked()) {
                double &acc = v >= 0 ? up[i] : down[i];
                from = acc;
                to = acc + v;
                acc = to;
            }
            const double centre = g.xFraction(i);
            const qreal along = (g.swap ? 1.0 - centre : centre) * length; // band centre from the axis' start
            const qreal step = pl.stacked() ? 0 : j * barWidth * (1 - overlap);
            // Horizontal bars list their first series at the bottom of a cluster.
            const qreal start = g.swap ? along + clusterWidth / 2 - barWidth - step : along - clusterWidth / 2 + step;
            const QPointF a = g.map(plot, 0, from);
            const QPointF b = g.map(plot, 0, to);
            QRectF bar;
            if (g.swap) {
                bar = QRectF(QPointF(qMin(a.x(), b.x()), plot.top() + start), QSizeF(std::abs(b.x() - a.x()), barWidth));
            } else {
                bar = QRectF(QPointF(plot.left() + start, qMin(a.y(), b.y())), QSizeF(barWidth, std::abs(b.y() - a.y())));
            }
            ShapeFormat shape = series.shape;
            if (const PointFormat *pf = series.pointFormat(i)) {
                if (pf->shape.present) {
                    shape = pf->shape;
                }
            }
            QColor fill = pointColor(env, s, i);
            const bool invert = (series.invertIfNegative == 1) && v < 0
                && !(shape.fill.kind == Fill::Kind::Solid && shape.fill.color.isValid() && false);
            if (invert) {
                fill = Qt::white;
            }
            env.p->save();
            env.p->setBrush(look.filled || shape.fill.kind != Fill::Kind::None ? brushOf(env, shape.fill, fill, bar) : Qt::NoBrush);
            if (invert && shape.fill.kind == Fill::Kind::Solid) {
                env.p->setBrush(Qt::white);
            }
            env.p->setPen(shape.line.kind == Stroke::Kind::Solid ? penOf(env, shape.line, look.line, 0.75) : QPen(Qt::NoPen));
            env.p->drawRect(bar);
            env.p->restore();
            const bool positive = to >= from;
            const QPointF end = g.swap ? QPointF(positive ? bar.right() : bar.left(), bar.center().y())
                                       : QPointF(bar.center().x(), positive ? bar.top() : bar.bottom());
            const QPointF base = g.swap ? QPointF(positive ? bar.left() : bar.right(), bar.center().y())
                                        : QPointF(bar.center().x(), positive ? bar.bottom() : bar.top());
            const QPointF dir = g.swap ? QPointF(positive ? 1 : -1, 0) : QPointF(0, positive ? -1 : 1);
            drawn.add(end, base, dir, true);
        }
        out->append(drawn);
        if (pl.serLines && pl.stacked() && j + 1 < members.size()) {
            // Series lines join the tops of each stack's neighbouring bars.
            const Drawn &here = out->last();
            env.p->save();
            env.p->setPen(penOf(env, pl.serLineFormat.line, kAxisLine, 0.75));
            for (int i = 0; i + 1 < n; ++i) {
                if (here.valid.value(i) && here.valid.value(i + 1)) {
                    const qreal half = barWidth / 2;
                    env.p->drawLine(g.swap ? QPointF(here.anchors.at(i).x(), here.anchors.at(i).y() - half)
                                           : QPointF(here.anchors.at(i).x() + half, here.anchors.at(i).y()),
                                    g.swap ? QPointF(here.anchors.at(i + 1).x(), here.anchors.at(i + 1).y() + half)
                                           : QPointF(here.anchors.at(i + 1).x() - half, here.anchors.at(i + 1).y()));
                }
            }
            env.p->restore();
        }
    }
}

// Catmull-Rom through the points as cubic Beziers (Excel's smoothed line).
QPainterPath smoothPath(const QList<QPointF> &pts)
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

// Whether markers show on a line series (see the plot's c:marker and the
// series' own).
bool showsMarker(const Plot &pl, const Series &series)
{
    if (series.marker.present) {
        return series.marker.symbol != u"none";
    }
    return pl.kind == PlotKind::Line ? pl.lineMarkers : (pl.kind == PlotKind::Scatter ? pl.scatterStyle != u"line" && pl.scatterStyle != u"smooth" : false);
}

void paintLines(const Env &env, const Group &g, int plotIndex, const QRectF &plot, QList<Drawn> *out)
{
    const Model &m = *env.m;
    const Plot &pl = m.plots.at(plotIndex);
    const QList<int> members = m.seriesOfPlot(plotIndex);
    const int n = g.categories;
    QList<double> up(n, 0.0);
    QList<double> down(n, 0.0);
    QList<QList<double>> values(members.size(), QList<double>(n, kNaN));
    for (int j = 0; j < members.size(); ++j) {
        const Series &series = m.series.at(members.at(j));
        for (int i = 0; i < n; ++i) {
            bool gap = false;
            double v = shown(m, series, i, &gap);
            if (gap) {
                continue;
            }
            if (pl.percent()) {
                v = percentOf(m, members, i, v);
            }
            if (pl.stacked()) {
                double &acc = v >= 0 ? up[i] : down[i];
                acc += v;
                v = acc;
            }
            values[j][i] = v;
        }
    }
    // Drop lines and high-low lines sit under the series.
    if (pl.dropLines || pl.hiLowLines) {
        env.p->save();
        for (int i = 0; i < n; ++i) {
            double lo = std::numeric_limits<double>::infinity();
            double hi = -lo;
            for (int j = 0; j < members.size(); ++j) {
                const double v = values.at(j).at(i);
                if (std::isfinite(v)) {
                    lo = qMin(lo, v);
                    hi = qMax(hi, v);
                }
            }
            if (!std::isfinite(lo)) {
                continue;
            }
            if (pl.dropLines) {
                env.p->setPen(penOf(env, pl.dropLineFormat.line, kAxisLine, 0.75));
                env.p->drawLine(g.map(plot, i, hi), g.map(plot, i, g.yScale.min));
            }
            if (pl.hiLowLines) {
                env.p->setPen(penOf(env, pl.hiLowLineFormat.line, QColor(0x59, 0x59, 0x59), 0.75));
                env.p->drawLine(g.map(plot, i, hi), g.map(plot, i, lo));
            }
        }
        env.p->restore();
    }
    if (pl.upDownBars && members.size() >= 2) {
        const qreal band = (g.swap ? plot.height() : plot.width()) / qMax(1, n);
        const qreal width = band / (1 + pl.upDownGapWidth / 100.0);
        for (int i = 0; i < n; ++i) {
            const double first = values.first().at(i);
            const double last = values.last().at(i);
            if (!std::isfinite(first) || !std::isfinite(last)) {
                continue;
            }
            const QPointF a = g.map(plot, i, first);
            const QPointF b = g.map(plot, i, last);
            const QRectF bar(QPointF(a.x() - width / 2, qMin(a.y(), b.y())), QSizeF(width, std::abs(b.y() - a.y())));
            const bool rising = last >= first;
            drawShape(env, bar, rising ? pl.upBarFormat : pl.downBarFormat, rising ? QColor(Qt::white) : QColor(Qt::black), Qt::black, 0.75);
        }
    }
    for (int j = 0; j < members.size(); ++j) {
        const int s = members.at(j);
        const Series &series = m.series.at(s);
        const SeriesLook look = lookOf(env, s);
        Drawn drawn;
        drawn.series = s;
        drawn.plot = plotIndex;
        QList<QPointF> run;
        QList<QList<QPointF>> runs;
        for (int i = 0; i < n; ++i) {
            const double v = values.at(j).at(i);
            if (!std::isfinite(v)) {
                drawn.add({}, {}, {}, false);
                if (m.blanksAs != u"span" && !run.isEmpty()) {
                    runs.append(run);
                    run.clear();
                }
                continue;
            }
            const QPointF at = g.map(plot, i, v);
            run.append(at);
            drawn.add(at, at, QPointF(0, -1), true);
        }
        if (!run.isEmpty()) {
            runs.append(run);
        }
        const bool smooth = series.hasSmooth ? series.smooth : false;
        if (look.stroked) {
            env.p->save();
            env.p->setClipRect(plot.adjusted(-2, -2, 2, 2), Qt::IntersectClip);
            QPen pen = penOf(env, series.shape.line, look.line, 2.25);
            pen.setCapStyle(Qt::RoundCap);
            pen.setJoinStyle(Qt::RoundJoin);
            env.p->setPen(pen);
            env.p->setBrush(Qt::NoBrush);
            for (const QList<QPointF> &r : runs) {
                if (smooth && r.size() > 2) {
                    env.p->drawPath(smoothPath(r));
                } else {
                    env.p->drawPolyline(QPolygonF(r));
                }
            }
            env.p->restore();
        }
        if (showsMarker(pl, series)) {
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

void paintAreas(const Env &env, const Group &g, int plotIndex, const QRectF &plot, QList<Drawn> *out)
{
    const Model &m = *env.m;
    const Plot &pl = m.plots.at(plotIndex);
    const QList<int> members = m.seriesOfPlot(plotIndex);
    const int n = g.categories;
    if (n <= 0) {
        return;
    }
    const double baseline = baselineOf(g);
    QList<double> up(n, 0.0);
    QList<double> down(n, 0.0);
    QList<QList<QPointF>> tops;
    QList<QList<QPointF>> bottoms;
    for (int j = 0; j < members.size(); ++j) {
        const int s = members.at(j);
        const Series &series = m.series.at(s);
        QList<QPointF> top;
        QList<QPointF> bottom;
        Drawn drawn;
        drawn.series = s;
        drawn.plot = plotIndex;
        for (int i = 0; i < n; ++i) {
            bool gap = false;
            double v = shown(m, series, i, &gap);
            if (gap) {
                v = 0; // an area has no gaps: it falls to the axis
            }
            if (pl.percent()) {
                v = percentOf(m, members, i, v);
            }
            double from = baseline;
            if (pl.stacked()) {
                double &acc = v >= 0 ? up[i] : down[i];
                from = acc;
                acc += v;
                v = acc;
            }
            top.append(g.map(plot, i, v));
            bottom.append(g.map(plot, i, from));
            drawn.add(top.last(), bottom.last(), QPointF(0, -1), !gap);
        }
        tops.append(top);
        bottoms.append(bottom);
        QPolygonF poly(top);
        for (qsizetype i = bottom.size() - 1; i >= 0; --i) {
            poly.append(bottom.at(i));
        }
        const SeriesLook look = lookOf(env, s);
        QPainterPath path;
        path.addPolygon(poly);
        path.closeSubpath();
        env.p->save();
        env.p->setClipRect(plot.adjusted(-1, -1, 1, 1), Qt::IntersectClip);
        env.p->setBrush(look.filled ? brushOf(env, series.shape.fill, look.fill, path.boundingRect()) : Qt::NoBrush);
        env.p->setPen(look.stroked && series.shape.line.kind == Stroke::Kind::Solid ? penOf(env, series.shape.line, look.line, 0.75) : QPen(Qt::NoPen));
        env.p->drawPath(path);
        env.p->restore();
        out->append(drawn);
    }
    if (pl.dropLines) {
        env.p->save();
        env.p->setPen(penOf(env, pl.dropLineFormat.line, kAxisLine, 0.75));
        for (int i = 0; i < n; ++i) {
            if (!tops.isEmpty()) {
                env.p->drawLine(tops.last().at(i), g.map(plot, i, g.yScale.min));
            }
        }
        env.p->restore();
    }
}

} // namespace

void paintCartesianPlots(const Env &env, const QList<Group> &groups, const QRectF &plot)
{
    const Model &m = *env.m;
    // Areas under bars under lines, the order Excel layers the plot types in;
    // within a kind the primary group first.
    QList<Drawn> drawn;
    env.p->save();
    for (const PlotKind pass : {PlotKind::Area, PlotKind::Bar, PlotKind::Line, PlotKind::Stock, PlotKind::Scatter, PlotKind::Bubble}) {
        for (const Group &g : groups) {
            for (const int p : g.plots) {
                if (m.plots.at(p).kind != pass) {
                    continue;
                }
                QList<Drawn> here;
                switch (pass) {
                case PlotKind::Area: paintAreas(env, g, p, plot, &here); break;
                case PlotKind::Bar: paintBars(env, g, p, plot, &here); break;
                case PlotKind::Line: paintLines(env, g, p, plot, &here); break;
                case PlotKind::Stock: paintStockPlot(env, g, p, plot, &here); break;
                case PlotKind::Scatter: paintScatterPlot(env, g, p, plot, &here); break;
                default: paintBubblePlot(env, g, p, plot, &here); break;
                }
                paintOverlays(env, g, plot, here);
            }
        }
    }
    env.p->restore();
}

} // namespace QindaOffice::Chart::Paint
