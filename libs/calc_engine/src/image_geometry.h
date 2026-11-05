// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "drawing_geometry.h"
#include "image_spec.h"
namespace QindaOffice::Calc {
// Source-compatible picture adapters over shared drawing geometry.
inline QRectF imageFrame(const ImageSpec &image, const Sheet &sheet,
                         const QSizeF &natural = {}, const QSet<qint32> &filtered = {})
{ return drawingFrame(image, sheet, natural, filtered); }
inline bool setImageFrame(ImageSpec &image, const Sheet &sheet, const QRectF &frame,
                           const QSet<qint32> &filtered = {})
{ return setDrawingFrame(image, sheet, frame, filtered); }
} // namespace QindaOffice::Calc
