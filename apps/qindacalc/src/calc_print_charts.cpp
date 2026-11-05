// SPDX-License-Identifier: GPL-3.0-or-later
// Charts share the live-data DrawingML painter with the grid (D-135).
// Page clipping is in sheet coordinates: a chart crossing a page break
// continues on the next page even when its anchor is on the previous one.
#include "calc_print_internal.h"

#include "chart_data.h"
#include "drawing_geometry.h"
#include "chart_paint.h"
#include "number_format.h"

#include <QImage>
#include <QScopeGuard>

namespace QindaOffice::Apps::QindaCalc::PrintDetail {

void paintPrintChart(const Canvas &canvas, const PrintContext &ctx, const CalcEng::ChartSpec &spec, const QRectF &points)
{
    if (spec.hidden || !spec.printable) return;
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

void paintPageCharts(const Canvas &canvas, const PrintContext &ctx, qsizetype index, const CalcEng::PrintPage &page,
                     const QList<Line> &rows, const QList<Line> &cols,
                     const QList<qreal> &ys, const QList<qreal> &xs,
                     qsizetype titleRows, qsizetype titleCols)
{
    if (index < 0 || index >= ctx.book->charts.size()) return;
    if (ctx.setup->draft || rows.size() <= titleRows || cols.size() <= titleCols) {
        return;
    }
    const auto &sheet = ctx.book->sheetAt(ctx.sheet);
    const auto filtered = sheet.filteredOutRows();
    const qreal scale = kPxToPt * ctx.scale;
    const QPointF pageStart(CalcEng::imageAxisPosition(sheet, cols.at(titleCols).index, false, filtered),
                            CalcEng::imageAxisPosition(sheet, rows.at(titleRows).index, true, filtered));
    const QRectF body(xs.at(titleCols), ys.at(titleRows),
                      xs.last() + cols.last().sizePt - xs.at(titleCols),
                      ys.last() + rows.last().sizePt - ys.at(titleRows));
    Q_UNUSED(page);
    canvas.p->save();
    const auto restore = qScopeGuard([&] { canvas.p->restore(); });
    canvas.p->setClipRect(canvas.rect(body), Qt::IntersectClip);
    const auto &chart = ctx.book->charts.at(index);
    if (chart.sheet != ctx.sheet || chart.hidden || !chart.printable) return;
    const QRectF pixels = CalcEng::drawingFrame(chart, sheet, {}, filtered);
    const QRectF frame(body.topLeft() + (pixels.topLeft() - pageStart) * scale, pixels.size() * scale);
    if (frame.intersects(body)) {
        paintPrintChart(canvas, ctx, chart, frame);
    }
}

} // namespace QindaOffice::Apps::QindaCalc::PrintDetail
