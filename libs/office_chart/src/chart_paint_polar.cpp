// SPDX-License-Identifier: GPL-3.0-or-later
// Pie, doughnut, pie of pie, bar of pie and radar plots of the painter
// (chart_paint_internal.h; M105, D-122): slices from the first slice angle
// with explosion and per-point colours, doughnut rings with a hole,
// the two parts of an "of pie" chart with Excel's split rules and their
// connector lines, and radar spokes with grid polygons, lines, markers and
// filled areas. Data labels (percentage, category, value, leader lines) are
// placed here, not by the cartesian overlays.

#include "chart_paint_internal.h"

#include <QFontMetricsF>

#include <cmath>

namespace QindaOffice::Chart::Paint {

namespace {

constexpr double kPi = 3.14159265358979323846;

struct Slice {
    int point = 0;               // the series' point (-1: the "Other" slice)
    double value = 0;
    QColor color;
    qreal explosion = 0;         // percent of the radius
};

double sum(const QList<Slice> &slices)
{
    double total = 0;
    for (const Slice &s : slices) {
        total += s.value;
    }
    return total;
}

// Draws one pie (or ring) of `slices`, returning the slice mid-angles in
// degrees clockwise from 12 o'clock.
QList<double> drawRing(const Env &env, const QPointF &centre, qreal outer, qreal inner, const QList<Slice> &slices,
                       double firstAngle, const ShapeFormat &lineShape, qreal maxExplosion)
{
    QList<double> mids;
    const double total = sum(slices);
    double angle = firstAngle;
    for (const Slice &slice : slices) {
        const double sweep = total > 0 ? 360.0 * slice.value / total : 0;
        const double mid = angle + sweep / 2;
        mids.append(mid);
        if (sweep <= 0) {
            continue;
        }
        const qreal shift = outer * (slice.explosion / 100.0) / (1 + maxExplosion / 100.0);
        const qreal radians = qDegreesToRadians(mid);
        const QPointF offset(std::sin(radians) * shift, -std::cos(radians) * shift);
        const QRectF box(centre + offset - QPointF(outer, outer), QSizeF(2 * outer, 2 * outer));
        QPainterPath path;
        // Qt angles: 0 at 3 o'clock, counter-clockwise; ours: 12 o'clock, clockwise.
        const double qtStart = 90.0 - angle;
        path.moveTo(centre + offset);
        path.arcTo(box, qtStart, -sweep);
        path.closeSubpath();
        if (inner > 0) {
            QPainterPath hole;
            const QRectF holeBox(centre + offset - QPointF(inner, inner), QSizeF(2 * inner, 2 * inner));
            hole.addEllipse(holeBox);
            path = path.subtracted(hole);
        }
        env.p->save();
        env.p->setRenderHint(QPainter::Antialiasing, true);
        env.p->setBrush(slice.color);
        env.p->setPen(lineShape.line.kind == Stroke::Kind::Solid ? penOf(env, lineShape.line, Qt::white, 0.75) : QPen(Qt::white, env.pt(0.75)));
        env.p->drawPath(path);
        env.p->restore();
        angle += sweep;
    }
    return mids;
}

QList<Slice> slicesOf(const Env &env, int s, const QList<int> &points)
{
    const Model &m = *env.m;
    const Series &series = m.series.at(s);
    QList<Slice> out;
    for (const int i : points) {
        const double v = valueAt(series, i);
        Slice slice;
        slice.point = i;
        slice.value = std::isfinite(v) ? qMax(0.0, v) : 0.0;
        slice.color = pointColor(env, s, i);
        slice.explosion = series.explosion;
        if (const PointFormat *pf = series.pointFormat(i)) {
            if (pf->explosion >= 0) {
                slice.explosion = pf->explosion;
            }
        }
        out.append(slice);
    }
    return out;
}

void paintSliceLabels(const Env &env, int s, const QPointF &centre, qreal outer, qreal inner, const QList<Slice> &slices,
                      const QList<double> &mids, qreal maxExplosion)
{
    const Model &m = *env.m;
    const double total = sum(slices);
    const DataLabels *labels = seriesLabels(m, s);
    if (labels == nullptr || labels->deleted) {
        return;
    }
    for (int k = 0; k < slices.size(); ++k) {
        const Slice &slice = slices.at(k);
        if (slice.point < 0 || slice.value <= 0) {
            continue;
        }
        LabelFormat format;
        QString custom;
        bool deleted = false;
        if (!labelFor(m, s, slice.point, &format, &custom, &deleted) || deleted) {
            continue;
        }
        const QString text = custom.isEmpty() ? labelText(env, nullptr, s, slice.point, format, total > 0 ? slice.value / total : kNaN) : custom;
        if (text.isEmpty()) {
            continue;
        }
        const QFont font = env.font(format.text, 10);
        const QSizeF size = textSize(text, font) + QSizeF(env.pt(6), env.pt(2));
        const qreal radians = qDegreesToRadians(mids.at(k));
        const QPointF dir(std::sin(radians), -std::cos(radians));
        const qreal shift = outer * (slice.explosion / 100.0) / (1 + maxExplosion / 100.0);
        const QPointF origin = centre + dir * shift;
        QString position = format.position;
        const double sweep = total > 0 ? 360.0 * slice.value / total : 0;
        if (position.isEmpty() || position == u"bestFit") {
            position = sweep > 25 || inner > 0 ? QStringLiteral("ctr") : QStringLiteral("outEnd");
            if (format.position == u"bestFit" || position == u"ctr") {
                position = sweep > 18 || inner > 0 ? QStringLiteral("ctr") : QStringLiteral("outEnd");
            }
        }
        qreal radius;
        if (position == u"outEnd") {
            radius = outer + qMax(size.width(), size.height()) * 0.5 + env.pt(2);
        } else if (position == u"inEnd") {
            radius = outer - size.height() * 0.8;
        } else if (inner > 0) {
            radius = (outer + inner) / 2;
        } else {
            radius = outer * 0.62;
        }
        const QPointF at = origin + dir * radius;
        if (position == u"outEnd" && labels->leaderLines && sweep < 12) {
            env.p->save();
            env.p->setPen(penOf(env, labels->leaderLine.line, kAxisLine, 0.75));
            env.p->drawLine(origin + dir * outer, at - dir * qMax(size.width(), size.height()) * 0.4);
            env.p->restore();
        }
        paintLabelBox(env, QRectF(at - QPointF(size.width() / 2, size.height() / 2), size), text, format);
    }
}

// The points an of-pie's second plot takes (Excel's split rules; "auto" is
// approximated by the last third, at least one point).
QList<int> secondPoints(const Plot &plot, const Series &series, int count)
{
    QList<int> second;
    if (plot.splitType == u"pos") {
        const int take = qBound(0, int(plot.splitPos), count - 1);
        for (int i = count - take; i < count; ++i) {
            second.append(i);
        }
    } else if (plot.splitType == u"val" || plot.splitType == u"percent") {
        double total = 0;
        for (int i = 0; i < count; ++i) {
            total += qMax(0.0, valueAt(series, i));
        }
        for (int i = 0; i < count; ++i) {
            const double v = qMax(0.0, valueAt(series, i));
            const double limit = plot.splitType == u"percent" ? total * plot.splitPos / 100.0 : plot.splitPos;
            if (v < limit) {
                second.append(i);
            }
        }
    } else {
        const int take = qMax(1, count >= 6 ? 3 : count / 3);
        for (int i = count - take; i < count; ++i) {
            second.append(i);
        }
    }
    if (second.size() >= count) {
        second.removeFirst();
    }
    return second;
}

} // namespace

void paintPie(const Env &env, int plotIndex, const QRectF &area)
{
    const Model &m = *env.m;
    const Plot &pl = m.plots.at(plotIndex);
    const QList<int> members = m.seriesOfPlot(plotIndex);
    if (members.isEmpty()) {
        return;
    }
    const bool outsideLabels = [&] {
        for (const int s : members) {
            const DataLabels *l = seriesLabels(m, s);
            if (l != nullptr && l->anyShown() && (l->format.position == u"outEnd" || l->format.position == u"bestFit" || l->format.position.isEmpty())) {
                return true;
            }
        }
        return false;
    }();
    const qreal fit = outsideLabels ? 0.74 : 0.9;
    if (pl.kind == PlotKind::Doughnut) {
        const qreal outer = qMin(area.width(), area.height()) * fit / 2;
        const qreal hole = outer * qBound(10, pl.holeSize, 90) / 100.0;
        const qreal ring = (outer - hole) / members.size();
        for (int j = 0; j < members.size(); ++j) {
            const int s = members.at(j);
            const Series &series = m.series.at(s);
            QList<int> points;
            for (int i = 0; i < series.pointCount(); ++i) {
                points.append(i);
            }
            const QList<Slice> slices = slicesOf(env, s, points);
            qreal maxExplosion = 0;
            for (const Slice &sl : slices) {
                maxExplosion = qMax(maxExplosion, sl.explosion);
            }
            const qreal r0 = hole + j * ring;
            const qreal r1 = r0 + ring;
            const QList<double> mids = drawRing(env, area.center(), r1, r0, slices, pl.firstSliceAngle, series.shape, maxExplosion);
            paintSliceLabels(env, s, area.center(), r1, r0, slices, mids, maxExplosion);
        }
        return;
    }
    const int s = members.first();
    const Series &series = m.series.at(s);
    const int count = series.pointCount();
    QList<int> all;
    for (int i = 0; i < count; ++i) {
        all.append(i);
    }
    if (pl.kind != PlotKind::OfPie) {
        const QList<Slice> slices = slicesOf(env, s, all);
        qreal maxExplosion = 0;
        for (const Slice &sl : slices) {
            maxExplosion = qMax(maxExplosion, sl.explosion);
        }
        const qreal outer = qMin(area.width(), area.height()) * fit / 2;
        const QList<double> mids = drawRing(env, area.center(), outer, 0, slices, pl.firstSliceAngle, series.shape, maxExplosion);
        paintSliceLabels(env, s, area.center(), outer, 0, slices, mids, maxExplosion);
        return;
    }
    // Pie of pie / bar of pie: the main pie holds the points not split off
    // and one "Other" slice for their sum; the second plot holds the rest.
    const QList<int> split = secondPoints(pl, series, count);
    QList<int> mainPoints;
    for (const int i : all) {
        if (!split.contains(i)) {
            mainPoints.append(i);
        }
    }
    QList<Slice> mainSlices = slicesOf(env, s, mainPoints);
    const QList<Slice> secondSlices = slicesOf(env, s, split);
    Slice other;
    other.point = -1;
    other.value = sum(secondSlices);
    other.color = automaticSeriesColor(m, int(mainPoints.size()));
    mainSlices.append(other);
    const qreal gap = area.width() * 0.08;
    const qreal mainOuter = qMin(area.width() * 0.5 - gap, area.height()) * fit / 2 * 0.95;
    const QPointF mainCentre(area.left() + mainOuter + area.width() * 0.04, area.center().y());
    // The "Other" slice faces the second plot: start the angle so that its
    // middle sits at 3 o'clock.
    const double total = sum(mainSlices);
    const double otherSweep = total > 0 ? 360.0 * other.value / total : 0;
    const double first = 90.0 - (360.0 - otherSweep / 2);
    const double firstAngle = std::fmod(first + 720.0, 360.0);
    const QList<double> mids = drawRing(env, mainCentre, mainOuter, 0, mainSlices, firstAngle, series.shape, 0);
    paintSliceLabels(env, s, mainCentre, mainOuter, 0, mainSlices, mids, 0);
    const qreal secondSize = mainOuter * qBound(5, pl.secondPieSize, 200) / 100.0;
    const QPointF secondCentre(area.right() - secondSize - area.width() * 0.04, area.center().y());
    env.p->save();
    env.p->setPen(penOf(env, pl.serLineFormat.line, kAxisLine, 0.75));
    if (pl.ofPieType == u"bar") {
        const qreal barWidth = secondSize * 0.5;
        const qreal barHeight = secondSize * 1.7;
        const QRectF bar(secondCentre.x() - barWidth / 2, secondCentre.y() - barHeight / 2, barWidth, barHeight);
        const double secondTotal = sum(secondSlices);
        qreal y = bar.bottom();
        env.p->restore();
        for (const Slice &slice : secondSlices) {
            const qreal h = secondTotal > 0 ? barHeight * slice.value / secondTotal : 0;
            env.p->save();
            env.p->setBrush(slice.color);
            env.p->setPen(QPen(Qt::white, env.pt(0.75)));
            env.p->drawRect(QRectF(bar.left(), y - h, bar.width(), h));
            env.p->restore();
            y -= h;
        }
        env.p->save();
        env.p->setPen(penOf(env, pl.serLineFormat.line, kAxisLine, 0.75));
        if (pl.serLines || !pl.serLineFormat.present || true) {
            env.p->drawLine(mainCentre + QPointF(mainOuter * 0.98, -mainOuter * 0.2), QPointF(bar.left(), bar.top()));
            env.p->drawLine(mainCentre + QPointF(mainOuter * 0.98, mainOuter * 0.2), QPointF(bar.left(), bar.bottom()));
        }
        env.p->restore();
        return;
    }
    if (pl.serLines || true) {
        env.p->drawLine(mainCentre + QPointF(0, -mainOuter), secondCentre + QPointF(0, -secondSize));
        env.p->drawLine(mainCentre + QPointF(0, mainOuter), secondCentre + QPointF(0, secondSize));
    }
    env.p->restore();
    const QList<double> secondMids = drawRing(env, secondCentre, secondSize, 0, secondSlices, 0, series.shape, 0);
    paintSliceLabels(env, s, secondCentre, secondSize, 0, secondSlices, secondMids, 0);
}

void paintRadar(const Env &env, int plotIndex, const QRectF &area)
{
    const Model &m = *env.m;
    const Plot &pl = m.plots.at(plotIndex);
    const QList<int> members = m.seriesOfPlot(plotIndex);
    const int n = categoryCountOf(m, plotIndex);
    if (n < 3 || members.isEmpty()) {
        return;
    }
    const Axis *valueAxis = m.valueAxisOf(plotIndex);
    Axis fallback;
    fallback.majorGridlines = true;
    const Axis &axis = valueAxis != nullptr ? *valueAxis : fallback;
    double lo = 0;
    double hi = 0;
    for (const int s : members) {
        for (const double v : m.series.at(s).values) {
            if (std::isfinite(v)) {
                lo = qMin(lo, v);
                hi = qMax(hi, v);
            }
        }
    }
    const qreal labelRoom = env.pt(22);
    const qreal radius = qMin(area.width() - 2 * labelRoom * 2, area.height() - 2 * labelRoom) / 2;
    if (radius <= 4) {
        return;
    }
    const Scale scale = makeScale(lo, hi, axis, radius * 2, true);
    const QPointF centre = area.center();
    const auto spoke = [&](int i, qreal r) {
        const double angle = 2 * kPi * i / n;
        return centre + QPointF(std::sin(angle) * r, -std::cos(angle) * r);
    };
    env.p->save();
    env.p->setRenderHint(QPainter::Antialiasing, true);
    // The grid: one polygon per major tick, the spokes, the value labels.
    env.p->setPen(penOf(env, axis.majorGridFormat.line, kGridline, 0.75));
    env.p->setBrush(Qt::NoBrush);
    for (const double v : scale.majorTicks()) {
        QPolygonF ring;
        const qreal r = scale.fraction(v) * radius;
        for (int i = 0; i < n; ++i) {
            ring.append(spoke(i, r));
        }
        env.p->drawPolygon(ring);
    }
    for (int i = 0; i < n; ++i) {
        env.p->drawLine(centre, spoke(i, radius));
    }
    const QFont font = env.font(axis.text, 10);
    const QColor ink = env.textColor(axis.text);
    for (const double v : scale.majorTicks()) {
        const QString text = axisLabel(env, axis, v, m.series.at(members.first()).valueFormat);
        const QSizeF size = textSize(text, font);
        const QPointF at = spoke(0, scale.fraction(v) * radius);
        drawText(env, QRectF(at.x() - size.width() - env.pt(3), at.y() - size.height() / 2, size.width(), size.height()), text, font, ink,
                 Qt::AlignRight | Qt::AlignVCenter);
    }
    for (int i = 0; i < n; ++i) {
        const QString text = categoryLabel(env, plotIndex, i, m.categoryAxisOf(plotIndex));
        const QSizeF size = textSize(text, font);
        const QPointF at = spoke(i, radius + env.pt(6));
        const double angle = 2 * kPi * i / n;
        const qreal dx = std::sin(angle);
        QRectF box(at.x() - size.width() / 2 + dx * size.width() / 2, at.y() - size.height() / 2 - std::cos(angle) * size.height() / 2, size.width(), size.height());
        drawText(env, box, text, font, ink, Qt::AlignCenter);
    }
    for (const int s : members) {
        const Series &series = m.series.at(s);
        const SeriesLook look = lookOf(env, s);
        QPolygonF poly;
        Drawn drawn;
        drawn.series = s;
        drawn.plot = plotIndex;
        for (int i = 0; i < n; ++i) {
            const double v = valueAt(series, i);
            const QPointF at = spoke(i, scale.fraction(std::isfinite(v) ? v : 0) * radius);
            poly.append(at);
            drawn.add(at, at, QPointF(0, -1), std::isfinite(v));
        }
        if (pl.radarStyle == u"filled") {
            QColor fill = look.fill;
            if (series.shape.fill.kind == Fill::Kind::Auto) {
                fill.setAlphaF(0.6);
            }
            env.p->setBrush(brushOf(env, series.shape.fill, fill, poly.boundingRect()));
            env.p->setPen(look.stroked && series.shape.line.kind == Stroke::Kind::Solid ? penOf(env, series.shape.line, look.fill, 1.5) : QPen(look.fill, env.pt(1.5)));
        } else {
            env.p->setBrush(Qt::NoBrush);
            env.p->setPen(penOf(env, series.shape.line, look.line, 2.25));
        }
        env.p->drawPolygon(poly);
        const bool markers = pl.radarStyle == u"marker" || (series.marker.present && series.marker.symbol != u"none" && pl.radarStyle != u"filled");
        if (markers) {
            for (int i = 0; i < n; ++i) {
                paintMarker(env, poly.at(i), series.marker, look.line, look.line, s, series.marker.size > 0 ? series.marker.size : 5);
            }
        }
        QList<Drawn> list{drawn};
        Group none;
        paintOverlays(env, none, area, list);
    }
    env.p->restore();
}

} // namespace QindaOffice::Chart::Paint
