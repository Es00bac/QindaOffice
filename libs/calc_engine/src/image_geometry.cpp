// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_geometry.h"
#include "sheet.h"
#include <cmath>

namespace QindaOffice::Calc {

qreal imageAxisPosition(const Sheet &sheet, int index, bool vertical, const QSet<qint32> &filtered)
{
    const qreal normal = vertical ? sheet.rowHeight(-1) : sheet.standardColumnWidth();
    qreal position = index * normal;
    const auto &sizes = vertical ? sheet.rowHeights() : sheet.columnWidths();
    for (auto it = sizes.cbegin(); it != sizes.cend(); ++it)
        if (it.key() >= 0 && it.key() < index) position += it.value() - normal;
    const auto &outline = vertical ? sheet.outline().rows : sheet.outline().cols;
    for (auto it = outline.cbegin(); it != outline.cend(); ++it)
        if (it.key() >= 0 && it.key() < index && it->hidden) position -= sizes.value(it.key(), normal);
    if (vertical) for (const int row : filtered)
        if (row >= 0 && row < index && !sheet.isRowHidden(row)) position -= sizes.value(row, normal);
    return position;
}

QRectF drawingFrame(const DrawingAnchor &image, const Sheet &sheet, const QSizeF &natural, const QSet<qint32> &filtered)
{
    const QPointF start = image.placement == DrawingAnchor::Placement::Free
        ? QPointF(image.absoluteX, image.absoluteY)
        : QPointF(imageAxisPosition(sheet, image.anchorCol, false, filtered) + image.offsetX,
                  imageAxisPosition(sheet, image.anchorRow, true, filtered) + image.offsetY);
    if (image.placement == DrawingAnchor::Placement::MoveAndSize && image.endRow >= 0 && image.endCol >= 0) {
        const QPointF end(imageAxisPosition(sheet, image.endCol, false, filtered) + image.endOffsetX,
                          imageAxisPosition(sheet, image.endRow, true, filtered) + image.endOffsetY);
        return {start, QSizeF(qMax(0.0, end.x() - start.x()), qMax(0.0, end.y() - start.y()))};
    }
    return {start, QSizeF(image.widthPx > 0 ? image.widthPx : qMax(0.0, natural.width()),
                         image.heightPx > 0 ? image.heightPx : qMax(0.0, natural.height()))};
}

bool setDrawingFrame(DrawingAnchor &image, const Sheet &sheet, const QRectF &frame, const QSet<qint32> &filtered, bool allowLine)
{
    if (!std::isfinite(frame.x()) || !std::isfinite(frame.y()) || !std::isfinite(frame.width())
        || !std::isfinite(frame.height()) || frame.x() < 0 || frame.y() < 0 || frame.width() < 0 || frame.height() < 0
        || (frame.width() == 0 && frame.height() == 0) || (!allowLine && (frame.width() == 0 || frame.height() == 0)))
        return false;
    constexpr int rows = 1048576, cols = 16384;
    if (frame.right() > imageAxisPosition(sheet, cols, false, filtered)
        || frame.bottom() > imageAxisPosition(sheet, rows, true, filtered)) return false;
    const auto marker = [&](qreal pos, bool vertical, int *index, qreal *offset) {
        int low = 0, high = (vertical ? rows : cols) - 1;
        while (low < high) {
            const int mid = low + (high - low + 1) / 2;
            if (imageAxisPosition(sheet, mid, vertical, filtered) <= pos) low = mid;
            else high = mid - 1;
        }
        *index = low;
        *offset = pos - imageAxisPosition(sheet, low, vertical, filtered);
    };
    marker(frame.left(), false, &image.anchorCol, &image.offsetX);
    marker(frame.top(), true, &image.anchorRow, &image.offsetY);
    marker(frame.right(), false, &image.endCol, &image.endOffsetX);
    marker(frame.bottom(), true, &image.endRow, &image.endOffsetY);
    image.absoluteX = frame.x(); image.absoluteY = frame.y();
    image.widthPx = frame.width(); image.heightPx = frame.height();
    return true;
}
} // namespace QindaOffice::Calc
