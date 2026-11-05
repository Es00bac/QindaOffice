// SPDX-License-Identifier: GPL-3.0-or-later
#include "spreadsheet_item.h"
#include "spreadsheet_document.h"
#include "drawing_order.h"
namespace QindaOffice::Apps::QindaCalc {
void SpreadsheetItem::paintDrawings(QPainter &painter)
{
    if (!m_document) return;
    const auto order = CalcEng::orderedDrawings(*m_document->workbook(), sheetIndex());
    // Document surfaces follow one shared stack. Selection affordances remain
    // above every surface, even when the selected object is behind another.
    for (const auto &object : order) {
        switch (object.kind) {
        case CalcEng::DrawingObject::Kind::Picture: paintImages(painter, object.index, false); break;
        case CalcEng::DrawingObject::Kind::Chart: paintCharts(painter, object.index, false); break;
        case CalcEng::DrawingObject::Kind::Shape: paintShapes(painter, object.index, false); break;
        case CalcEng::DrawingObject::Kind::Selector: paintSelectors(painter, object.index, false); break;
        }
    }
    paintImages(painter, m_document->pictureIndex(m_selectedPicture), true);
    paintShapes(painter, m_document->shapeIndex(m_selectedShape), true);
    paintCharts(painter, m_selectedChart, true);
    paintSelectors(painter, selectorIndex(m_selectedSelector), true);
}
bool SpreadsheetItem::drawingPress(const QPointF &point, Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    if (!m_document) return false;
    int shapeHandle = -1, pictureHandle = -1, chartHandle = -1, selectorHandle = -1;
    const auto selector = selectorHit(point, &selectorHandle);
    const auto shape = shapeHit(point, &shapeHandle), picture = pictureHit(point, &pictureHandle);
    const int chart = chartHit(point, &chartHandle);
    if (selectorHandle >= 0) return selectorPress(point, button, modifiers);
    if (shapeHandle >= 0) return shapePress(point, button);
    if (pictureHandle >= 0) return picturePress(point, button);
    if (chartHandle >= 0) return chartPress(point, button);
    const auto order = CalcEng::orderedDrawings(*m_document->workbook(), sheetIndex());
    for (auto object = order.crbegin(); object != order.crend(); ++object) {
        switch (object->kind) {
        case CalcEng::DrawingObject::Kind::Selector:
            if (object->anchor->id == selector) return selectorPress(point, button, modifiers);
            break;
        case CalcEng::DrawingObject::Kind::Shape:
            if (object->anchor->id == shape) return shapePress(point, button);
            break;
        case CalcEng::DrawingObject::Kind::Picture:
            if (object->anchor->id == picture) return picturePress(point, button);
            break;
        case CalcEng::DrawingObject::Kind::Chart:
            if (object->index == chart) return chartPress(point, button);
            break;
        }
    }
    selectShape({}); selectPicture({}); selectChart(-1); selectSelector({});
    return false;
}
}
