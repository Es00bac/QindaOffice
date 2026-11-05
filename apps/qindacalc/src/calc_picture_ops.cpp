// SPDX-License-Identifier: GPL-3.0-or-later
#include "spreadsheet_document.h"
#include "calc_undo.h"
#include "image_geometry.h"
#include <QBuffer>
#include <QImageReader>
#include <cmath>

namespace QindaOffice::Apps::QindaCalc {
int SpreadsheetDocument::pictureIndex(const QUuid &id) const
{
    if (id.isNull()) return -1;
    for (int i = 0; i < m_workbook.images.size(); ++i) if (m_workbook.images.at(i).id == id) return i;
    return -1;
}

bool SpreadsheetDocument::updatePicture(const QUuid &id, const QVariantMap &changes, QString *error)
{
    const auto fail = [&](const QString &why) { if (error) *error = why; emit editRefused(why); return false; };
    const int index = pictureIndex(id);
    if (index < 0) return fail(tr("This picture is no longer in the workbook."));
    const auto &shown = m_workbook.images.at(index);
    if (!shown.isValid()) return fail(tr("This picture has no image data."));
    if (shown.sheet < 0 || shown.sheet >= m_workbook.sheetCount()) return false;
    const auto &sheet = m_workbook.sheetAt(shown.sheet);
    if (shown.locked && sheet.protection().objects)
        return fail(tr("This picture is locked on a protected worksheet."));
    CalcEng::ImageSpec next = shown;
    QBuffer buffer; buffer.setData(*next.bytes); buffer.open(QIODevice::ReadOnly);
    const auto filtered = sheet.filteredOutRows();
    QRectF frame = CalcEng::imageFrame(next, sheet, QImageReader(&buffer).size(), filtered);
    const QRectF original = frame;
    bool geometry = false, info = false, width = false, height = false;
    for (auto it = changes.cbegin(); it != changes.cend(); ++it) {
        const QString &key = it.key();
        if (key == u"name") { next.info.name = it->toString(); info = true; }
        else if (key == u"title") { next.info.title = it->toString(); info = true; }
        else if (key == u"description") { next.info.description = it->toString(); info = true; }
        else if (key == u"decorative") { next.info.decorative = it->toBool(); info = true; }
        else if (key == u"lockAspect") next.lockAspect = it->toBool();
        else if (key == u"locked") next.locked = it->toBool();
        else if (key == u"printable") next.printable = it->toBool();
        else if (key == u"hidden") next.hidden = it->toBool();
        else if (key == u"flipH") next.flipH = it->toBool();
        else if (key == u"flipV") next.flipV = it->toBool();
        else {
            bool ok = false; const qreal value = it->toDouble(&ok);
            if (!ok || !std::isfinite(value)) return fail(tr("Enter a finite number for %1.").arg(key));
            if (key == u"x") { frame.moveLeft(value); geometry = true; }
            else if (key == u"y") { frame.moveTop(value); geometry = true; }
            else if (key == u"width") { frame.setWidth(value); geometry = width = true; }
            else if (key == u"height") { frame.setHeight(value); geometry = height = true; }
            else if (key == u"rotation") next.rotation = std::fmod(value, 360.0);
            else if (key == u"cropLeft") next.cropLeft = value;
            else if (key == u"cropRight") next.cropRight = value;
            else if (key == u"cropTop") next.cropTop = value;
            else if (key == u"cropBottom") next.cropBottom = value;
            else if (key == u"placement" && value >= 0 && value <= 2 && value == int(value)) {
                next.placement = CalcEng::ImageSpec::Placement(int(value)); geometry = true;
            } else return fail(tr("This picture setting is not supported: %1.").arg(key));
        }
    }
    if (next.cropLeft + next.cropRight >= 1 || next.cropTop + next.cropBottom >= 1)
        return fail(tr("The crop must leave part of the picture visible."));
    for (const qreal crop : {next.cropLeft, next.cropTop, next.cropRight, next.cropBottom})
        if (std::abs(crop) > 21474.83647) return fail(tr("The crop value is too large for an Excel picture."));
    if (next.lockAspect && original.width() > 0 && original.height() > 0) {
        if (width && !height) frame.setHeight(frame.width() * original.height() / original.width());
        if (height && !width) frame.setWidth(frame.height() * original.width() / original.height());
    }
    if (geometry && !CalcEng::setImageFrame(next, sheet, frame, filtered))
        return fail(tr("The picture needs a positive size and must fit within the worksheet."));
    if (info && next.info != shown.info) { next.info.initialized = true; next.info.edited = true; }
    if (next == shown) { if (error) error->clear(); return false; }
    const auto before = takeSnapshot(m_workbook, m_activeSheet);
    m_workbook.images[index] = next;
    pushUndo(before, tr("Format picture")); setDirty(true);
    if (error) error->clear();
    return true;
}

bool SpreadsheetDocument::deletePicture(const QUuid &id, QString *error)
{
    const int index = pictureIndex(id);
    if (index < 0) { if (error) *error = tr("This picture is no longer in the workbook."); return false; }
    const auto &image = m_workbook.images.at(index);
    if (image.sheet < 0 || image.sheet >= m_workbook.sheetCount()) return false;
    if (image.locked && m_workbook.sheetAt(image.sheet).protection().objects) {
        const QString why = tr("This picture is locked on a protected worksheet.");
        if (error) *error = why;
        emit editRefused(why); return false;
    }
    const auto before = takeSnapshot(m_workbook, m_activeSheet);
    m_workbook.images.removeAt(index);
    pushUndo(before, tr("Delete picture")); setDirty(true);
    if (error) error->clear();
    return true;
}
} // namespace QindaOffice::Apps::QindaCalc
