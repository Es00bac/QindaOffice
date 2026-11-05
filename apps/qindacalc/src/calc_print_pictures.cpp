// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_print_internal.h"
#include "image_geometry.h"
#include "image_paint.h"
#include <QImage>

namespace QindaOffice::Apps::QindaCalc::PrintDetail {
QImage monochromePicture(QImage image)
{
    // Grayscale8 discards alpha: transparent logos would gain a black
    // rectangle on paper. Keep unpremultiplied RGB and the source mask.
    image = image.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < image.height(); ++y) {
        auto *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const QRgb pixel = line[x]; const int gray = qGray(pixel);
            line[x] = qRgba(gray, gray, gray, qAlpha(pixel));
        }
    }
    return image;
}

void paintPagePictures(const Canvas &canvas, const PrintContext &ctx,
                       const QList<Line> &rows, const QList<Line> &cols,
                       const QList<qreal> &ys, const QList<qreal> &xs,
                       qsizetype titleRows, qsizetype titleCols)
{
    if (ctx.setup->draft || rows.size() <= titleRows || cols.size() <= titleCols) return;
    const auto &sheet = ctx.book->sheetAt(ctx.sheet);
    const auto filtered = sheet.filteredOutRows();
    const qreal scale = kPxToPt * ctx.scale;
    const QRectF body(xs.at(titleCols), ys.at(titleRows),
                      xs.last() + cols.last().sizePt - xs.at(titleCols),
                      ys.last() + rows.last().sizePt - ys.at(titleRows));
    const QPointF pageStart(CalcEng::imageAxisPosition(sheet, cols.at(titleCols).index, false, filtered),
                            CalcEng::imageAxisPosition(sheet, rows.at(titleRows).index, true, filtered));
    canvas.p->save();
    canvas.p->setClipRect(canvas.rect(body), Qt::IntersectClip);
    for (const auto &spec : ctx.book->images) {
        if (spec.sheet != ctx.sheet || !spec.isValid() || spec.hidden || !spec.printable) continue;
        QImage image = QImage::fromData(*spec.bytes);
        if (image.isNull()) continue;
        const QRectF frame = CalcEng::imageFrame(spec, sheet, image.size(), filtered);
        const QRectF points(body.topLeft() + (frame.topLeft() - pageStart) * scale, frame.size() * scale);
        if (!CalcEng::imagePaintBounds(spec, points).intersects(body)) continue;
        if (ctx.setup->blackAndWhite) image = monochromePicture(std::move(image));
        CalcEng::paintImage(*canvas.p, spec, canvas.rect(points), image);
    }
    canvas.p->restore();
}
} // namespace QindaOffice::Apps::QindaCalc::PrintDetail
