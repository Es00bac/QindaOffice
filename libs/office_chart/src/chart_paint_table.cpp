// SPDX-License-Identifier: GPL-3.0-or-later
// The data table of the painter (chart_paint_internal.h; M105, D-122): the
// grid under the plot that lists each series' values per category, with its
// header row of categories and optional legend keys. It replaces the category
// axis labels (chart_paint_axes.cpp leaves them out when a table is shown).

#include "chart_paint_internal.h"

#include <cmath>

namespace QindaOffice::Chart::Paint {

qreal dataTableHeight(const Env &env, const QList<Group> &groups)
{
    if (!env.m->dataTable.present || groups.isEmpty()) {
        return 0;
    }
    const QFont font = env.font(env.m->dataTable.text, 10);
    const qreal row = QFontMetricsF(font).lineSpacing() * 1.25;
    return row * (1 + env.m->seriesOfPlot(groups.first().plots.value(0)).size());
}

void paintDataTable(const Env &env, const QList<Group> &groups, const QRectF &plot, const QRectF &table)
{
    if (!env.m->dataTable.present || groups.isEmpty()) {
        return;
    }
    const Group &g = groups.first();
    const DataTable &dt = env.m->dataTable;
    const QFont font = env.font(dt.text, 10);
    const QColor color = env.textColor(dt.text);
    const QList<int> members = env.m->seriesOfPlot(g.plots.value(0));
    const int n = qMax(1, g.categories);
    const qreal row = QFontMetricsF(font).lineSpacing() * 1.25;
    const QPen border = penOf(env, dt.shape.line, kGridline, 0.75);
    env.p->save();
    env.p->setPen(border);
    const qreal bandWidth = plot.width() / n;
    // Header row: the categories under their bands.
    for (int i = 0; i < n; ++i) {
        const QRectF cell(plot.left() + i * bandWidth, table.top(), bandWidth, row);
        drawText(env, cell, categoryLabel(env, g.plots.value(0), i, g.x), font, color, Qt::AlignCenter);
        if (dt.verticalBorder) {
            env.p->setPen(border);
            env.p->drawLine(cell.topLeft(), QPointF(cell.left(), table.bottom()));
        }
    }
    for (int r = 0; r < members.size(); ++r) {
        const Series &series = env.m->series.at(members.at(r));
        const qreal top = table.top() + row * (r + 1);
        if (dt.horizontalBorder) {
            env.p->setPen(border);
            env.p->drawLine(QPointF(table.left(), top), QPointF(table.right(), top));
        }
        for (int i = 0; i < n; ++i) {
            const double v = valueAt(series, i);
            const QString text = std::isfinite(v) ? env.format(v, series.valueFormat) : QString();
            drawText(env, QRectF(plot.left() + i * bandWidth, top, bandWidth, row), text, font, color, Qt::AlignCenter);
        }
        // The name column, left of the plot, with the series' key.
        const QRectF name(table.left(), top, plot.left() - table.left(), row);
        if (dt.legendKeys) {
            env.p->fillRect(QRectF(name.left() + env.pt(3), name.center().y() - env.pt(3), env.pt(6), env.pt(6)), seriesColor(*env.m, members.at(r)));
        }
        drawText(env, name.adjusted(dt.legendKeys ? env.pt(12) : env.pt(3), 0, -env.pt(3), 0), series.name, font, color, Qt::AlignLeft | Qt::AlignVCenter);
    }
    if (dt.outline) {
        env.p->setPen(border);
        env.p->setBrush(Qt::NoBrush);
        env.p->drawRect(table);
    }
    env.p->restore();
}

} // namespace QindaOffice::Chart::Paint
