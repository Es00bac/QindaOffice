// SPDX-License-Identifier: GPL-3.0-or-later
#include "shape_preview_item.h"
#include "calc_host.h"
#include "drawing_doc.h"
#include <QPainter>
namespace QindaOffice::Apps::QindaCalc {
CalcHost *ShapePreviewItem::host() const { return m_host; }
void ShapePreviewItem::setHost(CalcHost *host)
{
    if (m_host == host) return;
    if (m_host) disconnect(m_host->spreadsheetDocument(), nullptr, this, nullptr);
    m_host = host;
    if (m_host) connect(m_host->spreadsheetDocument(), &SpreadsheetDocument::contentChanged, this, [this] { update(); });
    emit changed(); update();
}
void ShapePreviewItem::paint(QPainter *painter)
{
    painter->fillRect(boundingRect(), Qt::white); // document preview paper
    if (!m_host || width() <= 16 || height() <= 16) return;
    const auto &theme = m_theme.get(m_host->spreadsheetDocument()->workbook()->source);
    painter->save(); painter->scale(96.0 / 72, 96.0 / 72);
    const QRectF box(0, 0, width() * .75 - 12, height() * .75 - 12);
    const auto outline = Ooxml::Geometry::presetOutline(m_geometry, box);
    const auto bounds = box.united(outline.fill.boundingRect()).united(outline.stroke.boundingRect());
    const qreal fit = qMin(box.width() / bounds.width(), box.height() / bounds.height());
    painter->translate(width() * .75 / 2, height() * .75 / 2); painter->scale(fit, fit); painter->translate(-bounds.center());
    Drawing::Doc::create(m_geometry).paint(painter, box, &theme);
    painter->restore();
}
}
