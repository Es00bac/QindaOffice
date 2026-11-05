// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "chart_doc.h"
namespace QindaOffice::Chart::Ex {
// Shared native-axis edit dispatch; absent axes return false, without mutation.
bool axisNumber(Ooxml::XmlElement &root, AxisRole role, const QString &attribute, std::optional<double> value);
bool axisTitle(Ooxml::XmlElement &root, AxisRole role, const QString &text);
bool axisVisible(Ooxml::XmlElement &root, AxisRole role, bool visible);
bool axisGridlines(Ooxml::XmlElement &root, AxisRole role, bool major, bool minor);
bool axisFormat(Ooxml::XmlElement &root, AxisRole role, const QString &code, bool linked);
} // namespace QindaOffice::Chart::Ex
