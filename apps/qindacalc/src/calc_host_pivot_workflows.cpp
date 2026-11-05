// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_host.h"
#include "pivot_workflows.h"
#include "pivot_chart.h"
#include "chart_catalog.h"
#include "sheet.h"

namespace QindaOffice::Apps::QindaCalc {
using namespace CalcEng;

QVariantList CalcHost::recommendedPivots(const QString &text) const
{
    const auto source = pivotSourceFrom(text);
    if (!source) return {};
    QVariantList out;
    for (const auto &suggestion : recommendPivots(*m_document->workbook(), *source))
        out.append(QVariantMap{{QStringLiteral("title"), suggestion.title}, {QStringLiteral("preview"), suggestion.preview}});
    return out;
}

QVariantList CalcHost::pivotReportFields() const
{
    const auto &book = *m_document->workbook();
    const auto *pivot = pivotOf(book, currentPivot());
    const auto *cache = pivot ? pivotCacheOf(book, pivot->cacheId) : nullptr;
    QVariantList out;
    if (!pivot || !cache) return out;
    for (const auto field : pivot->pageFields)
        out.append(QVariantMap{{QStringLiteral("field"), field}, {QStringLiteral("name"), pivotFieldCaption(*cache, *pivot, field)}});
    return out;
}

bool CalcHost::showPivotReportPages(int field)
{
    const bool done = m_document->showPivotReportPages(currentPivot(), field);
    if (done) {
        const auto &pivots = sheet().pivots();
        if (m_grid && !pivots.isEmpty()) m_grid->setCursorCell(pivots.first().location);
        emit sheetsChanged();
        refreshGrid();
        syncFromCursor();
        emit pivotChanged();
    }
    return done;
}

QVariantList CalcHost::pivotChartKinds() const
{
    QVariantList out;
    for (const auto &kind : Chart::chartKinds()) {
        if (pivotChartKindAllowed(kind.id))
            out.append(QVariantMap{{QStringLiteral("id"), kind.id}, {QStringLiteral("name"), kind.label}});
    }
    return out;
}

QString CalcHost::insertPivotChart(const QString &kindId)
{
    QString error;
    auto chart = makePivotChart(*m_document->workbook(), currentPivot(), kindId, &error);
    if (!chart) return error;
    if (chart->sheet != m_document->activeSheet()) {
        chart->sheet = m_document->activeSheet();
        chart->anchorRow = cursor().row;
        chart->anchorCol = cursor().col;
    }
    const int index = int(m_document->workbook()->charts.size());
    const auto connection = connect(m_document, &SpreadsheetDocument::editRefused, this, [&error](const QString &message) { error = message; });
    m_document->addChart(*chart);
    disconnect(connection);
    if (!error.isEmpty()) return error;
    refreshGrid();
    if (m_grid) {
        m_grid->selectChart(index);
        // A pivot's right-hand neighbour may be offscreen with the field
        // list open at 520 px. Reveal the newly created document object.
        const QRectF frame = m_grid->chartItemRect(index);
        const qreal left = m_grid->width() - m_grid->viewportWidth();
        const qreal top = m_grid->height() - m_grid->viewportHeight();
        if (frame.left() < left || frame.right() > m_grid->width())
            m_grid->setScrollX(m_grid->scrollX() + frame.left() - left);
        if (frame.top() < top || frame.bottom() > m_grid->height())
            m_grid->setScrollY(m_grid->scrollY() + frame.top() - top);
    }
    syncFromCursor();
    emit pivotChanged();
    return {};
}
} // namespace QindaOffice::Apps::QindaCalc
