// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ooxml_xml.h"
#include "pivot.h"

namespace QindaOffice::Calc::IO {
// Cache-index member scopes are native rule identity. Unsupported area modes
// return false so the enclosing cache retains the source package unchanged.
bool readPivotCalculatedItems(const Ooxml::XmlElement &root, PivotCache &cache, QString *problem);
[[nodiscard]] QByteArray pivotCalculatedItemsXml(const PivotCache &cache);
} // namespace QindaOffice::Calc::IO
