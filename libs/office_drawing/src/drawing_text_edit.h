// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ooxml_xml.h"
#include <QVariantMap>
namespace QindaOffice::Drawing::Edit {
QString plainText(const Ooxml::XmlElement &body);
// Preserve native run/paragraph properties, including theme references and
// unmodelled extensions. Offsets use QString/Qt text editor UTF-16 positions.
void replaceText(Ooxml::XmlElement &body, const QString &text);
void formatText(Ooxml::XmlElement &body, const QVariantMap &changes, int start = 0, int end = -1);
}
