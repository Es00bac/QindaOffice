// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_print_internal.h"
#include "selector_paint.h"
#include "drawing_geometry.h"
#include "calc_drawing_gesture.h"
#include <QImage>
#include <QScopeGuard>
namespace QindaOffice::Apps::QindaCalc::PrintDetail {
void paintPageSelectors(const Canvas &canvas, const PrintContext &ctx, qsizetype index,
                        const QList<Line> &rows, const QList<Line> &cols,
                        const QList<qreal> &ys, const QList<qreal> &xs,
                        qsizetype titleRows, qsizetype titleCols)
{
    if (!ctx.selectorPresentations || index < 0 || index >= ctx.book->selectorViews.size()
        || ctx.setup->draft || rows.size() <= titleRows || cols.size() <= titleCols) return;
    const auto &view = ctx.book->selectorViews.at(index);
    if (view.sheet != ctx.sheet || view.hidden || !view.printable) return;
    const auto &sheet = ctx.book->sheetAt(ctx.sheet); const auto filtered = sheet.filteredOutRows();
    const qreal scale = kPxToPt * ctx.scale;
    const QRectF body(xs.at(titleCols), ys.at(titleRows), xs.last() + cols.last().sizePt - xs.at(titleCols), ys.last() + rows.last().sizePt - ys.at(titleRows));
    const QPointF pageStart(Calc::imageAxisPosition(sheet, cols.at(titleCols).index, false, filtered), Calc::imageAxisPosition(sheet, rows.at(titleRows).index, true, filtered));
    const auto logical = Calc::drawingFrame(view, sheet, {}, filtered);
    const auto frame = canvas.rect(QRectF(body.topLeft() + (logical.topLeft() - pageStart) * scale, logical.size() * scale));
    const auto bounds = drawingTurn(frame, view.rotation).mapRect(frame).intersected(canvas.rect(body));
    if (bounds.isEmpty()) return;
    const auto layout = ctx.selectorPresentations->value(view.id);
    canvas.p->save(); const auto restore = qScopeGuard([&] { canvas.p->restore(); });
    canvas.p->setClipRect(canvas.rect(body), Qt::IntersectClip);
    if (!ctx.setup->blackAndWhite) Calc::paintSelector(*canvas.p, view, layout, frame);
    else {
        const auto area = bounds.toAlignedRect(); auto size = area.size();
        if (size.width() > 4096 || size.height() > 4096) size.scale(QSize(4096, 4096), Qt::KeepAspectRatio);
        QImage raster(size, QImage::Format_ARGB32_Premultiplied); if (raster.isNull()) return;
        raster.fill(Qt::transparent); QPainter painter(&raster);
        painter.scale(qreal(size.width()) / area.width(), qreal(size.height()) / area.height()); painter.translate(-area.topLeft());
        Calc::paintSelector(painter, view, layout, frame); painter.end();
        canvas.p->drawImage(area, monochromePicture(std::move(raster)));
    }
}
}
