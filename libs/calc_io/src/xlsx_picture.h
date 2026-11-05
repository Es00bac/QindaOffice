// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "image_spec.h"
#include "ooxml_xml.h"

namespace QindaOffice::Calc { class Sheet; }
namespace QindaOffice::Calc::IO {
// Only a direct picture of a supported top-level anchor is modelled. Groups,
// AlternateContent and linked-only pictures remain owned by the carry path.
QString readPictureAnchor(const Ooxml::XmlElement &anchor, const Sheet &sheet, ImageSpec *image);
QByteArray pictureAnchorXml(const QString &rid, quint32 shapeId, const ImageSpec &image, const QRectF &frame);
// Keep the source picture's unknown styling, effects and relationship-bearing
// extensions, overlaying only the fields this model owns. Both trees are private.
void mergePictureProperties(Ooxml::XmlElement &source, const Ooxml::XmlElement &written, bool geometryChanged);
} // namespace QindaOffice::Calc::IO
