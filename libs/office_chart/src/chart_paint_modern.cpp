// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_paint_internal.h"
#include "chart_modern_stats.h"
#include <QPainter>
#include <QFontMetricsF>
#include <cmath>
#include <numbers>

namespace QindaOffice::Chart::Paint {
namespace {
QColor accent(const Env &e, int i) { return e.m->palette.value(i % 6, QColor(68, 114, 196)); }
void label(const Env &e, const QRectF &r, const QString &s, const QColor &color = QColor(), qreal size = 9)
{
    const auto font = e.font(e.m->text, size);
    const QString text = QFontMetricsF(font).elidedText(s, Qt::ElideRight, qMax(0.0, r.width() - e.pt(3)));
    drawText(e, r, text, font, color.isValid() ? color : e.textColor(e.m->text));
}
QColor fillColor(const ShapeFormat &shape, const QColor &fallback)
{
    if (shape.fill.kind == Fill::Kind::Solid && shape.fill.color.isValid()) return shape.fill.color;
    if (shape.fill.kind == Fill::Kind::Gradient && !shape.fill.stops.isEmpty()) return shape.fill.stops.first().color;
    return fallback;
}
QColor contrastText(const QColor &background)
{
    const auto linear = [](double value) { return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4); };
    const double luminance = 0.2126 * linear(background.redF()) + 0.7152 * linear(background.greenF()) + 0.0722 * linear(background.blueF());
    return luminance > 0.179 ? QColor(Qt::black) : QColor(Qt::white);
}
struct NativeLabel { QString text; LabelFormat format; };
std::optional<NativeLabel> nativeLabel(const Env &e, int series, int point, const QString &category, double value, bool count = false)
{
    LabelFormat format; QString custom; bool deleted = false;
    if (!labelFor(*e.m, series, point, &format, &custom, &deleted) || deleted) return {};
    const auto &s = e.m->series[series]; QStringList parts;
    if (format.showSeries) parts.append(s.name);
    if (format.showCategory) parts.append(category);
    if (format.showValue && std::isfinite(value)) {
        const QString code = format.numFmt.present && !format.numFmt.sourceLinked ? format.numFmt.code : count ? QStringLiteral("General") : s.valueFormat;
        parts.append(e.format(value, code));
    }
    const QString text = custom.isEmpty() ? parts.join(format.separator.isEmpty() ? QStringLiteral(", ") : format.separator) : custom;
    if (text.isEmpty()) return {};
    return NativeLabel{text, format};
}
qreal nativeLabelHeight(const Env &e, const NativeLabel &label)
{
    auto text = label.format.text; if (text.size <= 0) text.size = 9;
    return QFontMetricsF(e.font(text, 9)).lineSpacing() * (label.text.count(u'\n') + 1) + e.pt(2);
}
void drawNativeLabel(const Env &e, const QRectF &rect, NativeLabel label, const QColor &automatic = QColor())
{
    if (rect.width() <= 0 || rect.height() <= 0) return;
    if (!label.format.text.color.isValid() && automatic.isValid()) label.format.text.color = automatic;
    if (label.format.text.size <= 0) label.format.text.size = 9;
    const QFontMetricsF metrics(e.font(label.format.text, 9));
    QStringList lines = label.text.split(u'\n');
    for (auto &line : lines) line = metrics.elidedText(line, Qt::ElideRight, qMax(0.0, rect.width() - e.pt(3)));
    paintLabelBox(e, rect, lines.join(u'\n'), label.format);
}
ShapeFormat pointShape(const Series &s, int index)
{
    ShapeFormat shape = s.shape;
    for (const auto &p : s.points) if (p.index == index) {
        shape.present = shape.present || p.shape.present;
        if (!p.shape.fill.isAuto()) shape.fill = p.shape.fill;
        if (p.shape.line.kind != Stroke::Kind::Auto || p.shape.line.width >= 0) shape.line = p.shape.line;
        shape.shadow = shape.shadow || p.shape.shadow;
        break;
    }
    return shape;
}
void hierarchical(const Env &e, const QRectF &rect, const Series &s, PlotKind kind, const ModernOptions &o)
{
    const auto nodes = Modern::hierarchy(s);
    if (nodes.size() <= 1) return;
    auto color = [&](int n) {
        int top = n;
        while (nodes[top].parent > 0) top = nodes[top].parent;
        const int index = int(nodes[0].children.indexOf(top));
        return accent(e, index).lighter(100 + qMax(0, nodes[n].depth - 1) * 12);
    };
    if (kind == PlotKind::Treemap) {
        const auto tiles = Modern::treemap(nodes, rect);
        for (const auto &tile : tiles) {
            if (!nodes[tile.node].children.isEmpty()) continue;
            const QRectF r = tile.rect.adjusted(1, 1, -1, -1);
            drawShape(e, r, pointShape(s, nodes[tile.node].point), color(tile.node), kPaper);
            if (r.width() > e.pt(18) && r.height() > e.pt(12))
                if (const auto text = nativeLabel(e, 0, nodes[tile.node].point, nodes[tile.node].label, nodes[tile.node].value)) drawNativeLabel(e, r, *text, contrastText(fillColor(pointShape(s, nodes[tile.node].point), color(tile.node))));
        }
        if (o.parentLabels != u"none") for (const auto &tile : tiles) {
            if (nodes[tile.node].depth != 1 || nodes[tile.node].children.isEmpty() || tile.rect.height() < e.pt(24)) continue;
            if (const auto text = nativeLabel(e, 0, nodes[tile.node].point, nodes[tile.node].label, nodes[tile.node].value)) {
                const qreal height = nativeLabelHeight(e, *text) + e.pt(2);
                if (tile.rect.height() < height + e.pt(12)) continue;
                const QRectF banner(tile.rect.left() + 1, tile.rect.top() + 1, tile.rect.width() - 2, height);
                const QColor background = o.parentLabels == u"banner" ? color(tile.node).darker(130) : color(tile.node);
                if (o.parentLabels == u"banner") e.p->fillRect(banner, background);
                drawNativeLabel(e, banner, *text, contrastText(background));
            }
        }
        return;
    }
    int depth = 1;
    for (const auto &n : nodes) depth = qMax(depth, n.depth);
    const qreal radius = qMin(rect.width(), rect.height()) / 2;
    const qreal ring = radius / depth;
    const QPointF center = rect.center();
    for (const auto &arc : Modern::sunburst(nodes)) {
        const qreal outer = ring * arc.depth, inner = ring * (arc.depth - 1);
        const QRectF ro(center.x() - outer, center.y() - outer, 2 * outer, 2 * outer);
        const QRectF ri(center.x() - inner, center.y() - inner, 2 * inner, 2 * inner);
        QPainterPath path;
        if (arc.sweep >= 360 - 1e-9) {
            // A full circle/ring has no radial boundary to stroke.
            path.addEllipse(ro); if (inner > 0) path.addEllipse(ri); path.setFillRule(Qt::OddEvenFill);
        } else {
            path.arcMoveTo(ro, arc.start); path.arcTo(ro, arc.start, -arc.sweep);
            if (inner > 0) { const double angle = (arc.start - arc.sweep) * std::numbers::pi / 180; path.lineTo(center + QPointF(inner * std::cos(angle), -inner * std::sin(angle))); path.arcTo(ri, arc.start - arc.sweep, arc.sweep); }
            else path.lineTo(center);
            path.closeSubpath();
        }
        drawShape(e, path, pointShape(s, nodes[arc.node].point), color(arc.node), kPaper);
        if (arc.sweep > 18 && ring > e.pt(12)) {
            const double angle = (arc.start - arc.sweep / 2) * std::numbers::pi / 180;
            const QPointF p = center + QPointF((inner + outer) / 2 * std::cos(angle), -(inner + outer) / 2 * std::sin(angle));
            if (const auto text = nativeLabel(e, 0, nodes[arc.node].point, nodes[arc.node].label, nodes[arc.node].value))
                drawNativeLabel(e, QRectF(p.x() - ring / 2, p.y() - e.pt(12), ring, e.pt(24)), *text, contrastText(fillColor(pointShape(s, nodes[arc.node].point), color(arc.node))));
        }
    }
}
}
void paintModern(const Env &e, const QRectF &rect)
{
    if (e.m->series.isEmpty() || e.m->plots.isEmpty()) return;
    const auto &p = e.m->plots.first(); const auto &s = e.m->series.first(); const auto o = s.modern.value_or(p.modern);
    if (p.kind == PlotKind::Treemap || p.kind == PlotKind::Sunburst) { hierarchical(e, rect, s, p.kind, o); return; }
    if (p.kind == PlotKind::Funnel) {
        double max = 0; for (double v : s.values) if (std::isfinite(v)) max = qMax(max, v);
        if (max <= 0) return;
        const double h = rect.height() / qMax(1, s.values.size());
        const qreal gutter = rect.width() * 0.24;
        const QRectF bars = rect.adjusted(gutter, 0, 0, 0);
        for (int i = 0; i < s.values.size(); ++i) {
            if (!std::isfinite(s.values[i]) || s.values[i] < 0) continue;
            const double width = bars.width() * 0.92 * s.values[i] / max;
            const QRectF bar(bars.center().x() - width / 2, rect.top() + i * h + 1, width, qMax(1.0, h - 2));
            drawShape(e, bar, pointShape(s, i), accent(e, i), kPaper);
            // Funnel stage names are category labels; the value labels are
            // separately controlled by the native dataLabels collection.
            label(e, QRectF(rect.left(), bar.top(), gutter, bar.height()), Modern::categoryLabel(s, i));
            if (const auto text = nativeLabel(e, 0, i, Modern::categoryLabel(s, i), s.values[i])) drawNativeLabel(e, QRectF(bars.left(), bar.top(), bars.width(), bar.height()), *text, contrastText(fillColor(pointShape(s, i), accent(e, i))));
        }
        return;
    }
    QList<double> heights; QStringList categories; QList<Modern::Step> steps; QList<Modern::BoxGroup> boxes; QList<Modern::Ranked> ranked;
    double lo = 0, hi = 1;
    if (p.kind == PlotKind::Histogram && !o.aggregateCategories) {
        for (const auto &b : Modern::histogram(s.values, o)) { heights.append(b.count); categories.append(b.label); }
    } else if (p.kind == PlotKind::Pareto || p.kind == PlotKind::Histogram) {
        ranked = Modern::pareto(s, o);
        for (const auto &r : ranked) { heights.append(r.value); categories.append(r.label); }
    } else if (p.kind == PlotKind::Waterfall) {
        steps = Modern::waterfall(s, o);
        for (const auto &step : steps) { heights.append(step.end); categories.append(Modern::categoryLabel(s, step.index)); lo = qMin(lo, qMin(step.start, step.end)); hi = qMax(hi, qMax(step.start, step.end)); }
    } else if (p.kind == PlotKind::BoxWhisker) {
        boxes = Modern::boxGroups(e.m->series, o.inclusiveMedian);
        for (const auto &group : boxes) {
            const auto &b = group.distribution; categories.append(group.label);
            const auto groupOptions = e.m->series[group.series].modern.value_or(o);
            if (b.valid) { lo = qMin(lo, b.low); hi = qMax(hi, b.high); for (double out : b.outliers) if (groupOptions.showOutliers) { lo = qMin(lo, out); hi = qMax(hi, out); } }
        }
    }
    for (double v : heights) if (std::isfinite(v)) hi = qMax(hi, v);
    const int count = int(categories.size()); if (!count) return;
    const Axis *axis = e.m->valueAxisOf(0);
    const Axis *categoryAxis = e.m->categoryAxisOf(0);
    const bool valueTitle = axis && axis->title.present && !axis->deleted;
    const bool categoryTitle = categoryAxis && categoryAxis->title.present && !categoryAxis->deleted;
    qreal topLabels = e.pt(5), bottomLabels = 0;
    if (boxes.isEmpty()) for (int i = 0; i < count; ++i) {
        const int point = steps.isEmpty() ? (ranked.isEmpty() ? i : ranked[i].index) : steps[i].index;
        const auto text = nativeLabel(e, 0, point, categories[i], steps.isEmpty() ? heights[i] : s.values.value(point), p.kind == PlotKind::Histogram && !o.aggregateCategories);
        if (!text) continue;
        const auto position = text->format.position;
        const bool outside = position.isEmpty() || position == u"outEnd";
        const double change = heights[i] - (steps.isEmpty() ? 0 : steps[i].start);
        const qreal height = nativeLabelHeight(e, *text) + e.pt(4);
        if (position == u"t" || (outside && change >= 0)) topLabels = qMax(topLabels, height);
        if (position == u"b" || (outside && change < 0)) bottomLabels = qMax(bottomLabels, height);
    }
    const QRectF area = rect.adjusted(e.pt(valueTitle ? 52 : 38), topLabels, -e.pt(p.kind == PlotKind::Pareto ? 35 : 5), -e.pt(categoryTitle ? 46 : 32) - bottomLabels);
    if (area.width() <= 0 || area.height() <= 0) return;
    if (e.m->plotShape.present) drawShape(e, area, e.m->plotShape, Qt::transparent, Qt::transparent);
    if (valueTitle) {
        // drawText rotates its rectangle as well as its glyphs. Lay the
        // title out horizontally first so rotation does not clip every word.
        const QRectF titleBox(rect.left() + e.pt(7) - area.height() / 2, area.center().y() - e.pt(7), area.height(), e.pt(14));
        drawText(e, titleBox, axis->title.text, e.font(axis->title.style, 10), e.textColor(axis->title.style), Qt::AlignCenter, -90);
    }
    if (categoryTitle) label(e, QRectF(area.left(), rect.bottom() - e.pt(14), area.width(), e.pt(14)), categoryAxis->title.text);
    const Axis fallback;
    const auto scale = makeScale(lo, hi, axis ? *axis : fallback, area.height(), true);
    auto y = [&](double v) { return area.bottom() - scale.fraction(v) * area.height(); };
    const double dx = area.width() / count;
    if (axis && axis->minorGridlines) {
        e.p->setPen(QPen(axis->minorGridFormat.line.color.isValid() ? axis->minorGridFormat.line.color : kGridline, e.pt(0.3)));
        for (double tick : scale.minorTicks()) e.p->drawLine(QPointF(area.left(), y(tick)), QPointF(area.right(), y(tick)));
    }
    e.p->setPen(QPen(axis && axis->majorGridFormat.line.color.isValid() ? axis->majorGridFormat.line.color : kGridline, e.pt(0.5)));
    for (double tick : scale.majorTicks()) {
        if (!axis || axis->majorGridlines) e.p->drawLine(QPointF(area.left(), y(tick)), QPointF(area.right(), y(tick)));
        if (!axis || !axis->deleted) label(e, QRectF(rect.left() + e.pt(valueTitle ? 14 : 0), y(tick) - e.pt(6), e.pt(33), e.pt(12)), e.format(tick, axis ? axis->numFmt.code : QString()));
    }
    if (p.kind == PlotKind::Pareto) for (int i = 0; i <= 4; ++i) label(e, QRectF(area.right(), area.bottom() - area.height() * i / 4 - e.pt(6), e.pt(32), e.pt(12)), QString::number(i * 25) + u'%');
    QPointF previousMean;
    int previousMeanSeries = -1;
    for (int i = 0; i < count; ++i) {
        const qreal cx = area.left() + dx * (i + 0.5), width = dx * (p.kind == PlotKind::Histogram ? 0.96 : 0.65);
        std::optional<NativeLabel> annotation;
        QRectF annotationBox;
        e.p->save();
        e.p->setClipRect(area, Qt::IntersectClip); // explicit axis bounds also clip bars, whiskers and outliers
        if (!boxes.isEmpty()) {
            const auto &b = boxes[i].distribution; if (!b.valid) { e.p->restore(); continue; }
            const auto &ser = e.m->series[boxes[i].series]; const auto groupOptions = ser.modern.value_or(o);
            const auto shape = pointShape(ser, boxes[i].category);
            const QColor color = shape.fill.kind == Fill::Kind::Solid && shape.fill.color.isValid() ? shape.fill.color : seriesColor(*e.m, boxes[i].series);
            e.p->setPen(penOf(e, shape.line, color.darker(130), 1));
            e.p->drawLine(QPointF(cx, y(b.low)), QPointF(cx, y(b.high)));
            for (double v : {b.low, b.high}) e.p->drawLine(QPointF(cx - width / 4, y(v)), QPointF(cx + width / 4, y(v)));
            drawShape(e, QRectF(cx - width / 2, y(b.q3), width, qMax(e.pt(0.5), y(b.q1) - y(b.q3))), shape, color, color.darker(130));
            e.p->setPen(penOf(e, shape.line, color.darker(160), 1));
            e.p->drawLine(QPointF(cx - width / 2, y(b.median)), QPointF(cx + width / 2, y(b.median)));
            const QPointF mean(cx, y(b.mean));
            if (groupOptions.showMeanLine && previousMeanSeries == boxes[i].series && !previousMean.isNull()) e.p->drawLine(previousMean, mean);
            previousMean = mean; previousMeanSeries = boxes[i].series;
            if (groupOptions.showMean) { const qreal d = e.pt(2); e.p->drawLine(mean + QPointF(-d, -d), mean + QPointF(d, d)); e.p->drawLine(mean + QPointF(-d, d), mean + QPointF(d, -d)); }
            e.p->setBrush(Qt::NoBrush);
            if (groupOptions.showOutliers) for (double v : b.outliers) e.p->drawEllipse(QPointF(cx, y(v)), e.pt(2), e.pt(2));
            if (groupOptions.showInnerPoints) for (double v : b.inner) e.p->drawEllipse(QPointF(cx, y(v)), e.pt(1), e.pt(1));
        } else {
            const double start = steps.isEmpty() ? 0 : steps[i].start, end = heights[i];
            const int point = steps.isEmpty() ? (ranked.isEmpty() ? i : ranked[i].index) : steps[i].index;
            const QColor color = steps.isEmpty() ? accent(e, 0) : accent(e, steps[i].total ? 2 : (end >= start ? 0 : 1));
            const QRectF bar(cx - width / 2, qMin(y(start), y(end)), width, qMax(e.pt(0.5), std::abs(y(end) - y(start))));
            drawShape(e, bar, pointShape(s, point), color, kPaper);
            if (!steps.isEmpty() && o.connectors && i + 1 < count) { e.p->setPen(QPen(kAxisLine, e.pt(0.7))); e.p->drawLine(QPointF(cx + width / 2, y(end)), QPointF(cx + dx - width / 2, y(end))); }
            annotation = nativeLabel(e, 0, point, categories[i], steps.isEmpty() ? end : s.values.value(point), p.kind == PlotKind::Histogram && !o.aggregateCategories);
            if (annotation) {
                const qreal height = nativeLabelHeight(e, *annotation);
                const QString position = annotation->format.position;
                const qreal direction = end >= start ? -1 : 1;
                qreal center = y(end) + direction * (height / 2 + e.pt(2));
                if (position == u"ctr" || position == u"bestFit") center = bar.center().y();
                else if (position == u"inEnd") center = y(end) - direction * (height / 2 + e.pt(2));
                else if (position == u"inBase") center = y(start) + direction * (height / 2 + e.pt(2));
                else if (position == u"t") center = bar.top() - height / 2 - e.pt(2);
                else if (position == u"b") center = bar.bottom() + height / 2 + e.pt(2);
                annotationBox = QRectF(cx - dx / 2, center - height / 2, dx, height);
                if (position == u"l") annotationBox.moveRight(bar.left() - e.pt(2));
                if (position == u"r") annotationBox.moveLeft(bar.right() + e.pt(2));
            }
        }
        e.p->restore();
        if (annotation) { e.p->save(); e.p->setClipRect(rect, Qt::IntersectClip); drawNativeLabel(e, annotationBox, *annotation); e.p->restore(); }
        if (!categoryAxis || !categoryAxis->deleted) label(e, QRectF(cx - dx / 2, area.bottom() + bottomLabels + e.pt(3), dx, e.pt(26)), categories[i], e.textColor(e.m->text), 8);
    }
    if (p.kind == PlotKind::Pareto && !ranked.isEmpty()) {
        QPainterPath line;
        for (int i = 0; i < ranked.size(); ++i) { const QPointF at(area.left() + dx * (i + 0.5), area.bottom() - ranked[i].cumulative * area.height()); if (i == 0) line.moveTo(at); else line.lineTo(at); }
        e.p->setPen(QPen(accent(e, 1), e.pt(1.75))); e.p->setBrush(Qt::NoBrush); e.p->drawPath(line);
    }
}
} // namespace QindaOffice::Chart::Paint
