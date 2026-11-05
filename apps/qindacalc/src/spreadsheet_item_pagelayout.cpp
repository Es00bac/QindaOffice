// SPDX-License-Identifier: GPL-3.0-or-later
// Editable Page Layout uses the ordinary grid painter, hit testing and editor.
// Only the mapping from sheet lines to screen bands changes. No page raster
// or detached document participates in editing.
#include "spreadsheet_item.h"
#include "spreadsheet_document.h"
#include "calc_print.h"
#include <QPainter>
#include <algorithm>
#include <cmath>
namespace QindaOffice::Apps::QindaCalc {
using namespace CalcEng;
namespace {
constexpr qreal pxPerPt = 96.0 / 72.0;
}
void SpreadsheetItem::setPageLayout(bool enabled)
{
    if (m_pageLayout == enabled) return;
    m_pageLayout = enabled;
    m_scrollX = 0; m_scrollY = 0;
    updateScrollRanges(); scrollIntoView(m_cursor); update();
    emit splitChanged(); emit pageLayoutChanged(); emit pageViewChanged(); emit editorGeometryChanged();
}
void SpreadsheetItem::setPageGap(qreal gap)
{
    gap = qMax<qreal>(0, gap);
    if (qFuzzyCompare(m_pageGap + 1, gap + 1)) return;
    m_pageGap = gap;
    if (m_pageLayout) { rebuildPageLayout(); update(); }
    emit pageViewChanged();
}
void SpreadsheetItem::rebuildPageLayout()
{
    m_pageAxes = m_document ? layoutPageAxes(*m_document->workbook(), sheetIndex(), m_cursor) : PageAxesLayout{};
    const auto &geometry = m_pageAxes.geometry;
    const qreal px = pxPerPt * m_zoom;
    const bool whiteSpace = !activeSheet() || activeSheet()->display().whiteSpace;
    const qreal paperHeight = (whiteSpace ? geometry.paperPt.height() : geometry.contentHeightPt) * px;
    const qreal paperWidth = geometry.paperPt.width() * px;
    m_scrollWidth = viewportWidth(); m_scrollHeight = m_pageGap;
    for (const auto &area : m_pageAxes.areas) {
        m_scrollWidth = qMax(m_scrollWidth, m_pageGap + area.columns.size() * (paperWidth + m_pageGap));
        m_scrollHeight += area.rows.size() * (paperHeight + m_pageGap);
    }
    m_scrollX = qBound<qreal>(0, m_scrollX, maxScroll(false));
    m_scrollY = qBound<qreal>(0, m_scrollY, maxScroll(true));
    emit scrollChanged(); emit pageViewChanged();
}
QVector<SpreadsheetItem::AxisPane> SpreadsheetItem::pagePanes(bool rows) const
{
    QVector<AxisPane> result;
    const auto &geometry = m_pageAxes.geometry;
    const auto *sheet = activeSheet();
    const bool whiteSpace = !sheet || sheet->display().whiteSpace;
    const qreal px = pxPerPt * m_zoom;
    const qreal paperWidth = geometry.paperPt.width() * px;
    const qreal paperHeight = (whiteSpace ? geometry.paperPt.height() : geometry.contentHeightPt) * px;
    qreal areaTop = m_pageGap - m_scrollY;
    for (int a = 0; a < m_pageAxes.areas.size(); ++a) {
        const auto &area = m_pageAxes.areas.at(a);
        const auto &bands = rows ? area.rows : area.columns;
        const bool cursorArea = !area.rows.isEmpty() && !area.columns.isEmpty()
            && m_cursor.row >= area.rows.first().first && m_cursor.row <= area.rows.last().last
            && m_cursor.col >= area.columns.first().first && m_cursor.col <= area.columns.last().last;
        const bool areaVisible = areaTop < viewportHeight() && areaTop + area.rows.size() * (paperHeight + m_pageGap) > 0;
        if (!areaVisible && !cursorArea) { areaTop += area.rows.size() * (paperHeight + m_pageGap); continue; }
        const qreal size = rows ? paperHeight : paperWidth;
        // Paper positions are an arithmetic progression. Choose the visible
        // indices directly; scanning every page band for every painted cell
        // would make sparse last-row worksheets quadratic in practice.
        QList<int> visible;
        const qreal origin = rows ? areaTop : m_pageGap - m_scrollX;
        const qreal stride = size + m_pageGap;
        if (stride > 0 && !bands.isEmpty()) {
            const int first = qBound(0, int(std::floor(-origin / stride)), int(bands.size()) - 1);
            const int last = qBound(0, int(std::floor(((rows ? viewportHeight() : viewportWidth()) - origin) / stride)), int(bands.size()) - 1);
            for (int i = first; i <= last; ++i) visible.append(i);
            if (cursorArea) {
                const int line = rows ? m_cursor.row : m_cursor.col;
                const auto after = std::upper_bound(bands.cbegin(), bands.cend(), line,
                    [](int value, const PageAxisBand &band) { return value < band.first; });
                const int at = qMax(0, int(after - bands.cbegin()) - 1);
                if (!visible.contains(at)) { visible.append(at); std::sort(visible.begin(), visible.end()); }
            }
        }
        for (int b : visible) {
            const auto &band = bands.at(b);
            const qreal paperStart = (rows ? areaTop : m_pageGap - m_scrollX) + b * (size + m_pageGap);
            const int cursor = rows ? m_cursor.row : m_cursor.col;
            if ((paperStart >= (rows ? viewportHeight() : viewportWidth()) || paperStart + size <= 0)
                && !(cursorArea && cursor >= band.first && cursor <= band.last)) continue;
            qreal start = paperStart + (rows ? (whiteSpace ? geometry.contentTopPt : 0) : geometry.contentLeftPt) * px;
            const qreal contentEnd = start + (rows ? geometry.contentHeightPt : geometry.contentWidthPt) * px;
            start += (rows ? geometry.headingHeightPt : geometry.headingWidthPt) * px;
            if (sheet && (rows ? sheet->pageSetup().centerVertically : sheet->pageSetup().centerHorizontally)) {
                const qreal extent = band.titlesPt + band.printedBodyPt + (rows ? geometry.headingHeightPt : geometry.headingWidthPt);
                start += qMax<qreal>(0, ((rows ? geometry.contentHeightPt : geometry.contentWidthPt) - extent) / 2) * px;
            }
            const auto append = [&](qreal first, qreal last, int base, int limit, bool repeated) {
                AxisPane pane{first, qMin(last, contentEnd), base, limit, 0, true};
                pane.pageArea = a; pane.pageBand = b; pane.repeated = repeated;
                pane.paperStart = paperStart; pane.paperEnd = paperStart + size; result.append(pane);
            };
            if (band.titleLast >= band.titleFirst) {
                append(start, start + band.titlesPt * px, band.titleFirst, band.titleLast + 1, true);
                start += band.titlesPt * px;
            }
            append(start, start + band.bodyPt * px, band.first, band.last + 1, false);
        }
        areaTop += area.rows.size() * (paperHeight + m_pageGap);
    }
    // Existing grid helpers require one pane even for a sheet whose every
    // row is hidden. This zero-sized pane neither paints nor accepts input.
    if (result.isEmpty()) result.append(AxisPane{0, 0, 0, 1, 0, true});
    return result;
}
bool SpreadsheetItem::pageCellAt(const QPointF &position) const
{
    const auto rows = pagePanes(true), columns = pagePanes(false);
    for (const auto &row : rows) for (const auto &col : columns)
        if (row.pageArea == col.pageArea && position.x() >= col.start && position.x() < col.end
            && position.y() >= row.start && position.y() < row.end) return true;
    return false;
}
QVariantMap SpreadsheetItem::pageMetrics() const
{
    if (!m_pageLayout) return {};
    const auto rows = pagePanes(true), columns = pagePanes(false);
    const auto &row = rows.at(paneIndexFor(m_cursor.row, true));
    const auto &col = columns.at(paneIndexFor(m_cursor.col, false));
    const auto &g = m_pageAxes.geometry;
    const qreal px = pxPerPt * m_zoom;
    const bool whitespace = !activeSheet() || activeSheet()->display().whiteSpace;
    const qreal x = col.paperStart + headerWidth(), y = row.paperStart + headerHeight();
    return {{QStringLiteral("x"), x}, {QStringLiteral("y"), y},
        {QStringLiteral("width"), col.paperEnd - col.paperStart}, {QStringLiteral("height"), row.paperEnd - row.paperStart},
        {QStringLiteral("left"), x + g.contentLeftPt * px},
        {QStringLiteral("right"), x + (g.contentLeftPt + g.contentWidthPt) * px},
        {QStringLiteral("top"), y + (whitespace ? g.contentTopPt : 0) * px},
        {QStringLiteral("bottom"), y + ((whitespace ? g.contentTopPt : 0) + g.contentHeightPt) * px}};
}
void SpreadsheetItem::paintPageFurniture(QPainter &p)
{
    const auto rows = pagePanes(true), columns = pagePanes(false);
    const bool whiteSpace = activeSheet()->display().whiteSpace;
    for (const auto &row : rows) for (const auto &col : columns) {
        if (row.repeated || col.repeated || row.pageArea < 0 || row.pageArea != col.pageArea) continue;
        const QRectF paper(col.paperStart, row.paperStart, col.paperEnd - col.paperStart, row.paperEnd - row.paperStart);
        if (!paper.intersects(QRectF(0, 0, viewportWidth(), viewportHeight()))) continue;
        p.fillRect(paper, Qt::white);
        p.setPen(m_headerLineColor); p.setBrush(Qt::NoBrush); p.drawRect(paper);
        const auto &area = m_pageAxes.areas.at(row.pageArea);
        const qint64 offset = activeSheet()->pageSetup().overThenDown
            ? qint64(row.pageBand) * area.printedColumns + col.pageBand
            : qint64(col.pageBand) * area.printedRows + row.pageBand;
        if (whiteSpace && (area.printedArea.isValid() || m_pageAxes.printedPages == 0))
            paintViewHeaderFooter(p, m_document, sheetIndex(), m_pageAxes.geometry,
                int(area.firstPage + offset), int(qMax<qint64>(1, m_pageAxes.printedPages)), offset == 0 && row.pageArea == 0,
                paper.topLeft(), m_zoom, cellFont(), m_headerAssets.get(*m_document->workbook(), sheetIndex()));
        else if (!area.printedArea.isValid()) {
            p.setPen(m_headerLineColor); p.setFont(scaledFont());
            p.drawText(paper.adjusted(0, 0, 0, -m_pageGap), Qt::AlignBottom | Qt::AlignHCenter, tr("Outside Print Area"));
        }
    }
}
}
