// SPDX-License-Identifier: GPL-3.0-or-later
#include "spreadsheet_item.h"
#include "spreadsheet_document.h"
#include "selector_edit.h"
#include "selector_paint.h"
#include "drawing_geometry.h"
#include "drawing_order.h"
#include "calc_drawing_gesture.h"
#include <QPainter>
#include <QKeyEvent>
#include <QCursor>
#include <cmath>
namespace QindaOffice::Apps::QindaCalc {
namespace {
QVariantMap command(const Calc::SelectorHit &hit)
{
    QVariantMap out{{QStringLiteral("kind"), int(hit.kind)}, {QStringLiteral("index"), hit.index}};
    if (hit.dates) { out.insert(QStringLiteral("first"), hit.dates->first.toString(Qt::ISODate)); out.insert(QStringLiteral("last"), hit.dates->last.toString(Qt::ISODate)); }
    return out;
}
}
qsizetype SpreadsheetItem::selectorIndex(const QUuid &id) const
{
    if (!m_document || id.isNull()) return -1;
    const auto &views = m_document->workbook()->selectorViews;
    for (qsizetype i = 0; i < views.size(); ++i) if (views.at(i).id == id) return i;
    return -1;
}
void SpreadsheetItem::selectSelector(const QUuid &requested)
{
    auto id = requested; const auto index = selectorIndex(id);
    if (index < 0 || m_document->workbook()->selectorViews.at(index).sheet != sheetIndex()) id = {};
    if (!id.isNull()) { selectChart(-1); selectPicture({}); selectShape({}); }
    if (m_selectedSelector == id) return;
    m_selectorDrag = {}; m_selectedSelector = id; m_selectorFocus = -1;
    if (!id.isNull()) {
        const auto layout = m_selectorLayouts.value(id);
        for (qsizetype i = 0; i < layout.hits.size(); ++i) if (layout.hits.at(i).kind == Calc::SelectorHitKind::Item) { m_selectorFocus = qint32(i); break; }
    }
    emit selectedSelectorChanged(); update();
}
void SpreadsheetItem::invalidateSelectors()
{
    // Build detached layouts outside paint and hover. Cross-filter availability
    // may aggregate connected reports; input movement must never run that work.
    m_selectorLayouts.clear(); m_selectorDrag = {}; m_selectorHover = -1;
    if (m_document && activeSheet()) for (const auto &view : m_document->workbook()->selectorViews)
        if (view.sheet == sheetIndex()) m_selectorLayouts.insert(view.id, Calc::selectorPresentation(*m_document->workbook(), view));
    if (selectorIndex(m_selectedSelector) < 0 || !m_selectorLayouts.contains(m_selectedSelector)) selectSelector({});
    update();
}
QRectF SpreadsheetItem::selectorGridRect(const Calc::SelectorView &view) const
{
    const auto *sheet = activeSheet(); if (!sheet) return {};
    const auto filtered = sheet->filteredOutRows(); const auto frame = Calc::drawingFrame(view, *sheet, {}, filtered);
    const QPointF anchor(Calc::imageAxisPosition(*sheet, view.anchorCol, false, filtered), Calc::imageAxisPosition(*sheet, view.anchorRow, true, filtered));
    return {cellRect({view.anchorRow, view.anchorCol}).topLeft() + (frame.topLeft() - anchor) * renderZoom(), frame.size() * renderZoom()};
}
QRectF SpreadsheetItem::selectorItemRect(const QUuid &id) const
{
    const auto index = selectorIndex(id); if (index < 0) return {};
    const auto &view = m_document->workbook()->selectorViews.at(index); if (view.sheet != sheetIndex()) return {};
    return (m_selectorDrag.id == id && m_selectorDrag.geometry ? m_selectorDrag.live : selectorGridRect(view)).translated(headerWidth(), headerHeight());
}
QPointF SpreadsheetItem::selectorHandle(int handle) const
{
    const auto index = selectorIndex(m_selectedSelector); if (index < 0) return {};
    const auto &view = m_document->workbook()->selectorViews.at(index); const auto frame = selectorItemRect(view.id);
    return drawingTurn(frame, view.rotation).map(drawingHandle(frame, qBound(0, handle, 7)));
}
void SpreadsheetItem::paintSelectors(QPainter &p, qsizetype index, bool overlay)
{
    if (!m_document || index < 0 || index >= m_document->workbook()->selectorViews.size()) return;
    const auto &view = m_document->workbook()->selectorViews.at(index); if (view.sheet != sheetIndex()) return;
    const auto frame = m_selectorDrag.id == view.id && m_selectorDrag.geometry ? m_selectorDrag.live : selectorGridRect(view);
    if (!drawingTurn(frame, view.rotation).mapRect(frame).adjusted(-8, -8, 8, 8).intersects(p.clipBoundingRect())) return;
    auto layout = m_selectorLayouts.value(view.id);
    if (!overlay && !view.hidden) {
        if (m_selectorDrag.id == view.id && !m_selectorDrag.geometry && m_selectorDrag.first.dates && m_selectorDrag.last.dates)
            for (auto &hit : layout.hits) if (hit.dates) hit.selected = hit.dates->first <= qMax(m_selectorDrag.first.dates->last, m_selectorDrag.last.dates->last)
                && hit.dates->last >= qMin(m_selectorDrag.first.dates->first, m_selectorDrag.last.dates->first);
        Calc::paintSelector(p, view, layout, frame, m_hoveredSelector == view.id ? m_selectorHover : -1, view.id == m_selectedSelector ? m_selectorFocus : -1);
    }
    if (!overlay || view.id != m_selectedSelector) return;
    p.save(); p.setTransform(drawingTurn(frame, view.rotation), true);
    p.setBrush(Qt::NoBrush); p.setPen(QPen(m_cursorColor, 1.5)); p.drawRect(frame);
    if (!view.lockedPosition) {
        p.setBrush(Qt::white); p.setPen(QPen(m_cursorColor, 1));
        for (int h = 0; h < 8; ++h) { const auto at = drawingHandle(frame, h); p.drawRect(QRectF(at - QPointF(3, 3), QSizeF(6, 6))); }
    }
    p.restore();
}
QUuid SpreadsheetItem::selectorHit(const QPointF &point, int *handle) const
{
    *handle = -1; if (!m_document || !activeSheet() || activeSheet()->isChartSheet()) return {};
    const auto selected = selectorIndex(m_selectedSelector);
    if (selected >= 0) {
        const auto &view = m_document->workbook()->selectorViews.at(selected);
        const auto frame = selectorGridRect(view); const auto local = drawingTurn(frame, view.rotation).inverted().map(point);
        if (!view.lockedPosition) for (int h = 0; h < 8; ++h) {
            const auto delta = local - drawingHandle(frame, h);
            if (std::abs(delta.x()) <= 8 && std::abs(delta.y()) <= 8) { *handle = h; return view.id; }
        }
    }
    int otherHandle = -1;
    const auto shape = shapeHit(point, &otherHandle), picture = pictureHit(point, &otherHandle);
    const auto chart = chartHit(point, &otherHandle);
    const auto objects = Calc::orderedDrawings(*m_document->workbook(), sheetIndex());
    for (auto object = objects.crbegin(); object != objects.crend(); ++object) {
        if (object->anchor->hidden) continue;
        if ((object->kind == Calc::DrawingObject::Kind::Shape && object->anchor->id == shape)
            || (object->kind == Calc::DrawingObject::Kind::Picture && object->anchor->id == picture)
            || (object->kind == Calc::DrawingObject::Kind::Chart && object->index == chart)) return {};
        if (object->kind != Calc::DrawingObject::Kind::Selector) continue;
        const auto &view = m_document->workbook()->selectorViews.at(object->index);
        const auto frame = selectorGridRect(view); const auto layout = m_selectorLayouts.value(view.id);
        if (QRectF(QPointF(), layout.size).contains(Calc::selectorLocalPoint(view, layout, frame, point))) return view.id;
    }
    return {};
}
QUuid SpreadsheetItem::selectorAt(qreal x, qreal y) const
{
    int handle; return selectorHit(QPointF(x - headerWidth(), y - headerHeight()), &handle);
}
bool SpreadsheetItem::selectorPress(const QPointF &point, Qt::MouseButton button, Qt::KeyboardModifiers modifiers)
{
    int handle; const auto id = selectorHit(point, &handle); selectSelector(id); if (id.isNull()) return false;
    if (button != Qt::LeftButton) return true;
    const auto index = selectorIndex(id); const auto &view = m_document->workbook()->selectorViews.at(index);
    const auto frame = selectorGridRect(view); const auto layout = m_selectorLayouts.value(id);
    const auto local = Calc::selectorLocalPoint(view, layout, frame, point); const auto hit = Calc::selectorHitAt(layout, local);
    const bool geometry = handle >= 0 || hit < 0;
    if (geometry && (view.lockedPosition || (view.locked && activeSheet()->protection().objects))) return true;
    m_selectorDrag.id = id; m_selectorDrag.before = view; m_selectorDrag.original = frame; m_selectorDrag.live = frame;
    m_selectorDrag.origin = point; m_selectorDrag.handle = handle; m_selectorDrag.geometry = geometry;
    m_selectorDrag.sheetId = activeSheet()->identity(); m_selectorDrag.modifiers = modifiers;
    if (hit >= 0) { m_selectorDrag.first = layout.hits.at(hit); m_selectorDrag.last = m_selectorDrag.first; m_selectorFocus = hit; }
    update(); return true;
}
bool SpreadsheetItem::selectorMove(const QPointF &point, Qt::KeyboardModifiers modifiers)
{
    if (m_selectorDrag.id.isNull()) return false;
    auto &drag = m_selectorDrag;
    if (drag.geometry) drag.live = drawingGesture(drag.before, drag.original, drag.origin, point, drag.handle, modifiers, 24).frame;
    else {
        const auto layout = m_selectorLayouts.value(drag.id);
        const auto at = Calc::selectorHitAt(layout, Calc::selectorLocalPoint(drag.before, layout, drag.original, point));
        if (at >= 0 && layout.hits.at(at).kind == drag.first.kind) { drag.last = layout.hits.at(at); m_selectorFocus = at; }
        else if (drag.first.kind != Calc::SelectorHitKind::Item) drag.last.rect = {};
    }
    update(); return true;
}
bool SpreadsheetItem::selectorRelease()
{
    if (m_selectorDrag.id.isNull()) return false;
    const auto drag = m_selectorDrag; m_selectorDrag = {};
    const auto index = selectorIndex(drag.id);
    if (index < 0 || !activeSheet() || activeSheet()->identity() != drag.sheetId
        || m_document->workbook()->selectorViews.at(index) != drag.before || selectorGridRect(drag.before) != drag.original) return true;
    if (drag.geometry) {
        if (drag.live != drag.original) {
            const auto original = Calc::drawingFrame(drag.before, *activeSheet(), {}, activeSheet()->filteredOutRows());
            emit selectorFrameRequested(drag.id, QRectF(original.topLeft() + (drag.live.topLeft() - drag.original.topLeft()) / renderZoom(), drag.live.size() / renderZoom()));
        }
    } else if (!drag.last.rect.isEmpty()) {
        auto action = command(drag.last); int modifiers = int(drag.modifiers);
        if (drag.first.dates && drag.last.dates) {
            action.insert(QStringLiteral("first"), qMin(drag.first.dates->first, drag.last.dates->first).toString(Qt::ISODate));
            action.insert(QStringLiteral("last"), qMax(drag.first.dates->last, drag.last.dates->last).toString(Qt::ISODate));
        } else if (drag.first.kind == Calc::SelectorHitKind::Item && drag.last.index != drag.first.index) {
            action.insert(QStringLiteral("firstIndex"), drag.first.index); modifiers |= int(Qt::ShiftModifier);
        }
        emit selectorActionRequested(drag.id, action, modifiers);
    }
    update(); return true;
}
bool SpreadsheetItem::selectorHover(const QPointF &point)
{
    int handle; const auto id = selectorHit(point, &handle); const auto index = selectorIndex(id);
    int hit = -1;
    if (index >= 0) {
        const auto &view = m_document->workbook()->selectorViews.at(index); const auto layout = m_selectorLayouts.value(id);
        hit = Calc::selectorHitAt(layout, Calc::selectorLocalPoint(view, layout, selectorGridRect(view), point));
    }
    if (m_hoveredSelector != id || m_selectorHover != hit) { m_hoveredSelector = id; m_selectorHover = hit; update(); }
    if (index >= 0) { setCursor(QCursor(handle >= 0 ? Qt::SizeAllCursor : hit >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor)); return true; }
    return false;
}
bool SpreadsheetItem::selectorKey(QKeyEvent *event)
{
    const auto index = selectorIndex(m_selectedSelector); if (index < 0) return false;
    const auto &view = m_document->workbook()->selectorViews.at(index); const auto layout = m_selectorLayouts.value(view.id);
    if (event->key() == Qt::Key_Escape) { selectSelector({}); return true; }
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) { emit selectorDeleteRequested(view.id); return true; }
    if (event->key() == Qt::Key_F2) { emit selectorSettingsRequested(view.id); return true; }
    if (event->modifiers().testFlag(Qt::ControlModifier) && event->key() == Qt::Key_A) {
        emit selectorActionRequested(view.id, {{QStringLiteral("kind"), int(Calc::SelectorHitKind::Clear)}}, 0); return true;
    }
    if (event->key() == Qt::Key_Space || event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (m_selectorFocus >= 0 && m_selectorFocus < layout.hits.size()) emit selectorActionRequested(view.id, command(layout.hits.at(m_selectorFocus)), int(event->modifiers()));
        return true;
    }
    int step = 0;
    switch (event->key()) {
    case Qt::Key_Left: step = -1; break;
    case Qt::Key_Right: step = 1; break;
    case Qt::Key_Up: step = -qMax(1, view.columns); break;
    case Qt::Key_Down: step = qMax(1, view.columns); break;
    case Qt::Key_Tab: step = event->modifiers().testFlag(Qt::ShiftModifier) ? -1 : 1; break;
    case Qt::Key_Backtab: step = -1; break;
    case Qt::Key_Home: m_selectorFocus = 0; update(); return true;
    case Qt::Key_End: m_selectorFocus = qint32(layout.hits.size()) - 1; update(); return true;
    default: return false;
    }
    if (event->modifiers().testFlag(Qt::AltModifier) && event->key() != Qt::Key_Tab) {
        auto frame = Calc::drawingFrame(view, *activeSheet(), {}, activeSheet()->filteredOutRows());
        const int distance = event->modifiers().testFlag(Qt::ShiftModifier) ? 10 : 1;
        frame.translate(event->key() == Qt::Key_Left ? -distance : event->key() == Qt::Key_Right ? distance : 0,
                        event->key() == Qt::Key_Up ? -distance : event->key() == Qt::Key_Down ? distance : 0);
        emit selectorFrameRequested(view.id, frame); return true;
    }
    if (!layout.hits.isEmpty()) m_selectorFocus = (m_selectorFocus + step + layout.hits.size()) % layout.hits.size();
    update(); return true;
}
}
