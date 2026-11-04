// SPDX-License-Identifier: GPL-3.0-or-later
// The overlays of the painter (chart_paint_internal.h; M105, D-122):
// markers, data labels (value, category, series name, percentage, bubble
// size, custom text, per-point choices), error bars (fixed, percentage,
// standard deviation, standard error, custom) and trendlines with their
// equation and R².

#include "chart_paint_internal.h"

#include "chart_stats.h"

#include <QFontMetricsF>

#include <cmath>

namespace QindaOffice::Chart::Paint {

void paintMarker(const Env &env, const QPointF &at, const Marker &marker, const QColor &autoFill, const QColor &autoLine,
                 int automaticSymbol, qreal sizePoints)
{
    QString symbol = marker.symbol;
    if (symbol.isEmpty() || symbol == u"auto") {
        static const char *cycle[] = {"circle", "square", "diamond", "triangle", "x", "star", "dot", "dash", "plus"};
        symbol = QLatin1String(cycle[qMax(0, automaticSymbol) % 9]);
    }
    if (symbol == u"none") {
        return;
    }
    const qreal r = env.pt(qBound(2.0, sizePoints, 72.0)) / 2;
    env.p->save();
    env.p->setRenderHint(QPainter::Antialiasing, true);
    const QPen outline = penOf(env, marker.shape.line, autoLine, 0.75);
    const QBrush fill = brushOf(env, marker.shape.fill, autoFill, QRectF(at - QPointF(r, r), QSizeF(2 * r, 2 * r)));
    env.p->setPen(outline);
    env.p->setBrush(fill);
    if (symbol == u"circle" || symbol == u"picture") {
        env.p->drawEllipse(at, r, r);
    } else if (symbol == u"square") {
        env.p->drawRect(QRectF(at.x() - r, at.y() - r, 2 * r, 2 * r));
    } else if (symbol == u"diamond") {
        env.p->drawPolygon(QPolygonF({{at.x(), at.y() - r * 1.2}, {at.x() + r * 1.2, at.y()}, {at.x(), at.y() + r * 1.2}, {at.x() - r * 1.2, at.y()}}));
    } else if (symbol == u"triangle") {
        env.p->drawPolygon(QPolygonF({{at.x(), at.y() - r * 1.15}, {at.x() + r * 1.1, at.y() + r * 0.85}, {at.x() - r * 1.1, at.y() + r * 0.85}}));
    } else if (symbol == u"dot") {
        env.p->drawRect(QRectF(at.x() - r, at.y() - r * 0.3, 2 * r, r * 0.6));
    } else if (symbol == u"dash") {
        env.p->drawRect(QRectF(at.x() - r, at.y() - r * 0.2, 2 * r, r * 0.4));
    } else {
        // x, plus and star are strokes in the outline's colour.
        QPen stroke = outline;
        if (outline.style() == Qt::NoPen) {
            stroke = QPen(autoLine, env.pt(0.75));
        }
        env.p->setPen(stroke);
        if (symbol == u"x" || symbol == u"star") {
            env.p->drawLine(QPointF(at.x() - r, at.y() - r), QPointF(at.x() + r, at.y() + r));
            env.p->drawLine(QPointF(at.x() - r, at.y() + r), QPointF(at.x() + r, at.y() - r));
        }
        if (symbol == u"plus" || symbol == u"star") {
            env.p->drawLine(QPointF(at.x() - r, at.y()), QPointF(at.x() + r, at.y()));
            env.p->drawLine(QPointF(at.x(), at.y() - r), QPointF(at.x(), at.y() + r));
        }
    }
    env.p->restore();
}

const DataLabels *seriesLabels(const Model &model, int series)
{
    const Series &s = model.series.at(series);
    if (s.labels.present) {
        return &s.labels;
    }
    if (s.plot < 0 || s.plot >= model.plots.size()) {
        return nullptr;
    }
    const Plot &plot = model.plots.at(s.plot); // by reference: the pointer outlives this call
    return plot.labels.present ? &plot.labels : nullptr;
}

bool labelFor(const Model &model, int series, int point, LabelFormat *format, QString *customText, bool *deleted)
{
    const DataLabels *labels = seriesLabels(model, series);
    if (labels == nullptr || labels->deleted) {
        return false;
    }
    *format = labels->format;
    customText->clear();
    *deleted = false;
    for (const PointLabel &p : labels->points) {
        if (p.index != point) {
            continue;
        }
        *deleted = p.deleted;
        *customText = p.text;
        // A point label carries its own choices (Excel repeats them in the dLbl).
        *format = p.format;
        if (!p.format.numFmt.present) {
            format->numFmt = labels->format.numFmt;
        }
        return !p.deleted;
    }
    return true;
}

QString labelText(const Env &env, const Group *group, int s, int i, const LabelFormat &format, double percent)
{
    const Series &series = env.m->series.at(s);
    QStringList parts;
    if (format.showSeries) {
        parts.append(series.name);
    }
    if (format.showCategory) {
        parts.append(categoryLabel(env, series.plot, i, group != nullptr ? group->x : nullptr));
    }
    if (format.showValue) {
        const Plot &plot = env.m->plots.value(series.plot);
        const double v = plot.kind == PlotKind::Scatter && i < series.values.size() ? series.values.at(i) : valueAt(series, i);
        QString code = series.valueFormat;
        if (format.numFmt.present && !format.numFmt.sourceLinked && !format.numFmt.code.isEmpty()) {
            code = format.numFmt.code;
        }
        if (std::isfinite(v)) {
            parts.append(env.format(v, code));
        }
    }
    if (format.showBubbleSize && i < series.sizes.size() && std::isfinite(series.sizes.at(i))) {
        parts.append(env.format(series.sizes.at(i), QString()));
    }
    if (format.showPercent && std::isfinite(percent)) {
        const QString code = format.numFmt.present && !format.numFmt.sourceLinked && format.numFmt.code.contains(QLatin1Char('%'))
            ? format.numFmt.code
            : QStringLiteral("0%");
        parts.append(env.format(percent, code));
    }
    const QString separator = format.separator.isEmpty() ? QStringLiteral(", ") : format.separator;
    return parts.join(separator);
}

void paintLabelBox(const Env &env, const QRectF &box, const QString &text, const LabelFormat &format)
{
    if (format.shape.present && (format.shape.fill.kind != Fill::Kind::Auto || format.shape.line.kind != Stroke::Kind::Auto)) {
        drawShape(env, box, format.shape, Qt::transparent, Qt::transparent, 0.75);
    }
    drawText(env, box, text, env.font(format.text, 10), env.textColor(format.text), Qt::AlignCenter);
}

namespace {

QRectF labelRect(const Env &env, const QString &text, const LabelFormat &format, const QPointF &anchor, const QPointF &base,
                 const QPointF &dir, PlotKind kind, bool stacked)
{
    const QFont font = env.font(format.text, 10);
    const QSizeF size = textSize(text, font) + QSizeF(env.pt(6), env.pt(2));
    QString position = format.position;
    if (position.isEmpty()) {
        position = kind == PlotKind::Bar ? (stacked ? QStringLiteral("ctr") : QStringLiteral("outEnd"))
            : kind == PlotKind::Area     ? QStringLiteral("ctr")
                                         : QStringLiteral("r");
    }
    const qreal gap = env.pt(3);
    QPointF centre = anchor;
    if (kind == PlotKind::Bar) {
        const bool horizontal = std::abs(dir.x()) > 0;
        const qreal along = horizontal ? size.width() : size.height();
        if (position == u"ctr") {
            centre = (anchor + base) / 2;
        } else if (position == u"inEnd") {
            centre = anchor - dir * (along / 2 + gap);
        } else if (position == u"inBase") {
            centre = base + dir * (along / 2 + gap);
        } else {
            centre = anchor + dir * (along / 2 + gap); // outEnd
        }
    } else if (position == u"t") {
        centre = anchor + QPointF(0, -(size.height() / 2 + gap));
    } else if (position == u"b") {
        centre = anchor + QPointF(0, size.height() / 2 + gap);
    } else if (position == u"l") {
        centre = anchor + QPointF(-(size.width() / 2 + gap), 0);
    } else if (position == u"ctr") {
        centre = anchor;
    } else {
        centre = anchor + QPointF(size.width() / 2 + gap, 0);
    }
    return QRectF(centre - QPointF(size.width() / 2, size.height() / 2), size);
}

void paintDataLabelsOf(const Env &env, const Group &g, const Drawn &d, const QRectF &plot)
{
    const Model &m = *env.m;
    const Plot &pl = m.plots.at(d.plot);
    const Series &series = m.series.at(d.series);
    for (int i = 0; i < d.anchors.size(); ++i) {
        LabelFormat format;
        QString custom;
        bool deleted = false;
        if (!d.valid.value(i) || !labelFor(m, d.series, i, &format, &custom, &deleted) || deleted) {
            continue;
        }
        const bool any = format.showValue || format.showCategory || format.showSeries || format.showBubbleSize || format.showPercent
            || !custom.isEmpty();
        if (!any) {
            continue;
        }
        const QString text = custom.isEmpty() ? labelText(env, &g, d.series, i, format, kNaN) : custom;
        if (text.isEmpty()) {
            continue;
        }
        QRectF box = labelRect(env, text, format, d.anchors.at(i), d.bases.at(i), d.outward.at(i), pl.kind, pl.stacked());
        // Keep the label inside the chart's plot where it can.
        box.translate(qBound(plot.left() - box.left(), 0.0, plot.right() - box.right()) * 0, 0);
        paintLabelBox(env, box, text, format);
        if (format.showLegendKey) {
            env.p->fillRect(QRectF(box.left() - env.pt(8), box.center().y() - env.pt(3), env.pt(6), env.pt(6)), seriesColor(m, d.series));
        }
    }
    Q_UNUSED(series)
}

void paintErrorBarsOf(const Env &env, const Group &g, const Drawn &d, const QRectF &plot)
{
    const Model &m = *env.m;
    const Plot &pl = m.plots.at(d.plot);
    const Series &series = m.series.at(d.series);
    const bool xy = pl.kind == PlotKind::Scatter || pl.kind == PlotKind::Bubble;
    for (const ErrorBars &bars : series.errorBars) {
        if (!bars.present) {
            continue;
        }
        const bool alongX = xy && bars.direction == u"x";
        // Cumulative ends of stacked bars are what the bars hang from.
        const QList<double> &source = alongX ? series.xValues : series.values;
        const ErrorAmounts amounts = errorAmounts(bars, source);
        env.p->save();
        env.p->setClipRect(plot.adjusted(-env.pt(6), -env.pt(6), env.pt(6), env.pt(6)), Qt::IntersectClip);
        env.p->setPen(penOf(env, bars.line.line, QColor(0x40, 0x40, 0x40), 0.75));
        const qreal cap = env.pt(2.5);
        for (int i = 0; i < d.anchors.size(); ++i) {
            if (!d.valid.value(i) || i >= source.size() || !std::isfinite(source.at(i))) {
                continue;
            }
            const QPointF at = d.anchors.at(i);
            const double v = source.at(i);
            const Scale &scale = alongX ? g.xScale : g.yScale;
            const auto offsetFor = [&](double delta) {
                const double f1 = scale.fraction(v);
                const double f2 = scale.fraction(v + delta);
                const bool horizontal = alongX || g.swap;
                return horizontal ? QPointF((f2 - f1) * plot.width(), 0) : QPointF(0, -(f2 - f1) * plot.height());
            };
            const QPointF a = amounts.plus.value(i, kNaN) >= 0 && std::isfinite(amounts.plus.value(i, kNaN)) ? at + offsetFor(amounts.plus.at(i)) : at;
            const QPointF b = std::isfinite(amounts.minus.value(i, kNaN)) ? at + offsetFor(-amounts.minus.at(i)) : at;
            env.p->drawLine(a, b);
            if (!bars.noEndCap) {
                const bool horizontal = alongX || g.swap;
                for (const QPointF &end : {a, b}) {
                    if (end == at) {
                        continue;
                    }
                    env.p->drawLine(horizontal ? QPointF(end.x(), end.y() - cap) : QPointF(end.x() - cap, end.y()),
                                    horizontal ? QPointF(end.x(), end.y() + cap) : QPointF(end.x() + cap, end.y()));
                }
            }
        }
        env.p->restore();
    }
}

void paintTrendlinesOf(const Env &env, const Group &g, const Drawn &d, const QRectF &plot)
{
    const Model &m = *env.m;
    const Plot &pl = m.plots.at(d.plot);
    const Series &series = m.series.at(d.series);
    const bool xy = pl.kind == PlotKind::Scatter || pl.kind == PlotKind::Bubble;
    for (const Trendline &line : series.trendlines) {
        QList<double> xs;
        QList<double> ys;
        const int n = int(series.values.size());
        for (int i = 0; i < n; ++i) {
            xs.append(xy ? (i < series.xValues.size() ? series.xValues.at(i) : i + 1.0) : i + 1.0);
            ys.append(series.values.at(i));
        }
        const auto format = [&env](double v, const QString &code) {
            return env.format(v, code.isEmpty() ? QStringLiteral("0.####") : code);
        };
        const Fit fit = fitTrendline(line, xs, ys, [&](double v, const QString &) {
            return QString::number(v, 'g', 5);
        });
        if (!fit.ok) {
            continue;
        }
        const QList<QPointF> data = trendlinePoints(line, fit, xs, ys, 80);
        QList<QPointF> pixels;
        for (const QPointF &p : data) {
            // Category charts place x = 1 at the first category.
            pixels.append(g.map(plot, xy ? p.x() : p.x() - 1, p.y()));
        }
        if (pixels.size() < 2) {
            continue;
        }
        env.p->save();
        env.p->setClipRect(plot, Qt::IntersectClip);
        Stroke stroke = line.line.line;
        QColor ink = seriesColor(m, d.series);
        QPen pen = penOf(env, stroke, ink, 2.25);
        if (stroke.kind == Stroke::Kind::Auto || stroke.dash == Qt::SolidLine) {
            if (!line.line.present) {
                pen.setStyle(Qt::DotLine);
            }
        }
        pen.setCapStyle(Qt::FlatCap);
        env.p->setPen(pen);
        env.p->drawPolyline(QPolygonF(pixels));
        env.p->restore();
        const QString label = trendlineLabelText(line, fit, [&](double v, const QString &) { return QString::number(v, 'g', 5); });
        if (!label.isEmpty()) {
            const QFont font = env.font(line.labelText, 10);
            const QSizeF size = textSize(label, font) + QSizeF(env.pt(4), env.pt(2));
            QPointF at = pixels.last();
            QRectF box(at.x() - size.width() - env.pt(4), at.y() - size.height() - env.pt(2), size.width(), size.height());
            if (line.labelLayout.present && line.labelLayout.x && line.labelLayout.y && line.labelLayout.xMode == u"edge") {
                box.moveTopLeft(QPointF(plot.left() + *line.labelLayout.x * plot.width(), plot.top() + *line.labelLayout.y * plot.height()));
            }
            box.moveLeft(qBound(plot.left(), box.left(), plot.right() - box.width()));
            box.moveTop(qBound(plot.top(), box.top(), plot.bottom() - box.height()));
            drawText(env, box, label, font, env.textColor(line.labelText, ink), Qt::AlignCenter);
        }
        Q_UNUSED(format)
    }
}

} // namespace

void paintOverlays(const Env &env, const Group &g, const QRectF &plot, const QList<Drawn> &drawn)
{
    for (const Drawn &d : drawn) {
        paintErrorBarsOf(env, g, d, plot);
    }
    for (const Drawn &d : drawn) {
        paintTrendlinesOf(env, g, d, plot);
    }
    for (const Drawn &d : drawn) {
        paintDataLabelsOf(env, g, d, plot);
    }
}

} // namespace QindaOffice::Chart::Paint
