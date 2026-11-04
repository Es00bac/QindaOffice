// SPDX-License-Identifier: GPL-3.0-or-later
// Surface plots of the painter (chart_paint_internal.h; M105, D-122): the
// grid of the series (rows) and categories (columns) as Excel's contour
// view — coloured value bands between the value axis' major ticks, or only
// the band boundaries for the wireframe variant. A 3-D surface is drawn as
// this contour view: there is no 3-D renderer (documented in chart_paint.h).

#include "chart_paint_internal.h"

#include <cmath>

namespace QindaOffice::Chart::Paint {

namespace {

// The band index of `v` among the scale's major ticks (0-based, clamped).
int bandOf(const QList<double> &ticks, double v)
{
    int band = 0;
    for (int i = 1; i + 1 < ticks.size(); ++i) {
        if (v >= ticks.at(i)) {
            band = i;
        }
    }
    return band;
}

double interpolate(const QList<QList<double>> &z, double r, double c)
{
    const int rows = int(z.size());
    const int cols = int(z.first().size());
    const int r0 = qBound(0, int(std::floor(r)), rows - 1);
    const int c0 = qBound(0, int(std::floor(c)), cols - 1);
    const int r1 = qMin(rows - 1, r0 + 1);
    const int c1 = qMin(cols - 1, c0 + 1);
    const double fr = r - r0;
    const double fc = c - c0;
    const double a = z.at(r0).at(c0);
    const double b = z.at(r0).at(c1);
    const double c2 = z.at(r1).at(c0);
    const double d = z.at(r1).at(c1);
    return a * (1 - fr) * (1 - fc) + b * (1 - fr) * fc + c2 * fr * (1 - fc) + d * fr * fc;
}

} // namespace

void paintSurface(const Env &env, int plotIndex, const QRectF &area)
{
    const Model &m = *env.m;
    const Plot &pl = m.plots.at(plotIndex);
    const QList<int> members = m.seriesOfPlot(plotIndex);
    int cols = 0;
    for (const int s : members) {
        cols = qMax(cols, m.series.at(s).pointCount());
    }
    const int rows = int(members.size());
    if (rows < 2 || cols < 2) {
        return;
    }
    QList<QList<double>> z(rows, QList<double>(cols, 0.0));
    double lo = 0;
    double hi = 0;
    bool first = true;
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            const double v = valueAt(m.series.at(members.at(r)), c);
            z[r][c] = std::isfinite(v) ? v : 0.0;
            lo = first ? z.at(r).at(c) : qMin(lo, z.at(r).at(c));
            hi = first ? z.at(r).at(c) : qMax(hi, z.at(r).at(c));
            first = false;
        }
    }
    const Axis *valueAxis = m.valueAxisOf(plotIndex);
    Axis fallback;
    const Scale scale = makeScale(lo, hi, valueAxis != nullptr ? *valueAxis : fallback, 200, false);
    const QList<double> ticks = scale.majorTicks();
    const QFont font = env.font(valueAxis != nullptr ? valueAxis->text : TextStyle(), 10);
    const qreal leftRoom = [&] {
        qreal w = 0;
        for (const int s : members) {
            w = qMax(w, textSize(m.series.at(s).name, font).width());
        }
        return w + env.pt(8);
    }();
    const qreal bottomRoom = textSize(QStringLiteral("Mg"), font).height() + env.pt(6);
    const QRectF plot(area.left() + leftRoom, area.top() + env.pt(4), area.width() - leftRoom - env.pt(8), area.height() - bottomRoom - env.pt(6));
    if (plot.width() <= 4 || plot.height() <= 4) {
        return;
    }
    const auto bandColor = [&](int band) {
        return band < pl.bandColors.size() && pl.bandColors.at(band).isValid() ? pl.bandColors.at(band) : automaticSeriesColor(m, band);
    };
    // Sub-cells: twelve steps per grid cell give smooth band edges.
    constexpr int kSteps = 12;
    const int subRows = (rows - 1) * kSteps;
    const int subCols = (cols - 1) * kSteps;
    const qreal cellW = plot.width() / subCols;
    const qreal cellH = plot.height() / subRows;
    env.p->save();
    env.p->setClipRect(plot.adjusted(-1, -1, 1, 1), Qt::IntersectClip);
    QList<QList<int>> bands(subRows, QList<int>(subCols, 0));
    for (int i = 0; i < subRows; ++i) {
        for (int j = 0; j < subCols; ++j) {
            const double v = interpolate(z, (i + 0.5) / kSteps, (j + 0.5) / kSteps);
            bands[i][j] = bandOf(ticks, v);
            if (!pl.wireframe) {
                // Series run from front (bottom) to back (top).
                const QRectF cell(plot.left() + j * cellW, plot.bottom() - (i + 1) * cellH, cellW + 0.6, cellH + 0.6);
                env.p->fillRect(cell, bandColor(bands.at(i).at(j)));
            }
        }
    }
    // Band boundaries: a line wherever neighbouring sub-cells differ.
    env.p->setPen(QPen(pl.wireframe ? QColor(0x40, 0x40, 0x40) : QColor(255, 255, 255, 90), env.pt(pl.wireframe ? 0.9 : 0.5)));
    for (int i = 0; i < subRows; ++i) {
        for (int j = 0; j < subCols; ++j) {
            const qreal x = plot.left() + j * cellW;
            const qreal y = plot.bottom() - (i + 1) * cellH;
            if (j + 1 < subCols && bands.at(i).at(j) != bands.at(i).at(j + 1)) {
                env.p->drawLine(QPointF(x + cellW, y), QPointF(x + cellW, y + cellH));
            }
            if (i + 1 < subRows && bands.at(i).at(j) != bands.at(i + 1).at(j)) {
                env.p->drawLine(QPointF(x, y), QPointF(x + cellW, y));
            }
        }
    }
    env.p->restore();
    env.p->save();
    env.p->setPen(QPen(kAxisLine, env.pt(0.75)));
    env.p->setBrush(Qt::NoBrush);
    env.p->drawRect(plot);
    env.p->restore();
    // Category labels along the bottom, series names up the left.
    const QColor ink = env.textColor(valueAxis != nullptr ? valueAxis->text : TextStyle());
    const int skip = qMax(1, int(std::ceil(cols / qMax(1.0, plot.width() / env.pt(36)))));
    for (int c = 0; c < cols; c += skip) {
        const qreal x = plot.left() + double(c) / (cols - 1) * plot.width();
        const QString text = categoryLabel(env, plotIndex, c, m.categoryAxisOf(plotIndex));
        const QSizeF size = textSize(text, font);
        drawText(env, QRectF(x - size.width() / 2, plot.bottom() + env.pt(3), size.width(), size.height()), text, font, ink, Qt::AlignCenter);
    }
    for (int r = 0; r < rows; ++r) {
        const qreal y = plot.bottom() - double(r) / (rows - 1) * plot.height();
        const QString text = m.series.at(members.at(r)).name;
        const QSizeF size = textSize(text, font);
        drawText(env, QRectF(plot.left() - env.pt(4) - size.width(), y - size.height() / 2, size.width(), size.height()), text, font, ink, Qt::AlignRight | Qt::AlignVCenter);
    }
}

} // namespace QindaOffice::Chart::Paint
