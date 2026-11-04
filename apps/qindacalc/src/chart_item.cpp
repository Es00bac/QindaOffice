// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_item.h"

#include "calc_host.h"
#include "spreadsheet_document.h"

#include "chart_data.h"
#include "chart_paint.h"
#include "chart_refs.h"
#include "number_format.h"

#include <QPainter>

namespace QindaOffice::Apps::QindaCalc {

using namespace QindaOffice::Calc;

ChartItem::ChartItem(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
}

void ChartItem::setHost(CalcHost *host)
{
    if (m_host == host) {
        return;
    }
    if (m_host != nullptr) {
        disconnect(m_host, nullptr, this, nullptr);
    }
    m_host = host;
    if (m_host != nullptr) {
        connect(m_host, &CalcHost::chartsChanged, this, &ChartItem::refresh);
    }
    emit hostChanged();
    refresh();
}

void ChartItem::setChartIndex(int index)
{
    if (m_index == index) {
        return;
    }
    m_index = index;
    emit chartIndexChanged();
    refresh();
}

void ChartItem::setPreview(const QVariantMap &preview)
{
    if (m_preview == preview) {
        return;
    }
    m_preview = preview;
    emit previewChanged();
    refresh();
}

void ChartItem::setFixedScale(bool fixed)
{
    if (m_fixedScale != fixed) {
        m_fixedScale = fixed;
        emit fixedScaleChanged();
        update();
    }
}

void ChartItem::refresh()
{
    m_model = QindaOffice::Chart::Model();
    if (m_host == nullptr || m_host->spreadsheetDocument() == nullptr) {
        update();
        return;
    }
    const Workbook &book = *m_host->spreadsheetDocument()->workbook();
    if (m_index >= 0) {
        if (m_index < book.charts.size()) {
            m_model = chartModel(book.charts.at(m_index), book);
        }
    } else if (!m_preview.isEmpty()) {
        // What Insert Chart would make of {kindId, range, title, headerRow, headerColumn, seriesInColumns}.
        const Chart::RangeText parsed = Chart::parseRange(m_preview.value(QStringLiteral("range")).toString().trimmed());
        const QString kind = m_preview.value(QStringLiteral("kindId")).toString();
        qint32 sheet = m_host->spreadsheetDocument()->activeSheet();
        if (parsed.valid && !parsed.sheet.isEmpty()) {
            sheet = book.sheetIndex(parsed.sheet);
        }
        if (parsed.valid && sheet >= 0 && !kind.isEmpty()) {
            const CellRange range{{parsed.row1, parsed.col1}, {parsed.row2, parsed.col2}};
            ChartLayout layout = guessChartLayout(book, sheet, range, kind);
            if (m_preview.contains(QStringLiteral("headerRow"))) {
                layout.headerRow = m_preview.value(QStringLiteral("headerRow")).toBool();
            }
            if (m_preview.contains(QStringLiteral("headerColumn"))) {
                layout.headerColumn = m_preview.value(QStringLiteral("headerColumn")).toBool();
            }
            if (m_preview.contains(QStringLiteral("seriesInColumns"))) {
                layout.seriesInColumns = m_preview.value(QStringLiteral("seriesInColumns")).toBool();
            }
            const ChartSpec made = makeChart(book, kind, sheet, range, layout, m_preview.value(QStringLiteral("title")).toString(), 0, 0);
            if (made.part) {
                m_model = chartModel(made, book);
            }
        }
    }
    update();
}

void ChartItem::paint(QPainter *painter)
{
    painter->fillRect(boundingRect(), Qt::white);
    if (m_model.isEmpty()) {
        return;
    }
    QindaOffice::Chart::PaintOptions options;
    options.pointScale = m_fixedScale ? 96.0 / 72.0 : 0;
    options.surface = Qt::white;
    options.formatter = [](double value, const QString &code) {
        return formatWithCode(Value(value), code.isEmpty() ? QStringLiteral("General") : code).text;
    };
    QindaOffice::Chart::paint(painter, boundingRect(), m_model, options);
}

} // namespace QindaOffice::Apps::QindaCalc
