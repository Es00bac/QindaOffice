// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "chart_spec.h"
namespace QindaOffice::Calc { class Sheet; }
namespace QindaOffice::Calc::IO {
struct ChartAnchorView {
    const Ooxml::XmlElement *anchor = nullptr;
    const Ooxml::XmlElement *frame = nullptr;
    const Ooxml::XmlElement *chart = nullptr;
    explicit operator bool() const { return anchor && frame && chart; }
};
// Recognizes direct charts and their markup-compatibility alternatives only.
// Groups are opaque; a fallback picture never becomes a second object.
ChartAnchorView findChartAnchor(const Ooxml::XmlElement &element);
void updateChartAnchorProperties(Ooxml::XmlElement &element, const DrawingAnchor &anchor);
QString readChartAnchor(const Ooxml::XmlElement &element, const Sheet &sheet, ChartSpec *chart);
}
