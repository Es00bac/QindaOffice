// SPDX-License-Identifier: GPL-3.0-or-later
// Axes of the painter (chart_paint_internal.h; M105, D-122): the room their
// labels and titles take around the plot, gridlines, axis lines, tick marks,
// tick labels (rotated or thinned out where categories crowd), axis titles
// and display-unit captions.

#include "chart_paint_internal.h"

#include <cmath>

namespace QindaOffice::Chart::Paint {

namespace {

constexpr qreal kTickPoints = 4;      // length of a tick mark
constexpr qreal kLabelGapPoints = 4;  // between the axis and its labels
constexpr qreal kTitleGapPoints = 6;

// How a category axis' labels are laid out for a given length.
struct LabelPlan {
    qreal rotation = 0;               // degrees
    int skip = 1;
    QSizeF largest;                   // the largest label's size before rotation
    QStringList labels;
};

QFont axisFont(const Env &env, const Axis &axis)
{
    return env.font(axis.text, 10);
}

qreal rotatedExtent(const QSizeF &size, qreal degrees, bool vertical)
{
    const qreal r = qDegreesToRadians(std::abs(degrees));
    const qreal w = std::abs(std::cos(r)) * size.width() + std::abs(std::sin(r)) * size.height();
    const qreal h = std::abs(std::sin(r)) * size.width() + std::abs(std::cos(r)) * size.height();
    return vertical ? h : w;
}

// Category labels along an axis `length` long: horizontal when they fit,
// else slanted, else every n-th one.
LabelPlan planLabels(const Env &env, const Group &g, qreal length)
{
    LabelPlan plan;
    const Axis &axis = *g.x;
    const QFont font = axisFont(env, axis);
    const int n = qMax(1, g.categories);
    for (int i = 0; i < g.categories; ++i) {
        QString text;
        for (const int p : g.plots) {
            text = categoryLabel(env, p, i, &axis);
            break;
        }
        plan.labels.append(text);
        const QSizeF size = textSize(text, font);
        plan.largest = QSizeF(qMax(plan.largest.width(), size.width()), qMax(plan.largest.height(), size.height()));
    }
    const qreal band = length / n;
    const qreal lineHeight = plan.largest.height();
    if (axis.text.rotation) {
        plan.rotation = *axis.text.rotation;
    } else if (g.swap) {
        plan.rotation = 0;
    } else if (plan.largest.width() > band * 0.92) {
        plan.rotation = band >= lineHeight * 1.1 ? -45 : -90;
        if (n > 1 && band < lineHeight * 1.1) {
            plan.rotation = -90;
        }
    }
    const qreal across = g.swap ? lineHeight : (plan.rotation == 0 ? plan.largest.width() : lineHeight);
    if (axis.tickLabelSkip > 0) {
        plan.skip = axis.tickLabelSkip;
    } else if (band < across * 1.05 && across > 0) {
        plan.skip = int(std::ceil(across * 1.15 / band));
    }
    return plan;
}

qreal valueLabelExtent(const Env &env, const Group &g, bool alongX)
{
    const Axis &axis = *g.y;
    const QFont font = axisFont(env, axis);
    const QString source = [&] {
        for (const int p : g.plots) {
            for (const int s : env.m->seriesOfPlot(p)) {
                return env.m->series.at(s).valueFormat;
            }
        }
        return QString();
    }();
    qreal extent = 0;
    for (const double v : g.yScale.majorTicks()) {
        const QSizeF size = textSize(axisLabel(env, axis, v, g.plots.isEmpty() || env.m->plots.at(g.plots.first()).percent() ? QStringLiteral("0%") : source), font);
        extent = qMax(extent, alongX ? size.width() : size.height());
    }
    return extent;
}

// Where the axis labels go: which edge of the plot.
enum class Edge { Left, Right, Top, Bottom };

Edge valueEdge(const Group &g)
{
    const bool high = g.y->crosses == u"max" || g.y->position == u"r" || g.y->position == u"t";
    if (g.swap) {
        return high ? Edge::Top : Edge::Bottom;
    }
    return high ? Edge::Right : Edge::Left;
}

Edge categoryEdge(const Group &g)
{
    const bool high = g.x->crosses == u"max" || g.x->position == u"t" || g.x->position == u"r";
    if (g.swap) {
        return high ? Edge::Right : Edge::Left;
    }
    return high ? Edge::Top : Edge::Bottom;
}

// The title text and its font for an axis (empty when it has none).
QString titleText(const Axis &axis)
{
    return axis.title.present && !axis.title.overlay ? axis.title.text : QString();
}

} // namespace

AxisMargins measureAxes(const Env &env, const QList<Group> &groups, const QRectF &area)
{
    AxisMargins margins;
    const auto add = [&margins](Edge edge, qreal amount) {
        switch (edge) {
        case Edge::Left: margins.left += amount; break;
        case Edge::Right: margins.right += amount; break;
        case Edge::Top: margins.top += amount; break;
        case Edge::Bottom: margins.bottom += amount; break;
        }
    };
    for (const Group &g : groups) {
        // Value axis.
        if (!g.y->deleted && g.y->tickLabelPosition != u"none") {
            const bool alongX = valueEdge(g) == Edge::Left || valueEdge(g) == Edge::Right;
            add(valueEdge(g), valueLabelExtent(env, g, alongX) + env.pt(kLabelGapPoints));
        }
        if (!g.y->deleted && !titleText(*g.y).isEmpty()) {
            const QFont f = env.font(g.y->title.style, 10, true);
            add(valueEdge(g), textSize(titleText(*g.y), f).height() + env.pt(kTitleGapPoints));
        }
        // Category (or x value) axis. A data table's header row replaces the labels (as in Excel).
        if (!g.x->deleted && g.x->tickLabelPosition != u"none" && !env.m->dataTable.present) {
            if (g.xNumeric) {
                qreal extent = 0;
                const QFont font = axisFont(env, *g.x);
                for (const double v : g.xScale.majorTicks()) {
                    const QSizeF size = textSize(axisLabel(env, *g.x, v, QString()), font);
                    extent = qMax(extent, size.height());
                }
                add(categoryEdge(g), extent + env.pt(kLabelGapPoints));
            } else if (g.categories > 0) {
                const qreal length = g.swap ? area.height() : area.width();
                const LabelPlan plan = planLabels(env, g, length);
                qreal extent;
                if (g.swap) {
                    extent = plan.largest.width();
                } else {
                    extent = rotatedExtent(plan.largest, plan.rotation, true);
                }
                int levels = 0;
                for (const int p : g.plots) {
                    for (const int s : env.m->seriesOfPlot(p)) {
                        levels = qMax(levels, int(env.m->series.at(s).outerLevels.size()));
                    }
                }
                if (!g.x->noMultiLevelLabels && levels > 0 && !g.swap) {
                    extent += levels * plan.largest.height() * 1.3;
                }
                add(categoryEdge(g), extent + env.pt(kLabelGapPoints));
            }
        }
        if (!g.x->deleted && !titleText(*g.x).isEmpty()) {
            const QFont f = env.font(g.x->title.style, 10, true);
            add(categoryEdge(g), textSize(titleText(*g.x), f).height() + env.pt(kTitleGapPoints));
        }
    }
    // The first and last labels hang half a label past the plot.
    margins.right = qMax(margins.right, env.pt(8));
    margins.top = qMax(margins.top, env.pt(6));
    return margins;
}

void paintGridlines(const Env &env, const QList<Group> &groups, const QRectF &plot)
{
    for (const Group &g : groups) {
        if (g.secondary && !g.y->majorGridlines && !g.y->minorGridlines) {
            continue;
        }
        const auto line = [&](const Scale &scale, bool horizontalLines, double v, const ShapeFormat &format) {
            const double f = scale.fraction(v);
            env.p->setPen(penOf(env, format.line, kGridline, 0.75));
            if (horizontalLines) {
                const qreal y = plot.bottom() - f * plot.height();
                env.p->drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
            } else {
                const qreal x = plot.left() + f * plot.width();
                env.p->drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
            }
        };
        if (g.y->minorGridlines) {
            for (const double v : g.yScale.minorTicks()) {
                line(g.yScale, !g.swap, v, g.y->minorGridFormat);
            }
        }
        if (g.y->majorGridlines) {
            for (const double v : g.yScale.majorTicks()) {
                line(g.yScale, !g.swap, v, g.y->majorGridFormat);
            }
        }
        if (g.x->majorGridlines || g.x->minorGridlines) {
            if (g.xNumeric) {
                if (g.x->minorGridlines) {
                    for (const double v : g.xScale.minorTicks()) {
                        line(g.xScale, g.swap, v, g.x->minorGridFormat);
                    }
                }
                for (const double v : g.xScale.majorTicks()) {
                    line(g.xScale, g.swap, v, g.x->majorGridFormat);
                }
            } else {
                const int n = qMax(1, g.categories);
                env.p->setPen(penOf(env, g.x->majorGridFormat.line, kGridline, 0.75));
                for (int i = 0; i <= n; ++i) {
                    const double f = g.between ? double(i) / n : (n > 1 ? double(i) / (n - 1) : 0);
                    const double pos = g.x->reversed ? 1.0 - f : f;
                    if (!g.between && i >= n) {
                        break;
                    }
                    if (g.swap) {
                        const qreal y = plot.bottom() - pos * plot.height();
                        env.p->drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
                    } else {
                        const qreal x = plot.left() + pos * plot.width();
                        env.p->drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
                    }
                }
            }
        }
    }
}

namespace {

void tick(const Env &env, const QPointF &at, bool horizontalAxis, bool outwardPositive, const QString &mark)
{
    if (mark == u"none") {
        return;
    }
    const qreal len = env.pt(kTickPoints);
    const qreal out = (mark == u"out" || mark == u"cross") ? len : 0;
    const qreal in = (mark == u"in" || mark == u"cross") ? len : 0;
    const qreal sign = outwardPositive ? 1 : -1;
    if (horizontalAxis) {
        env.p->drawLine(QPointF(at.x(), at.y() - sign * in), QPointF(at.x(), at.y() + sign * out));
    } else {
        env.p->drawLine(QPointF(at.x() - sign * out, at.y()), QPointF(at.x() + sign * in, at.y()));
    }
}

void drawValueAxis(const Env &env, const Group &g, const QRectF &plot)
{
    const Axis &axis = *g.y;
    if (axis.deleted) {
        return;
    }
    const Edge edge = valueEdge(g);
    const bool vertical = !g.swap;
    const qreal axisX = edge == Edge::Right ? plot.right() : plot.left();
    const qreal axisY = edge == Edge::Top ? plot.top() : plot.bottom();
    const QColor autoLine = axis.shape.present ? kAxisLine : kAxisLine;
    if (axis.shape.line.kind != Stroke::Kind::None && (axis.shape.present || !axis.majorGridlines || true)) {
        if (axis.shape.present && axis.shape.line.kind != Stroke::Kind::Auto) {
            env.p->setPen(penOf(env, axis.shape.line, autoLine, 0.75));
            env.p->drawLine(vertical ? QLineF(axisX, plot.top(), axisX, plot.bottom()) : QLineF(plot.left(), axisY, plot.right(), axisY));
        }
    }
    env.p->setPen(penOf(env, axis.shape.line, autoLine, 0.75));
    const QFont font = axisFont(env, axis);
    const QColor color = env.textColor(axis.text);
    const QString source = [&] {
        for (const int p : g.plots) {
            for (const int s : env.m->seriesOfPlot(p)) {
                return env.m->series.at(s).valueFormat;
            }
        }
        return QString();
    }();
    const bool percent = !g.plots.isEmpty() && env.m->plots.at(g.plots.first()).percent();
    for (const double v : g.yScale.minorTicks()) {
        const double f = g.yScale.fraction(v);
        const QPointF at = vertical ? QPointF(axisX, plot.bottom() - f * plot.height()) : QPointF(plot.left() + f * plot.width(), axisY);
        tick(env, at, !vertical, edge == Edge::Right || edge == Edge::Bottom, axis.minorTick);
    }
    for (const double v : g.yScale.majorTicks()) {
        const double f = g.yScale.fraction(v);
        const QPointF at = vertical ? QPointF(axisX, plot.bottom() - f * plot.height()) : QPointF(plot.left() + f * plot.width(), axisY);
        tick(env, at, !vertical, edge == Edge::Right || edge == Edge::Bottom, axis.majorTick);
        if (axis.tickLabelPosition == u"none") {
            continue;
        }
        const QString text = axisLabel(env, axis, v, percent ? QStringLiteral("0%") : source);
        const QSizeF size = textSize(text, font);
        const qreal gap = env.pt(kLabelGapPoints);
        QRectF box;
        if (vertical) {
            box = edge == Edge::Right ? QRectF(plot.right() + gap, at.y() - size.height() / 2, size.width() + 2, size.height())
                                      : QRectF(plot.left() - gap - size.width() - 2, at.y() - size.height() / 2, size.width() + 2, size.height());
        } else {
            box = edge == Edge::Top ? QRectF(at.x() - size.width() / 2 - 1, plot.top() - gap - size.height(), size.width() + 2, size.height())
                                    : QRectF(at.x() - size.width() / 2 - 1, plot.bottom() + gap, size.width() + 2, size.height());
        }
        drawText(env, box, text, font, color, (vertical ? (edge == Edge::Right ? Qt::AlignLeft : Qt::AlignRight) : Qt::AlignHCenter) | Qt::AlignVCenter);
    }
    // The unit caption (Excel: "Thousands") beside the axis' top.
    if (axis.displayUnitLabel && !displayUnitName(axis).isEmpty()) {
        const QString caption = axis.displayUnitTitle.text.isEmpty() ? displayUnitName(axis) : axis.displayUnitTitle.text;
        const QFont f = env.font(axis.displayUnitTitle.style, 10, false);
        const QSizeF size = textSize(caption, f);
        const QRectF box(vertical ? plot.left() - env.pt(8) - size.width() : plot.right() - size.width(),
                         vertical ? plot.top() - size.height() - env.pt(2) : plot.top() - size.height() - env.pt(2), size.width() + 2, size.height());
        drawText(env, box, caption, f, env.textColor(axis.displayUnitTitle.style), Qt::AlignCenter, vertical ? -90 : 0);
    }
}

void drawCategoryAxis(const Env &env, const Group &g, const QRectF &plot)
{
    const Axis &axis = *g.x;
    if (axis.deleted) {
        return;
    }
    const Edge edge = categoryEdge(g);
    const bool horizontal = !g.swap;
    // The axis line at the crossing value.
    double crossValue = g.yScale.min;
    if (axis.crossesAt) {
        crossValue = *axis.crossesAt;
    } else if (axis.crosses == u"max") {
        crossValue = g.yScale.max;
    } else if (axis.crosses == u"autoZero" && g.yScale.min <= 0 && g.yScale.max >= 0 && !g.yScale.log) {
        crossValue = 0;
    }
    const double cf = g.yScale.fraction(crossValue);
    const qreal lineY = plot.bottom() - cf * plot.height();
    const qreal lineX = plot.left() + cf * plot.width();
    env.p->setPen(penOf(env, axis.shape.line, kAxisLine, 0.75));
    if (axis.shape.line.kind != Stroke::Kind::None) {
        env.p->drawLine(horizontal ? QLineF(plot.left(), lineY, plot.right(), lineY) : QLineF(lineX, plot.top(), lineX, plot.bottom()));
    }
    const QFont font = axisFont(env, axis);
    const QColor color = env.textColor(axis.text);
    const qreal gap = env.pt(kLabelGapPoints);
    const bool lowSide = edge == Edge::Bottom || edge == Edge::Left;
    if (g.xNumeric) {
        for (const double v : g.xScale.minorTicks()) {
            const double f = g.xScale.fraction(v);
            const QPointF at = horizontal ? QPointF(plot.left() + f * plot.width(), lineY) : QPointF(lineX, plot.bottom() - f * plot.height());
            tick(env, at, horizontal, lowSide, axis.minorTick);
        }
        for (const double v : g.xScale.majorTicks()) {
            const double f = g.xScale.fraction(v);
            const QPointF at = horizontal ? QPointF(plot.left() + f * plot.width(), lineY) : QPointF(lineX, plot.bottom() - f * plot.height());
            tick(env, at, horizontal, lowSide, axis.majorTick);
            if (axis.tickLabelPosition == u"none") {
                continue;
            }
            const QString text = axisLabel(env, axis, v, QString());
            const QSizeF size = textSize(text, font);
            const QRectF box = horizontal ? QRectF(at.x() - size.width() / 2 - 1, (lowSide ? plot.bottom() + gap : plot.top() - gap - size.height()), size.width() + 2, size.height())
                                          : QRectF(lowSide ? plot.left() - gap - size.width() - 2 : plot.right() + gap, at.y() - size.height() / 2, size.width() + 2, size.height());
            drawText(env, box, text, font, color, Qt::AlignCenter);
        }
        return;
    }
    const int n = g.categories;
    if (n <= 0) {
        return;
    }
    const LabelPlan plan = planLabels(env, g, horizontal ? plot.width() : plot.height());
    const int tickSkip = qMax(1, axis.tickMarkSkip);
    for (int i = 0; i <= n; ++i) {
        if (i % tickSkip != 0 && i != n) {
            continue;
        }
        const double pos = g.between ? double(i) / n : (n > 1 ? double(i) / (n - 1) : 0);
        if (!g.between && i >= n) {
            break;
        }
        const double f = axis.reversed ? 1.0 - pos : pos;
        const QPointF at = horizontal ? QPointF(plot.left() + f * plot.width(), lineY) : QPointF(lineX, plot.bottom() - f * plot.height());
        tick(env, at, horizontal, lowSide, axis.majorTick);
    }
    if (axis.tickLabelPosition == u"none" || env.m->dataTable.present) {
        return; // the data table's header row names the categories
    }
    int levels = 0;
    const Series *deep = nullptr;
    for (const int p : g.plots) {
        for (const int s : env.m->seriesOfPlot(p)) {
            if (env.m->series.at(s).outerLevels.size() > levels) {
                levels = int(env.m->series.at(s).outerLevels.size());
                deep = &env.m->series.at(s);
            }
        }
    }
    for (int i = 0; i < n; i += plan.skip) {
        const QString text = plan.labels.value(i);
        const double f = g.xFraction(i);
        const QSizeF size = textSize(text, font);
        if (horizontal) {
            const qreal cx = plot.left() + f * plot.width();
            const qreal top = lowSide ? plot.bottom() + gap : plot.top() - gap - rotatedExtent(plan.largest, plan.rotation, true);
            const QRectF box(cx - size.width() / 2 - 1, top, size.width() + 2, size.height());
            if (plan.rotation != 0) {
                // Rotated labels end at the tick: anchor their right (left) end there.
                const qreal r = qDegreesToRadians(std::abs(plan.rotation));
                const QRectF slot(cx - size.width() - 2, top + (size.width() * std::sin(r)) / 2 - size.height() / 2, size.width() + 4, size.height());
                drawText(env, plan.rotation == -90 ? QRectF(cx - size.width() / 2, top + size.width() / 2 - size.height() / 2, size.width(), size.height()) : slot,
                         text, font, color, Qt::AlignRight | Qt::AlignVCenter, plan.rotation);
            } else {
                drawText(env, box, text, font, color, Qt::AlignHCenter | Qt::AlignTop);
            }
        } else {
            const qreal cy = plot.bottom() - f * plot.height();
            const QRectF box(lowSide ? plot.left() - gap - size.width() - 2 : plot.right() + gap, cy - size.height() / 2, size.width() + 2, size.height());
            drawText(env, box, text, font, color, (lowSide ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter);
        }
    }
    // Outer levels of multi-level categories: a group label centred under
    // its run of categories, with a divider between groups.
    if (!axis.noMultiLevelLabels && levels > 0 && horizontal && deep != nullptr) {
        qreal rowTop = plot.bottom() + gap + plan.largest.height() * 1.3;
        for (int l = 0; l < levels; ++l) {
            const QStringList &labels = deep->outerLevels.at(l);
            int start = 0;
            while (start < n) {
                int end = start + 1;
                while (end < n && labels.value(end).isEmpty()) {
                    ++end;
                }
                const QString text = labels.value(start);
                const qreal x0 = plot.left() + double(start) / n * plot.width();
                const qreal x1 = plot.left() + double(end) / n * plot.width();
                drawText(env, QRectF(x0, rowTop, x1 - x0, plan.largest.height()), text, font, color, Qt::AlignCenter);
                env.p->setPen(penOf(env, axis.shape.line, kAxisLine, 0.75));
                env.p->drawLine(QPointF(x0, plot.bottom() + gap * 0.5), QPointF(x0, rowTop + plan.largest.height()));
                start = end;
            }
            rowTop += plan.largest.height() * 1.3;
        }
    }
}

void drawAxisTitle(const Env &env, const Axis &axis, const QRectF &plot, Edge edge, qreal inset)
{
    const QString text = titleText(axis);
    if (text.isEmpty()) {
        return;
    }
    const QFont font = env.font(axis.title.style, 10, true);
    const QSizeF size = textSize(text, font);
    const QColor color = env.textColor(axis.title.style);
    const bool vertical = edge == Edge::Left || edge == Edge::Right;
    QRectF box;
    if (vertical) {
        // Centred on the plot's height, `inset` px beyond the plot's edge.
        const qreal cx = edge == Edge::Left ? plot.left() - inset - size.height() / 2 : plot.right() + inset + size.height() / 2;
        box = QRectF(cx - size.width() / 2, plot.center().y() - size.height() / 2, size.width(), size.height());
    } else {
        const qreal cy = edge == Edge::Bottom ? plot.bottom() + inset + size.height() / 2 : plot.top() - inset - size.height() / 2;
        box = QRectF(plot.center().x() - size.width() / 2, cy - size.height() / 2, size.width(), size.height());
    }
    if (axis.title.layout.present && axis.title.layout.x && axis.title.layout.y) {
        const QRectF &c = box;
        box = QRectF(plot.left() + *axis.title.layout.x * plot.width() * 0 + c.left(), c.top(), c.width(), c.height());
    }
    drawText(env, box, text, font, color, Qt::AlignCenter, vertical ? (axis.title.style.rotation ? *axis.title.style.rotation : -90) : 0);
}

} // namespace

void paintAxes(const Env &env, const QList<Group> &groups, const QRectF &plot)
{
    env.p->save();
    for (const Group &g : groups) {
        drawCategoryAxis(env, g, plot);
        drawValueAxis(env, g, plot);
    }
    // Titles sit beyond the labels of their edge.
    QHash<int, qreal> used;
    for (const Group &g : groups) {
        for (const Axis *axis : {g.y, g.x}) {
            if (axis->deleted || titleText(*axis).isEmpty()) {
                continue;
            }
            const bool isValue = axis == g.y;
            const Edge edge = isValue ? valueEdge(g) : categoryEdge(g);
            qreal labels = 0;
            if (!isValue && env.m->dataTable.present) {
                labels = dataTableHeight(env, groups) + env.pt(kLabelGapPoints);
            } else if (axis->tickLabelPosition != u"none") {
                if (isValue) {
                    labels = valueLabelExtent(env, g, edge == Edge::Left || edge == Edge::Right) + env.pt(kLabelGapPoints);
                } else if (g.xNumeric) {
                    labels = textSize(QStringLiteral("0"), axisFont(env, *axis)).height() + env.pt(kLabelGapPoints);
                } else {
                    const LabelPlan plan = planLabels(env, g, g.swap ? plot.height() : plot.width());
                    labels = (g.swap ? plan.largest.width() : rotatedExtent(plan.largest, plan.rotation, true)) + env.pt(kLabelGapPoints);
                }
            }
            drawAxisTitle(env, *axis, plot, edge, labels + env.pt(2) + used.value(int(edge)));
            used[int(edge)] += 0;
        }
    }
    env.p->restore();
}

} // namespace QindaOffice::Chart::Paint
