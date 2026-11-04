// SPDX-License-Identifier: GPL-3.0-or-later
// Charts share the live-data DrawingML painter with the grid (D-135).
// Page clipping is in sheet coordinates: a chart crossing a page break
// continues on the next page even when its anchor is on the previous one.
#include "calc_print_internal.h"

#include "chart_data.h"
#include "chart_paint.h"
#include "number_format.h"

#include <QImage>

namespace QindaOffice::Apps::QindaCalc::PrintDetail {

void paintPrintChart(const Canvas &canvas, const PrintContext &ctx, const CalcEng::ChartSpec &spec, const QRectF &points)
{
    const auto model = CalcEng::chartModel(spec, *ctx.book);
    Chart::PaintOptions options;
    options.surface = Qt::white;
    options.formatter = [](double value, const QString &code) {
        return CalcEng::formatWithCode(CalcEng::Value(value), code.isEmpty() ? QStringLiteral("General") : code).text;
    };
    const QRectF device = canvas.rect(points);
    if (ctx.setup->blackAndWhite) {
        // Colour output stays vector. Only the explicit monochrome option needs
        // a bounded offscreen surface, since DrawingML fills can be gradients.
        QSize size = device.size().toSize().expandedTo(QSize(1, 1));
        if (size.width() > 4096 || size.height() > 4096) {
            size.scale(QSize(4096, 4096), Qt::KeepAspectRatio);
        }
        QImage raster(size, QImage::Format_RGB32);
        raster.fill(Qt::white);
        QPainter painter(&raster);
        options.pointScale = ctx.scale * canvas.dpp * size.height() / device.height();
        Chart::paint(&painter, QRectF(QPointF(), size), model, options);
        painter.end();
        canvas.p->drawImage(device, raster.convertToFormat(QImage::Format_Grayscale8));
    } else {
        options.pointScale = ctx.scale * canvas.dpp;
        Chart::paint(canvas.p, device, model, options);
    }
}

void paintPageCharts(const Canvas &canvas, const PrintContext &ctx, const CalcEng::PrintPage &page,
                     const QList<Line> &rows, const QList<Line> &cols,
                     const QList<qreal> &ys, const QList<qreal> &xs,
                     qsizetype titleRows, qsizetype titleCols)
{
    if (ctx.setup->draft || rows.size() <= titleRows || cols.size() <= titleCols) {
        return;
    }
    const auto &sheet = ctx.book->sheetAt(ctx.sheet);
    // Geometry includes hidden and explicitly sized lines exactly as pagination does.
    const auto distance = [&](qint32 from, qint32 to, bool vertical) {
        const qint32 low = qMin(from, to);
        const qint32 high = qMax(from, to);
        const auto &sizes = vertical ? sheet.rowHeights() : sheet.columnWidths();
        const auto &hidden = vertical ? sheet.outline().rows : sheet.outline().cols;
        // A negative index has no explicit size and therefore returns the default.
        const qreal defaultSize = vertical ? sheet.rowHeight(-1) : sheet.columnWidth(-1);
        qreal pixels = (high - low) * defaultSize;
        for (const auto &[line, size] : sizes.asKeyValueRange()) {
            if (line >= low && line < high) {
                pixels += size - defaultSize;
            }
        }
        for (auto it = hidden.lowerBound(low); it != hidden.cend() && it.key() < high; ++it) {
            if (it->hidden) {
                pixels -= sizes.value(it.key(), defaultSize);
            }
        }
        return pixels * (from <= to ? 1 : -1) * kPxToPt * ctx.scale;
    };
    const QRectF body(xs.at(titleCols), ys.at(titleRows),
                      xs.last() + cols.last().sizePt - xs.at(titleCols),
                      ys.last() + rows.last().sizePt - ys.at(titleRows));
    Q_UNUSED(page);
    canvas.p->save();
    canvas.p->setClipRect(canvas.rect(body), Qt::IntersectClip);
    for (const auto &chart : ctx.book->charts) {
        if (chart.sheet != ctx.sheet || chart.widthPx <= 0 || chart.heightPx <= 0) {
            continue;
        }
        const qreal x = body.left() + distance(cols.at(titleCols).index, chart.anchorCol, false)
            + chart.offsetX * kPxToPt * ctx.scale;
        const qreal y = body.top() + distance(rows.at(titleRows).index, chart.anchorRow, true)
            + chart.offsetY * kPxToPt * ctx.scale;
        const QRectF frame(x, y, chart.widthPx * kPxToPt * ctx.scale, chart.heightPx * kPxToPt * ctx.scale);
        if (frame.intersects(body)) {
            paintPrintChart(canvas, ctx, chart, frame);
        }
    }
    canvas.p->restore();
}

} // namespace QindaOffice::Apps::QindaCalc::PrintDetail
