// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "drawing_anchor.h"
#include <QRectF>
#include <QSet>

namespace QindaOffice::Calc {
class Sheet;

// Worksheet pixels at 96 dpi. Sparse dimensions and hidden lines are
// respected without walking the empty grid. Supply the caller's cached
// filtered rows (screen, printing); file geometry uses manual hiding only.
qreal imageAxisPosition(const Sheet &sheet, int index, bool vertical,
                        const QSet<qint32> &filtered = {});
QRectF drawingFrame(const DrawingAnchor &image, const Sheet &sheet,
                  const QSizeF &natural = {}, const QSet<qint32> &filtered = {});
// Normalize a finite frame to the current placement's markers. Ordinary
// objects need positive extents; allowLine accepts a zero-width/height line.
// Returns false without changing image if it lies outside the worksheet.
bool setDrawingFrame(DrawingAnchor &image, const Sheet &sheet, const QRectF &frame,
                    const QSet<qint32> &filtered = {}, bool allowLine = false);
} // namespace QindaOffice::Calc
