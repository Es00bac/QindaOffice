// SPDX-License-Identifier: GPL-3.0-or-later
// The painter's entry (chart_paint.h; M105, D-122): the chart area, the
// title, the legend, then the plot area — cartesian plots with their axes
// and data table, pies, radar and surface charts — in Excel's order.

#include "chart_paint_internal.h"

#include <QFontMetricsF>
#include <QGuiApplication>

#include <cmath>

namespace QindaOffice::Chart {

using namespace Paint;

namespace {

// The chart's title text: its own, or — Excel's automatic title — the name
// of the only series when the chart has one and its title was not deleted.
QString titleTextOf(const Model &m)
{
    if (m.title.present) {
        return m.title.text;
    }
    return {};
}

QRectF manualBox(const ManualLayout &layout, const QRectF &chart, const QSizeF &natural)
{
    // Edge mode: x/y are fractions of the chart from its top left corner.
    QRectF box(QPointF(chart.left() + (layout.x ? *layout.x * chart.width() : 0), chart.top() + (layout.y ? *layout.y * chart.height() : 0)), natural);
    if (layout.w && layout.wMode != u"factor") {
        box.setWidth(*layout.w * chart.width());
    }
    if (layout.h && layout.hMode != u"factor") {
        box.setHeight(*layout.h * chart.height());
    }
    return box;
}

} // namespace

void paint(QPainter *painter, const QRectF &rect, const Model &model, const PaintOptions &options)
{
    if (painter == nullptr || rect.width() < 8 || rect.height() < 8) {
        return;
    }
    Env env;
    env.p = painter;
    env.m = &model;
    env.o = &options;
    env.family = options.fontFamily;
    // 480×288 px is Excel's default chart: the proportions text keeps when
    // the chart is scaled (a slide, a page).
    env.px = options.pointScale > 0 ? options.pointScale : qMax(0.4, rect.height() / 216.0);
    painter->save();
    painter->setClipRect(rect, Qt::IntersectClip);
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::TextAntialiasing, true);
    if (options.surface.isValid()) {
        painter->fillRect(rect, options.surface);
    }
    if (model.isEmpty()) {
        painter->setPen(kInk);
        painter->drawText(rect, Qt::AlignCenter, QStringLiteral("Chart"));
        painter->restore();
        return;
    }
    // ---- the chart area ----
    {
        const QRectF area = rect.adjusted(0.5, 0.5, -0.5, -0.5);
        QPainterPath path;
        if (model.roundedCorners) {
            path.addRoundedRect(area, env.pt(6), env.pt(6));
        } else {
            path.addRect(area);
        }
        drawShape(env, path, model.chartShape, kPaper, kGridline, 0.75);
    }
    QRectF inner = rect.adjusted(env.pt(7), env.pt(7), -env.pt(7), -env.pt(7));
    // ---- the title ----
    const QString title = titleTextOf(model);
    if (!title.isEmpty()) {
        const QFont font = env.font(model.title.style, 14);
        const QSizeF size = textSize(title, font) + QSizeF(env.pt(4), env.pt(2));
        QRectF box(QPointF(inner.center().x() - size.width() / 2, inner.top()), size);
        if (model.title.layout.present && model.title.layout.x && model.title.layout.y && model.title.layout.xMode == u"edge") {
            box = manualBox(model.title.layout, rect, size);
            box.setSize(size);
        }
        if (model.title.shape.present) {
            drawShape(env, box, model.title.shape, Qt::transparent, Qt::transparent, 0.75);
        }
        drawText(env, box, title, font, env.textColor(model.title.style), Qt::AlignCenter, model.title.style.rotation ? *model.title.style.rotation : 0);
        if (!model.title.overlay) {
            inner.setTop(box.bottom() + env.pt(4));
        }
    }
    // ---- the legend ----
    if (model.legend.present) {
        const QList<LegendEntry> entries = legendEntries(env);
        const QString pos = model.legend.position;
        const bool vertical = pos == u"r" || pos == u"l" || pos == u"tr";
        if (!entries.isEmpty()) {
            const QSizeF size = legendSize(env, entries, vertical, vertical ? inner.height() : inner.width());
            QRectF box;
            if (vertical) {
                const qreal x = pos == u"l" ? inner.left() : inner.right() - size.width();
                const qreal y = pos == u"tr" ? inner.top() : inner.center().y() - size.height() / 2;
                box = QRectF(x, y, size.width(), size.height());
            } else {
                const qreal y = pos == u"t" ? inner.top() : inner.bottom() - size.height();
                box = QRectF(inner.center().x() - size.width() / 2, y, size.width(), size.height());
            }
            if (model.legend.layout.present && model.legend.layout.x && model.legend.layout.y && model.legend.layout.xMode == u"edge") {
                const QRectF manual = manualBox(model.legend.layout, rect, size);
                box = QRectF(manual.topLeft(), model.legend.layout.w ? manual.size() : size);
            }
            paintLegend(env, box, entries, vertical);
            if (!model.legend.overlay && !model.legend.layout.present) {
                if (pos == u"r" || pos == u"tr") {
                    inner.setRight(box.left() - env.pt(6));
                } else if (pos == u"l") {
                    inner.setLeft(box.right() + env.pt(6));
                } else if (pos == u"t") {
                    inner.setTop(box.bottom() + env.pt(4));
                } else {
                    inner.setBottom(box.top() - env.pt(4));
                }
            }
        }
    }
    // ---- the plot ----
    const Plot &first = model.plots.first();
    if (isModern(first.kind)) {
        paintModern(env, inner);
    } else if (first.kind == PlotKind::Pie || first.kind == PlotKind::Doughnut || first.kind == PlotKind::OfPie) {
        if (model.plotShape.present) {
            drawShape(env, inner, model.plotShape, Qt::transparent, Qt::transparent, 0.75);
        }
        paintPie(env, 0, inner);
    } else if (first.kind == PlotKind::Radar) {
        paintRadar(env, 0, inner);
    } else if (first.kind == PlotKind::Surface) {
        paintSurface(env, 0, inner);
    } else {
        QList<Group> groups = buildGroups(env, inner.size());
        if (!groups.isEmpty()) {
            const qreal tableHeight = dataTableHeight(env, groups);
            QRectF plot;
            const AxisMargins margins = measureAxes(env, groups, inner);
            qreal nameColumn = 0;
            if (tableHeight > 0) {
                const QFont font = env.font(model.dataTable.text, 10);
                for (const int s : model.seriesOfPlot(groups.first().plots.value(0))) {
                    nameColumn = qMax(nameColumn, textSize(model.series.at(s).name, font).width() + env.pt(model.dataTable.legendKeys ? 18 : 8));
                }
            }
            if (model.plotLayout.present && model.plotLayout.x && model.plotLayout.y && model.plotLayout.w && model.plotLayout.h
                && model.plotLayout.target != u"outer") {
                plot = QRectF(rect.left() + *model.plotLayout.x * rect.width(), rect.top() + *model.plotLayout.y * rect.height(),
                              *model.plotLayout.w * rect.width(), *model.plotLayout.h * rect.height());
            } else {
                plot = QRectF(inner.left() + margins.left + nameColumn, inner.top() + margins.top,
                              inner.width() - margins.left - margins.right - nameColumn,
                              inner.height() - margins.top - margins.bottom - tableHeight);
                if (model.plotLayout.present && model.plotLayout.x && model.plotLayout.y && model.plotLayout.w && model.plotLayout.h) {
                    // An outer layout includes the labels: the plot is what is left inside.
                    const QRectF outer(rect.left() + *model.plotLayout.x * rect.width(), rect.top() + *model.plotLayout.y * rect.height(),
                                       *model.plotLayout.w * rect.width(), *model.plotLayout.h * rect.height());
                    plot = QRectF(outer.left() + margins.left, outer.top() + margins.top, outer.width() - margins.left - margins.right,
                                  outer.height() - margins.top - margins.bottom);
                }
            }
            if (plot.width() > 8 && plot.height() > 8) {
                groups = buildGroups(env, plot.size());
                if (model.plotShape.present) {
                    drawShape(env, plot, model.plotShape, Qt::transparent, Qt::transparent, 0.75);
                }
                paintGridlines(env, groups, plot);
                paintCartesianPlots(env, groups, plot);
                paintAxes(env, groups, plot);
                if (tableHeight > 0) {
                    paintDataTable(env, groups, plot, QRectF(plot.left() - nameColumn, plot.bottom(), plot.width() + nameColumn, tableHeight));
                }
            }
        }
    }
    painter->restore();
}

} // namespace QindaOffice::Chart
