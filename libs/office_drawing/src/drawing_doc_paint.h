// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QRectF>
class QPainter;
namespace QindaOffice::Drawing {
struct Look;
// Native text rectangle in points, before body insets. Hosts apply rotation
// separately from geometry-only mirror transforms; borrowed arguments live
// for this synchronous paint call. Includes native shrink-to-fit behavior.
void paintNativeText(QPainter *, const QRectF &, const Look &);
}
