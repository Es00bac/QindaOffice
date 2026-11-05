// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "drawing_anchor.h"
#include "ooxml_xml.h"
namespace QindaOffice::Calc { class Sheet; }
namespace QindaOffice::Calc::IO {
// Direct xdr geometry only: nested object transforms never replace the anchor.
// Leaves target unchanged when geometry is invalid. Callers own object metadata.
bool readDrawingAnchor(const Ooxml::XmlElement &xml, const Sheet &sheet, DrawingAnchor *target, bool allowLine = false);
// Geometry/client-data shell. Callers insert one drawing object before clientData.
Ooxml::XmlElementPtr drawingAnchorShell(const DrawingAnchor &anchor, const QRectF &frame);
// Update only protection/printing, preserving marker geometry and unknown flags.
void updateDrawingAnchorFlags(Ooxml::XmlElement &xml, const DrawingAnchor &anchor);
// Replace geometry through MC branches, retaining their objects and attributes.
void updateDrawingAnchor(Ooxml::XmlElement &xml, const DrawingAnchor &anchor, const QRectF &frame);
}
