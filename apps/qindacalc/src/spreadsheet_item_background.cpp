// SPDX-License-Identifier: GPL-3.0-or-later
#include "spreadsheet_item.h"
#include "image_geometry.h"
#include <QBuffer>
#include <QImageReader>
#include <QPainter>
namespace QindaOffice::Apps::QindaCalc {
void SpreadsheetItem::paintSheetBackground(QPainter &painter, const AxisPane &rows, const AxisPane &columns)
{
    const auto *sheet = activeSheet();
    if (!sheet || sheet->background().data.isEmpty()) {
        m_backgroundBytes.clear(); m_backgroundImage = {}; return;
    }
    const auto &bytes = sheet->background().data;
    if (m_backgroundBytes != bytes) {
        m_backgroundBytes = bytes;
        QBuffer source(&m_backgroundBytes); source.open(QIODevice::ReadOnly);
        QImageReader reader(&source); reader.setAutoTransform(true);
        m_backgroundImage = reader.read();
        if (m_backgroundImage.isNull()) emit backgroundDecodeFailed(
            tr("The worksheet background could not be displayed: %1. Its original image data is preserved.").arg(reader.errorString()));
    }
    if (m_backgroundImage.isNull()) return; // unsupported imported codecs still retain their bytes for round-trip
    const auto filtered = sheet->filteredOutRows();
    const QPointF origin(columns.start - CalcEng::imageAxisPosition(*sheet, columns.base, false) * renderZoom() - columns.scroll,
                         rows.start - CalcEng::imageAxisPosition(*sheet, rows.base, true, filtered) * renderZoom() - rows.scroll);
    QBrush brush(m_backgroundImage);
    QTransform transform; transform.translate(origin.x(), origin.y()); transform.scale(renderZoom(), renderZoom());
    brush.setTransform(transform);
    painter.fillRect(QRectF(columns.start, rows.start, columns.end - columns.start, rows.end - rows.start), brush);
}
}
