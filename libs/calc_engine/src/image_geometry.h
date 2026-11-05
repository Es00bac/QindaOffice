// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "image_spec.h"
#include <QRectF>
#include <QSet>

namespace QindaOffice::Calc {
class Sheet;

// Worksheet pixels at 96 dpi. Sparse dimensions and hidden lines are
// respected without walking the empty grid. Supply the caller's cached
// filtered rows (screen, printing); file geometry uses manual hiding only.
qreal imageAxisPosition(const Sheet &sheet, int index, bool vertical,
                        const QSet<qint32> &filtered = {});
QRectF imageFrame(const ImageSpec &image, const Sheet &sheet,
                  const QSizeF &natural = {}, const QSet<qint32> &filtered = {});
// Normalize a finite positive frame to the current placement's markers.
// Returns false without changing image if it lies outside the worksheet.
bool setImageFrame(ImageSpec &image, const Sheet &sheet, const QRectF &frame,
                    const QSet<qint32> &filtered = {});
} // namespace QindaOffice::Calc
