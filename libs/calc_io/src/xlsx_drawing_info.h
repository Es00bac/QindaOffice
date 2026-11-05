// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "drawing_info.h"
#include "ooxml_xml.h"
class QXmlStreamWriter;
namespace QindaOffice::Calc::IO {
[[nodiscard]] DrawingInfo readDrawingInfo(const Ooxml::XmlElement &object);
// Patch only accessibility attributes/flag, preserving all other attributes,
// hyperlink children and unknown extensions of this cNvPr.
void applyDrawingInfo(Ooxml::XmlElement &nonVisual, const DrawingInfo &info);
// First cNvPr of an object/anchor, never a nested group's member. Caller
// owns a mutable clone; returns false without changes when cNvPr is absent.
bool applyObjectDrawingInfo(Ooxml::XmlElement &object, const DrawingInfo &info);
void writeDrawingInfo(QXmlStreamWriter &writer, quint32 id, const QString &fallbackName, const DrawingInfo &info);
[[nodiscard]] QByteArray drawingInfoXml(quint32 id, const QString &fallbackName, const DrawingInfo &info);
} // namespace QindaOffice::Calc::IO
