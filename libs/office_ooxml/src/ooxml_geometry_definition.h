// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ooxml_geometry.h"
#include "ooxml_xml.h"
namespace QindaOffice::Ooxml::Geometry {
// Immutable preset/custom definitions, borrowed synchronously; no mutation.
Outline definitionOutline(const XmlElement &, const QRectF &, const Adjustments & = {});
}
