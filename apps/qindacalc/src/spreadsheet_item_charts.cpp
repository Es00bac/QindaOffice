// SPDX-License-Identifier: GPL-3.0-or-later
// Charts on the sheet (M105, D-122): the grid draws each chart of the active
// sheet where its anchor puts it — over the cells it covers, scrolling and
// freezing with them — from the chart's DrawingML tree and the live cells
// (chart_data.h → office_chart's painter, one painter for screen, print and
// the dialogs' previews). A click selects a chart (frame and eight grab
// handles), a drag moves or resizes it (live in the item, one undo step when
// released, through the host), Delete removes it, Escape lets go.
//
// AGENT-GUARD: the item never mutates the document here, like the header
// resize it is modelled on: a drag only changes `m_chartDrag.live` and asks
// the host through chartGeometryRequested on release.

#include "spreadsheet_item.h"

#include "spreadsheet_document.h"

#include "chart_data.h"
#include "chart_paint.h"
#include "number_format.h"

#include <QKeyEvent>
#include <QPainter>

#include <cmath>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

constexpr qreal kHandle = 6;     // handle size in pixels
constexpr qreal kHandleHit = 8;  // and its grab radius
constexpr qreal kMinChart = 60;

// The eight handles clockwise from the top left: corner, edge, corner, ...
QPointF handlePoint(const QRectF &r, int handle)
{
    switch (handle) {
    case 0: return r.topLeft();
    case 1: return {r.center().x(), r.top()};
    case 2: return r.topRight();
    case 3: return {r.right(), r.center().y()};
    case 4: return r.bottomRight();
    case 5: return {r.center().x(), r.bottom()};
    case 6: return r.bottomLeft();
    default: return {r.left(), r.center().y()};
    }
}

} // namespace

// AGENT-GUARD: Delete is also the shortcut of Clear Contents (calc_host_structure.cpp),
// a window shortcut that is delivered BEFORE keyPressEvent unless the item in focus
// accepts the ShortcutOverride. A selected chart takes Delete, Backspace and Escape
// here, or Delete would clear the cells under the cursor and leave the chart standing.
bool SpreadsheetItem::event(QEvent *event)
{
    if (event->type() == QEvent::ShortcutOverride && (m_selectedChart >= 0 || !m_selectedPicture.isNull() || !m_selectedShape.isNull()) && !m_readOnly) {
        const int key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Delete || key == Qt::Key_Backspace || key == Qt::Key_Escape
            || ((!m_selectedPicture.isNull() || !m_selectedShape.isNull()) && key >= Qt::Key_Left && key <= Qt::Key_Down)) {
            event->accept();
            return true;
        }
    }
    return QQuickPaintedItem::event(event);
}

void SpreadsheetItem::invalidateCharts()
{
    m_chartModels.clear();
    if (m_selectedChart >= 0 && m_document != nullptr) {
        const auto &charts = m_document->workbook()->charts;
        if (m_selectedChart >= charts.size() || charts.at(m_selectedChart).sheet != sheetIndex()) {
            m_selectedChart = -1;
            emit selectedChartChanged();
        }
    }
    update();
}

void SpreadsheetItem::selectChart(int index)
{
    if (index >= 0) { selectPicture({}); selectShape({}); }
    if (m_document != nullptr) {
        const auto &charts = m_document->workbook()->charts;
        if (index >= charts.size() || (index >= 0 && charts.at(index).sheet != sheetIndex())) {
            index = -1;
        }
    }
    if (index < -1) {
        index = -1;
    }
    if (index == m_selectedChart) {
        return;
    }
    m_selectedChart = index;
    emit selectedChartChanged();
    update();
}

QRectF SpreadsheetItem::chartGridRect(const ChartSpec &chart) const
{
    const QRectF anchor = cellRect({chart.anchorRow, chart.anchorCol});
    return QRectF(anchor.topLeft() + QPointF(chart.offsetX * m_zoom, chart.offsetY * m_zoom),
                  QSizeF(chart.widthPx * m_zoom, chart.heightPx * m_zoom));
}

QRectF SpreadsheetItem::chartItemRect(int index) const
{
    if (m_document == nullptr) {
        return {};
    }
    const auto &charts = m_document->workbook()->charts;
    if (index < 0 || index >= charts.size() || charts.at(index).sheet != sheetIndex()) {
        return {};
    }
    const QRectF grid = m_chartDrag.index == index ? m_chartDrag.live : chartGridRect(charts.at(index));
    return grid.translated(headerWidth(), headerHeight());
}

QPointF SpreadsheetItem::chartHandle(int handle) const
{
    return m_selectedChart < 0 ? QPointF() : handlePoint(chartItemRect(m_selectedChart), qBound(0, handle, 7));
}

void SpreadsheetItem::paintCharts(QPainter &p)
{
    if (m_document == nullptr) {
        return;
    }
    const Workbook *book = m_document->workbook();
    const qint32 active = sheetIndex();
    if (book->sheetAt(active).isChartSheet()) {
        return; // a chart sheet shows its chart in the grid's place (CalcGrid.qml)
    }
    const QRectF visible = p.clipBoundingRect();
    for (int i = 0; i < book->charts.size(); ++i) {
        const ChartSpec &spec = book->charts.at(i);
        if (spec.sheet != active) {
            continue;
        }
        const QRectF rect = m_chartDrag.index == i ? m_chartDrag.live : chartGridRect(spec);
        if (!rect.intersects(visible)) {
            continue;
        }
        auto it = m_chartModels.find(i);
        if (it == m_chartModels.end()) {
            it = m_chartModels.insert(i, chartModel(spec, *book));
        }
        Chart::PaintOptions options;
        options.pointScale = 96.0 / 72.0 * m_zoom;
        options.surface = Qt::white;
        options.formatter = [](double value, const QString &code) { return formatWithCode(Value(value), code.isEmpty() ? QStringLiteral("General") : code).text; };
        p.save();
        p.setClipRect(rect.intersected(visible));
        Chart::paint(&p, rect, it.value(), options);
        p.restore();
        if (i == m_selectedChart) {
            p.save();
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(m_cursorColor, 1.5));
            p.drawRect(rect);
            p.setPen(QPen(m_cursorColor, 1));
            p.setBrush(Qt::white);
            for (int h = 0; h < 8; ++h) {
                const QPointF at = handlePoint(rect, h);
                p.drawRect(QRectF(at.x() - kHandle / 2, at.y() - kHandle / 2, kHandle, kHandle));
            }
            p.restore();
        }
    }
}

int SpreadsheetItem::chartHit(const QPointF &gridPos, int *handle) const
{
    *handle = -1;
    if (m_document == nullptr) {
        return -1;
    }
    const Workbook *book = m_document->workbook();
    const qint32 active = sheetIndex();
    if (book->sheetAt(active).isChartSheet()) {
        return -1;
    }
    // The selected chart's handles reach a little outside its frame.
    if (m_selectedChart >= 0 && m_selectedChart < book->charts.size() && book->charts.at(m_selectedChart).sheet == active) {
        const QRectF rect = chartGridRect(book->charts.at(m_selectedChart));
        for (int h = 0; h < 8; ++h) {
            const QPointF at = handlePoint(rect, h);
            if (std::abs(gridPos.x() - at.x()) <= kHandleHit && std::abs(gridPos.y() - at.y()) <= kHandleHit) {
                *handle = h;
                return m_selectedChart;
            }
        }
    }
    for (int i = int(book->charts.size()) - 1; i >= 0; --i) {
        if (book->charts.at(i).sheet == active && chartGridRect(book->charts.at(i)).contains(gridPos)) {
            return i;
        }
    }
    return -1;
}

int SpreadsheetItem::chartAt(qreal x, qreal y) const
{
    int handle = -1;
    return chartHit(QPointF(x, y) - QPointF(headerWidth(), headerHeight()), &handle);
}

bool SpreadsheetItem::chartPress(const QPointF &gridPos, Qt::MouseButton button)
{
    int handle = -1;
    const int hit = chartHit(gridPos, &handle);
    if (hit < 0) {
        selectChart(-1);
        return false;
    }
    selectChart(hit);
    if (button == Qt::LeftButton) {
        m_chartDrag = ChartDrag{hit, handle, gridPos, chartGridRect(m_document->workbook()->charts.at(hit)), {}};
        m_chartDrag.live = m_chartDrag.original;
    }
    return true;
}

bool SpreadsheetItem::chartMove(const QPointF &gridPos)
{
    if (m_chartDrag.index < 0) {
        return false;
    }
    const QPointF delta = gridPos - m_chartDrag.origin;
    QRectF r = m_chartDrag.original;
    if (m_chartDrag.handle < 0) {
        r.translate(delta);
    } else {
        // Handles 0..7: top-left, top, top-right, right, bottom-right, bottom, bottom-left, left.
        const int h = m_chartDrag.handle;
        const bool left = h == 0 || h == 6 || h == 7;
        const bool right = h == 2 || h == 3 || h == 4;
        const bool top = h == 0 || h == 1 || h == 2;
        const bool bottom = h == 4 || h == 5 || h == 6;
        if (left) {
            r.setLeft(qMin(r.left() + delta.x(), r.right() - kMinChart));
        }
        if (right) {
            r.setRight(qMax(r.right() + delta.x(), r.left() + kMinChart));
        }
        if (top) {
            r.setTop(qMin(r.top() + delta.y(), r.bottom() - kMinChart));
        }
        if (bottom) {
            r.setBottom(qMax(r.bottom() + delta.y(), r.top() + kMinChart));
        }
    }
    m_chartDrag.live = r;
    update();
    return true;
}

bool SpreadsheetItem::chartRelease()
{
    if (m_chartDrag.index < 0) {
        return false;
    }
    const ChartDrag drag = m_chartDrag;
    m_chartDrag = ChartDrag();
    if (drag.live != drag.original && m_document != nullptr) {
        // The frame's top left lands in a cell; what is left over is the offset.
        const CellAddr cell = cellAtPos(drag.live.topLeft() + QPointF(1, 1));
        const QRectF cellFrame = cellRect(cell);
        const int dx = qMax(0, int((drag.live.left() - cellFrame.left()) / m_zoom));
        const int dy = qMax(0, int((drag.live.top() - cellFrame.top()) / m_zoom));
        emit chartGeometryRequested(drag.index, cell.row, cell.col, dx, dy, int(drag.live.width() / m_zoom), int(drag.live.height() / m_zoom));
    }
    update();
    return true;
}

} // namespace QindaOffice::Apps::QindaCalc
