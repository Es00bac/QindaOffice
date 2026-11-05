// SPDX-License-Identifier: GPL-3.0-or-later
#include "spreadsheet_item.h"
#include "spreadsheet_document.h"
#include "image_geometry.h"
#include "image_paint.h"
#include <QPainter>
#include <QBuffer>
#include <QImageReader>
#include <QTransform>
#include <cmath>
#include <numbers>

namespace QindaOffice::Apps::QindaCalc {
namespace {
QPointF corner(const QRectF &r, int h)
{
    switch (h) {
    case 0: return r.topLeft(); case 1: return {r.center().x(), r.top()}; case 2: return r.topRight();
    case 3: return {r.right(), r.center().y()}; case 4: return r.bottomRight();
    case 5: return {r.center().x(), r.bottom()}; case 6: return r.bottomLeft();
    case 8: return {r.center().x(), r.top() - 24};
    default: return {r.left(), r.center().y()};
    }
}
QTransform turn(const QRectF &r, qreal rotation)
{
    QTransform transform; transform.translate(r.center().x(), r.center().y()); transform.rotate(rotation);
    transform.translate(-r.center().x(), -r.center().y()); return transform;
}
}

void SpreadsheetItem::selectPicture(const QUuid &requested)
{
    QUuid id = requested;
    const int index = m_document ? m_document->pictureIndex(id) : -1;
    if (index < 0 || m_document->workbook()->images.at(index).sheet != sheetIndex()) id = {};
    if (!id.isNull()) selectChart(-1);
    if (m_selectedPicture == id) return;
    m_pictureDrag = {}; m_selectedPicture = id; emit selectedPictureChanged(); update();
}

void SpreadsheetItem::invalidatePictures()
{
    if (!m_document || !activeSheet()) { selectPicture({}); return; }
    const int selected = m_document->pictureIndex(m_selectedPicture);
    if (selected < 0 || m_document->workbook()->images.at(selected).sheet != sheetIndex()) selectPicture({});
    if (!m_pictureDrag.id.isNull()) {
        const int index = m_document->pictureIndex(m_pictureDrag.id);
        // A drag must never overwrite a concurrent edit, Undo or replacement.
        if (index < 0 || m_document->workbook()->images.at(index) != m_pictureDrag.before
            || activeSheet()->identity() != m_pictureDrag.sheetId
            || pictureGridRect(m_pictureDrag.before) != m_pictureDrag.original) m_pictureDrag = {};
    }
    QSet<quintptr> used;
    for (const auto &image : m_document->workbook()->images) used.insert(quintptr(image.bytes.data()));
    for (auto it = m_imageCache.begin(); it != m_imageCache.end(); ) {
        if (!used.contains(it.key())) it = m_imageCache.erase(it);
        else ++it;
    }
    update();
}

QRectF SpreadsheetItem::pictureGridRect(const CalcEng::ImageSpec &spec) const
{
    const auto *sheet = activeSheet(); if (!sheet) return {};
    QSizeF natural;
    if ((spec.widthPx <= 0 || spec.heightPx <= 0) && spec.isValid()) {
        const auto it = m_imageCache.constFind(quintptr(spec.bytes.data()));
        if (it != m_imageCache.cend()) natural = it->image.size();
        else {
            QBuffer bytes; bytes.setData(*spec.bytes); bytes.open(QIODevice::ReadOnly);
            natural = QImageReader(&bytes).size();
        }
    }
    const auto filtered = sheet->filteredOutRows();
    const QRectF frame = CalcEng::imageFrame(spec, *sheet, natural, filtered);
    const QPointF sheetAnchor(CalcEng::imageAxisPosition(*sheet, spec.anchorCol, false, filtered),
                              CalcEng::imageAxisPosition(*sheet, spec.anchorRow, true, filtered));
    return {cellRect({spec.anchorRow, spec.anchorCol}).topLeft() + (frame.topLeft() - sheetAnchor) * m_zoom, frame.size() * m_zoom};
}

QRectF SpreadsheetItem::pictureItemRect(const QUuid &id) const
{
    const int index = m_document ? m_document->pictureIndex(id) : -1;
    if (index < 0 || m_document->workbook()->images.at(index).sheet != sheetIndex()) return {};
    return (m_pictureDrag.id == id ? m_pictureDrag.live : pictureGridRect(m_document->workbook()->images.at(index)))
        .translated(headerWidth(), headerHeight());
}

QPointF SpreadsheetItem::pictureHandle(int handle) const
{
    const int index = m_document ? m_document->pictureIndex(m_selectedPicture) : -1;
    if (index < 0) return {};
    const auto frame = pictureItemRect(m_selectedPicture);
    const qreal rotation = m_pictureDrag.id == m_selectedPicture ? m_pictureDrag.rotation : m_document->workbook()->images.at(index).rotation;
    return turn(frame, rotation).map(corner(frame, qBound(0, handle, 8)));
}

void SpreadsheetItem::paintImages(QPainter &p)
{
    if (!m_document) return;
    for (const auto &spec : m_document->workbook()->images) {
        if (spec.sheet != sheetIndex() || !spec.isValid()) continue;
        const QRectF frame = m_pictureDrag.id == spec.id ? m_pictureDrag.live : pictureGridRect(spec);
        auto painted = spec;
        if (m_pictureDrag.id == spec.id) painted.rotation = m_pictureDrag.rotation;
        auto bounds = CalcEng::imagePaintBounds(painted, frame);
        if (spec.id == m_selectedPicture) bounds.adjust(-32, -32, 32, 32);
        if (!bounds.intersects(p.clipBoundingRect())) continue;
        if (!spec.hidden) {
            const auto key = quintptr(spec.bytes.data());
            auto cached = m_imageCache.constFind(key);
            if (cached == m_imageCache.cend()) cached = m_imageCache.insert(key, {spec.bytes, QImage::fromData(*spec.bytes)});
            CalcEng::paintImage(p, painted, frame, cached->image);
        }
        if (spec.id != m_selectedPicture) continue;
        p.save(); p.setWorldTransform(turn(frame, painted.rotation), true);
        p.setBrush(Qt::NoBrush); p.setPen(QPen(m_cursorColor, 1.5)); p.drawRect(frame);
        p.setBrush(Qt::white); p.setPen(QPen(m_cursorColor, 1));
        for (int h = 0; h < 8; ++h) { const auto at = corner(frame, h); p.drawRect(QRectF(at - QPointF(3, 3), QSizeF(6, 6))); }
        p.drawLine(corner(frame, 1), corner(frame, 8)); p.drawEllipse(corner(frame, 8), 4, 4);
        p.restore();
    }
}

QUuid SpreadsheetItem::pictureHit(const QPointF &pos, int *handle) const
{
    *handle = -1;
    if (!m_document || !activeSheet() || activeSheet()->isChartSheet()) return {};
    const auto &images = m_document->workbook()->images;
    const int selected = m_document->pictureIndex(m_selectedPicture);
    if (selected >= 0 && images.at(selected).sheet == sheetIndex()) {
        const auto &spec = images.at(selected); const auto frame = pictureGridRect(spec);
        const auto unturned = turn(frame, spec.rotation).inverted().map(pos);
        for (int h = 0; h < 9; ++h) {
            const auto delta = unturned - corner(frame, h);
            if (std::abs(delta.x()) <= 8 && std::abs(delta.y()) <= 8) { *handle = h; return spec.id; }
        }
    }
    for (auto it = images.crbegin(); it != images.crend(); ++it) {
        if (it->sheet != sheetIndex() || it->hidden || !it->isValid()) continue;
        const auto frame = pictureGridRect(*it);
        if (frame.contains(turn(frame, it->rotation).inverted().map(pos))) return it->id;
    }
    return {};
}

QUuid SpreadsheetItem::pictureAt(qreal x, qreal y) const
{
    int handle; return pictureHit(QPointF(x - headerWidth(), y - headerHeight()), &handle);
}

bool SpreadsheetItem::picturePress(const QPointF &pos, Qt::MouseButton button)
{
    int handle; const auto id = pictureHit(pos, &handle);
    selectPicture(id);
    if (id.isNull()) return false;
    const auto &spec = m_document->workbook()->images.at(m_document->pictureIndex(id));
    if (button == Qt::LeftButton && !pictureGridRect(spec).isEmpty() && !(spec.locked && activeSheet()->protection().objects)) {
        m_pictureDrag = {id, spec, handle, pos, pictureGridRect(spec), pictureGridRect(spec), activeSheet()->identity(), spec.rotation};
    }
    return true;
}

bool SpreadsheetItem::pictureMove(const QPointF &pos, Qt::KeyboardModifiers modifiers)
{
    if (m_pictureDrag.id.isNull()) return false;
    const auto &drag = m_pictureDrag;
    const auto delta = pos - drag.origin; QRectF frame = drag.original;
    if (drag.handle == 8) {
        const QPointF start = drag.origin - frame.center(), end = pos - frame.center();
        if (std::hypot(end.x(), end.y()) < 1) return true;
        const qreal angle = (std::atan2(end.y(), end.x()) - std::atan2(start.y(), start.x())) * 180 / std::numbers::pi;
        qreal rotation = drag.before.rotation + angle;
        if (modifiers.testFlag(Qt::ShiftModifier)) rotation = std::round(rotation / 15) * 15;
        m_pictureDrag.rotation = rotation;
    } else if (drag.handle < 0) frame.translate(delta);
    else {
        QTransform inverse; inverse.rotate(-drag.before.rotation);
        const auto local = inverse.map(delta);
        const int h = drag.handle;
        const bool left = h == 0 || h == 6 || h == 7, right = h == 2 || h == 3 || h == 4;
        const bool top = h == 0 || h == 1 || h == 2, bottom = h == 4 || h == 5 || h == 6;
        const bool centre = modifiers.testFlag(Qt::ControlModifier);
        qreal w = qMax(m_zoom, frame.width() + (right ? local.x() : left ? -local.x() : 0) * (centre ? 2 : 1));
        qreal height = qMax(m_zoom, frame.height() + (bottom ? local.y() : top ? -local.y() : 0) * (centre ? 2 : 1));
        if (drag.before.lockAspect || modifiers.testFlag(Qt::ShiftModifier)) {
            const qreal sx = w / frame.width(), sy = height / frame.height();
            const qreal scale = left || right ? (top || bottom ? (std::abs(sx - 1) >= std::abs(sy - 1) ? sx : sy) : sx) : sy;
            w = frame.width() * scale; height = frame.height() * scale;
        }
        QPointF shift;
        if (!centre) shift = QPointF(left ? (frame.width() - w) / 2 : right ? (w - frame.width()) / 2 : 0,
                                     top ? (frame.height() - height) / 2 : bottom ? (height - frame.height()) / 2 : 0);
        QTransform rotation; rotation.rotate(drag.before.rotation); shift = rotation.map(shift);
        frame = QRectF(frame.center() + shift - QPointF(w / 2, height / 2), QSizeF(w, height));
    }
    m_pictureDrag.live = frame; update(); return true;
}

bool SpreadsheetItem::pictureRelease()
{
    if (m_pictureDrag.id.isNull()) return false;
    const auto drag = m_pictureDrag; m_pictureDrag = {};
    const int index = m_document ? m_document->pictureIndex(drag.id) : -1;
    if (index >= 0 && activeSheet() && activeSheet()->identity() == drag.sheetId
        && m_document->workbook()->images.at(index) == drag.before
        && (drag.live != drag.original || drag.rotation != drag.before.rotation)
        && pictureGridRect(drag.before) == drag.original) {
        const auto original = CalcEng::imageFrame(drag.before, *activeSheet(), {}, activeSheet()->filteredOutRows());
        const QRectF frame(original.topLeft() + (drag.live.topLeft() - drag.original.topLeft()) / m_zoom, drag.live.size() / m_zoom);
        if (drag.handle == 8) emit pictureRotationRequested(drag.id, drag.rotation);
        else emit pictureGeometryRequested(drag.id, frame);
    }
    update(); return true;
}
} // namespace QindaOffice::Apps::QindaCalc
