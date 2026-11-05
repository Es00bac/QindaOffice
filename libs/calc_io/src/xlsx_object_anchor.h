// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "drawing_anchor.h"
#include "ooxml_xml.h"
namespace QindaOffice::Calc { class Sheet; }
namespace QindaOffice::Calc::IO {
bool readObjectAnchor(const Ooxml::XmlElement &, const Ooxml::XmlElement &object, const Sheet &, DrawingAnchor *);
// The object is private to the caller. Unknown properties/children survive;
// only identity, metadata and modeled transform/locking fields are overlaid.
Ooxml::XmlElementPtr objectAnchor(const DrawingAnchor &, const QRectF &, Ooxml::XmlElementPtr object, quint32 nativeId);
}
