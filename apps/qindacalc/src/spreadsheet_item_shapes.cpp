// SPDX-License-Identifier: GPL-3.0-or-later
#include "spreadsheet_item.h"
#include "drawing_order.h"
#include "spreadsheet_document.h"
#include "drawing_geometry.h"
#include "shape_paint.h"
#include "calc_drawing_gesture.h"
#include <QPainter>
#include <QBuffer>
#include "calc_drawing_theme.h"
#include "drawing_doc.h"
#include "ooxml_namespaces.h"
#include "ooxml_units.h"
#include <QPainterPathStroker>
#include <QTransform>
#include <cmath>
#include <numbers>

namespace QindaOffice::Apps::QindaCalc {

void SpreadsheetItem::selectShape(const QUuid &requested)
{
    QUuid id = requested;
    const int index = m_document ? m_document->shapeIndex(id) : -1;
    if (index < 0 || m_document->workbook()->shapes.at(index).sheet != sheetIndex()) id = {};
    if (!id.isNull()) { selectChart(-1); selectPicture({}); selectSelector({}); }
    if (m_selectedShape == id) return;
    m_shapeDrag = {}; m_selectedShape = id; emit selectedShapeChanged(); update();
}

void SpreadsheetItem::setEditingShape(const QUuid &id)
{
    if (m_editingShape == id) return;
    m_editingShape = id; update();
}

void SpreadsheetItem::invalidateShapes()
{
    if (!m_document || !activeSheet()) { selectShape({}); return; }
    const int selected = m_document->shapeIndex(m_selectedShape);
    if (selected < 0 || m_document->workbook()->shapes.at(selected).sheet != sheetIndex()) selectShape({});
    if (!m_shapeDrag.id.isNull()) {
        const int index = m_document->shapeIndex(m_shapeDrag.id);
        // A drag must never overwrite a concurrent edit, Undo or replacement.
        if (index < 0 || m_document->workbook()->shapes.at(index) != m_shapeDrag.before
            || activeSheet()->identity() != m_shapeDrag.sheetId
            || shapeGridRect(m_shapeDrag.before) != m_shapeDrag.original) m_shapeDrag = {};
    }
    update();
}

QRectF SpreadsheetItem::shapeGridRect(const CalcEng::ShapeSpec &spec) const
{
    const auto *sheet = activeSheet(); if (!sheet) return {};
    const auto filtered = sheet->filteredOutRows();
    const QRectF frame = CalcEng::drawingFrame(spec, *sheet, {}, filtered);
    const QPointF sheetAnchor(CalcEng::imageAxisPosition(*sheet, spec.anchorCol, false, filtered),
                              CalcEng::imageAxisPosition(*sheet, spec.anchorRow, true, filtered));
    return {cellRect({spec.anchorRow, spec.anchorCol}).topLeft() + (frame.topLeft() - sheetAnchor) * renderZoom(), frame.size() * renderZoom()};
}

QRectF SpreadsheetItem::shapeItemRect(const QUuid &id) const
{
    const int index = m_document ? m_document->shapeIndex(id) : -1;
    if (index < 0 || m_document->workbook()->shapes.at(index).sheet != sheetIndex()) return {};
    return (m_shapeDrag.id == id ? m_shapeDrag.live : shapeGridRect(m_document->workbook()->shapes.at(index)))
        .translated(headerWidth(), headerHeight());
}

QPointF SpreadsheetItem::shapeHandle(int handle) const
{
    const int index = m_document ? m_document->shapeIndex(m_selectedShape) : -1;
    if (index < 0) return {};
    const auto frame = shapeItemRect(m_selectedShape);
    const qreal rotation = m_shapeDrag.id == m_selectedShape ? m_shapeDrag.rotation : m_document->workbook()->shapes.at(index).rotation;
    return drawingTurn(frame, rotation).map(drawingHandle(frame, qBound(0, handle, 8)));
}

void SpreadsheetItem::paintShapes(QPainter &p, qsizetype index, bool overlay)
{
    if (!m_document) return;
    const auto &objects = m_document->workbook()->shapes;
    if (index < 0 || index >= objects.size()) return;
    const auto &spec = objects.at(index);
    if (spec.sheet != sheetIndex() || !spec.isValid()) return;
    const QRectF frame = m_shapeDrag.id == spec.id ? m_shapeDrag.live : shapeGridRect(spec);
    auto painted = spec;
    if (m_shapeDrag.id == spec.id) painted.rotation = m_shapeDrag.rotation;
    auto bounds = CalcEng::shapePaintBounds(painted, frame, &m_shapeTheme.get(m_document->workbook()->source), renderZoom() * 96.0 / 72);
    if (spec.id == m_selectedShape) bounds.adjust(-32, -32, 32, 32);
    if (!bounds.intersects(p.clipBoundingRect())) return;
    if (!overlay && !spec.hidden) {
        const auto &theme = m_shapeTheme.get(m_document->workbook()->source);
        CalcEng::paintShape(p, painted, frame, &theme, renderZoom() * 96.0 / 72, spec.id != m_editingShape);
    }
    if (!overlay || spec.id != m_selectedShape) return;
    p.save(); p.setWorldTransform(drawingTurn(frame, painted.rotation), true);
    p.setBrush(Qt::NoBrush); p.setPen(QPen(m_cursorColor, 1.5)); p.drawRect(frame);
    p.setBrush(Qt::white); p.setPen(QPen(m_cursorColor, 1));
    for (int h = 0; h < 8; ++h) { const auto at = drawingHandle(frame, h); p.drawRect(QRectF(at - QPointF(3, 3), QSizeF(6, 6))); }
    p.drawLine(drawingHandle(frame, 1), drawingHandle(frame, 8)); p.drawEllipse(drawingHandle(frame, 8), 4, 4);
    p.restore();
}

QUuid SpreadsheetItem::shapeHit(const QPointF &pos, int *handle) const
{
    *handle = -1;
    if (!m_document || !activeSheet() || activeSheet()->isChartSheet()) return {};
    const auto &shapes = m_document->workbook()->shapes;
    const int selected = m_document->shapeIndex(m_selectedShape);
    if (selected >= 0 && shapes.at(selected).sheet == sheetIndex()) {
        const auto &spec = shapes.at(selected); const auto frame = shapeGridRect(spec);
        const auto unturned = drawingTurn(frame, spec.rotation).inverted().map(pos);
        for (int h = 0; h < 9; ++h) {
            const auto delta = unturned - drawingHandle(frame, h);
            if (std::abs(delta.x()) <= 8 && std::abs(delta.y()) <= 8) { *handle = h; return spec.id; }
        }
    }
    const auto order = CalcEng::orderedDrawings(*m_document->workbook(), sheetIndex());
    for (auto object = order.crbegin(); object != order.crend(); ++object) {
        if (object->kind != CalcEng::DrawingObject::Kind::Shape) continue;
        const auto *it = &shapes.at(object->index);
        if (it->sheet != sheetIndex() || it->hidden || !it->isValid()) continue;
        const auto frame = shapeGridRect(*it);
        if (Drawing::Doc(it->part).hasLock(u"noSelect")) continue;
        auto local = drawingTurn(frame, it->rotation).inverted().map(pos);
        if (it->flipH) local.setX(2 * frame.center().x() - local.x());
        if (it->flipV) local.setY(2 * frame.center().y() - local.y());
        const auto look = Drawing::Doc(it->part).read();
        if (look.textBox && frame.contains(local)) return it->id;
        const qreal unit = renderZoom() * 96.0 / 72;
        local = (local - frame.topLeft()) / unit;
        const QRectF points(QPointF(), frame.size() / unit);
        const auto outline = look.customGeometry.isEmpty() ? Ooxml::Geometry::presetOutline(look.geometry, points, look.adjustments)
                                                         : Ooxml::Geometry::customOutline(look.customGeometry, points);
        QPainterPathStroker stroke; stroke.setWidth(qMax<qreal>(8 / unit, look.line.width));
        if (outline.fill.contains(local) || stroke.createStroke(outline.stroke).contains(local)
            || (outline.isEmpty() && points.contains(local))) return it->id;
    }
    return {};
}

QUuid SpreadsheetItem::shapeAt(qreal x, qreal y) const
{
    int handle; return shapeHit(QPointF(x - headerWidth(), y - headerHeight()), &handle);
}

bool SpreadsheetItem::shapePress(const QPointF &pos, Qt::MouseButton button)
{
    int handle; const auto id = shapeHit(pos, &handle);
    selectShape(id);
    if (id.isNull()) return false;
    const auto &spec = m_document->workbook()->shapes.at(m_document->shapeIndex(id));
    if (button == Qt::LeftButton && (spec.widthPx > 0 || spec.heightPx > 0) && !(spec.locked && activeSheet()->protection().objects)) {
        m_shapeDrag = {id, spec, handle, pos, shapeGridRect(spec), shapeGridRect(spec), activeSheet()->identity(), spec.rotation};
    }
    return true;
}

bool SpreadsheetItem::shapeMove(const QPointF &pos, Qt::KeyboardModifiers modifiers)
{
    if (m_shapeDrag.id.isNull()) return false;
    const auto &drag = m_shapeDrag;
    const auto next = drawingGesture(drag.before, drag.original, drag.origin, pos, drag.handle, modifiers, 0);
    m_shapeDrag.live = next.frame; m_shapeDrag.rotation = next.rotation; update(); return true;
}

bool SpreadsheetItem::shapeRelease()
{
    if (m_shapeDrag.id.isNull()) return false;
    const auto drag = m_shapeDrag; m_shapeDrag = {};
    const int index = m_document ? m_document->shapeIndex(drag.id) : -1;
    if (index >= 0 && activeSheet() && activeSheet()->identity() == drag.sheetId
        && m_document->workbook()->shapes.at(index) == drag.before
        && (drag.live != drag.original || drag.rotation != drag.before.rotation)
        && shapeGridRect(drag.before) == drag.original) {
        const auto original = CalcEng::drawingFrame(drag.before, *activeSheet(), {}, activeSheet()->filteredOutRows());
        const QRectF frame(original.topLeft() + (drag.live.topLeft() - drag.original.topLeft()) / renderZoom(), drag.live.size() / renderZoom());
        if (drag.handle == 8) emit shapeRotationRequested(drag.id, drag.rotation);
        else emit shapeGeometryRequested(drag.id, frame);
    }
    update(); return true;
}
} // namespace QindaOffice::Apps::QindaCalc
