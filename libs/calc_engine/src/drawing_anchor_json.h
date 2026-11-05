// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "drawing_anchor.h"
#include <QJsonObject>

namespace QindaOffice::Calc {
// The existing flattened recovery keys of pictures/shapes/charts. Callers
// add their own content fields. Missing keys use the caller's defaults, so
// legacy charts retain 480x320 while pictures can use decoded natural size.
[[nodiscard]] QJsonObject drawingAnchorToJson(const DrawingAnchor &anchor);
[[nodiscard]] DrawingAnchor drawingAnchorFromJson(const QJsonObject &object,
                                                  const DrawingAnchor &defaults = {});
} // namespace QindaOffice::Calc
