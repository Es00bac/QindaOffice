// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_print_internal.h"
#include "image_geometry.h"
#include "image_paint.h"
#include <QImage>
#include <QScopeGuard>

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

void paintPagePictures(const Canvas &canvas, const PrintContext &ctx, qsizetype index,
                       const QList<Line> &rows, const QList<Line> &cols,
                       const QList<qreal> &ys, const QList<qreal> &xs,
                       qsizetype titleRows, qsizetype titleCols)
{
    if (index < 0 || index >= ctx.book->images.size()) return;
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
    const auto restore = qScopeGuard([&] { canvas.p->restore(); });
    canvas.p->setClipRect(canvas.rect(body), Qt::IntersectClip);
    const auto &spec = ctx.book->images.at(index);
    if (spec.sheet != ctx.sheet || !spec.isValid() || spec.hidden || !spec.printable) return;
    QImage image = QImage::fromData(*spec.bytes);
    if (image.isNull()) return;
    const QRectF frame = CalcEng::imageFrame(spec, sheet, image.size(), filtered);
    const QRectF points(body.topLeft() + (frame.topLeft() - pageStart) * scale, frame.size() * scale);
    if (!CalcEng::imagePaintBounds(spec, points).intersects(body)) return;
    if (ctx.setup->blackAndWhite) image = monochromePicture(std::move(image));
    CalcEng::paintImage(*canvas.p, spec, canvas.rect(points), image);
}
} // namespace QindaOffice::Apps::QindaCalc::PrintDetail
