// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "chart_paint.h"
#include <QByteArray>
#include <QSizeF>
namespace QindaOffice::Chart {
// Compatibility image rendered by the shared chart painter. Requires an
// existing QGuiApplication for font access. Returns empty with a reason when
// unavailable or invalid; never substitutes an empty/placeholder image.
// Raster memory is bounded to 4096 x 4096 pixels; the logical aspect is kept.
[[nodiscard]] QByteArray snapshotPng(const Model &, const QSizeF &logicalSize,
                                    const PaintOptions &options = {}, QString *error = nullptr);
}
