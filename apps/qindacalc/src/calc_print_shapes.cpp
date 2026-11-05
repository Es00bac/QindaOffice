// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_print_internal.h"
#include "drawing_geometry.h"
#include "shape_paint.h"
#include <QImage>
#include <QScopeGuard>
namespace QindaOffice::Apps::QindaCalc::PrintDetail {
void paintPageShapes(const Canvas &canvas, const PrintContext &ctx, qsizetype index,
                     const QList<Line> &rows, const QList<Line> &cols,
                     const QList<qreal> &ys, const QList<qreal> &xs,
                     qsizetype titleRows, qsizetype titleCols)
{
    if (index < 0 || index >= ctx.book->shapes.size()) return;
    if (ctx.setup->draft || rows.size() <= titleRows || cols.size() <= titleCols) return;
    const auto &sheet = ctx.book->sheetAt(ctx.sheet); const auto filtered = sheet.filteredOutRows();
    const qreal scale = kPxToPt * ctx.scale;
    const QRectF body(xs.at(titleCols), ys.at(titleRows), xs.last() + cols.last().sizePt - xs.at(titleCols),
                      ys.last() + rows.last().sizePt - ys.at(titleRows));
    const QPointF pageStart(CalcEng::imageAxisPosition(sheet, cols.at(titleCols).index, false, filtered),
                            CalcEng::imageAxisPosition(sheet, rows.at(titleRows).index, true, filtered));
    canvas.p->save();
    const auto restore = qScopeGuard([&] { canvas.p->restore(); });
    canvas.p->setClipRect(canvas.rect(body), Qt::IntersectClip);
    const auto &shape = ctx.book->shapes.at(index);
    if (shape.sheet != ctx.sheet || !shape.isValid() || shape.hidden || !shape.printable) return;
    const auto logical = CalcEng::drawingFrame(shape, sheet, {}, filtered);
    const QRectF points(body.topLeft() + (logical.topLeft() - pageStart) * scale, logical.size() * scale);
    const auto frame = canvas.rect(points); const qreal units = ctx.scale * canvas.dpp;
    const auto bounds = CalcEng::shapePaintBounds(shape, frame, ctx.drawingTheme, units).intersected(canvas.rect(body));
    if (bounds.isEmpty()) return;
    if (!ctx.setup->blackAndWhite) CalcEng::paintShape(*canvas.p, shape, frame, ctx.drawingTheme, units);
    else {
        // Rasterize only the visible part on this page. Preserve alpha so
        // unfilled shapes and text boxes do not cover the underlying cells.
        const auto area = bounds.toAlignedRect(); QImage image(area.size(), QImage::Format_ARGB32_Premultiplied);
        if (image.isNull()) return;
        image.fill(Qt::transparent); QPainter raster(&image); raster.translate(-area.topLeft());
        CalcEng::paintShape(raster, shape, frame, ctx.drawingTheme, units); raster.end();
        canvas.p->drawImage(area.topLeft(), monochromePicture(std::move(image)));
    }
}
}
