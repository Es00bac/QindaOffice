// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "image_spec.h"
class QImage;
class QPainter;
namespace QindaOffice::Calc {
QRectF imagePaintBounds(const ImageSpec &spec, const QRectF &frame);
// Shared screen/print painter; frame is the unrotated destination rectangle.
// Negative crops extend the source with transparent pixels, without allocating
// a resampled copy of the original image. The caller owns decoding and clipping.
void paintImage(QPainter &painter, const ImageSpec &spec, const QRectF &frame, const QImage &image);
} // namespace QindaOffice::Calc
