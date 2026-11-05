// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetItem input: pointer handling (including the row and column
// headers), hover comments, the wheel and keyboard navigation. The editor
// itself is the QML Tk.TextField, which answers Return/Tab/Escape through
// the item's commit/cancel/step invokables.

#include "spreadsheet_item.h"

#include "spreadsheet_document.h"
#include "calc_clipboard.h"
#include "calc_options.h"

#include "filter_apply.h"
#include "sheet.h"

#include <QCursor>
#include <QFontMetricsF>
#include <QHoverEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QWheelEvent>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {
constexpr qreal kMinCellSize = 8.0;
constexpr qreal kMaxCellSize = 2000.0;
} // namespace

// Widest rendered text in the column, clamped (the header double-click and
// Format > Optimal Width).
qreal SpreadsheetItem::autofitColumnWidth(int col) const
{
    const Sheet *sheet = activeSheet();
    if (sheet == nullptr) {
        return 96.0;
    }
    const Workbook &wb = *m_document->workbook();
    const QFontMetricsF metrics(m_font);
    qreal widest = 0;
    for (const auto &[packed, cell] : sheet->cells().asKeyValueRange()) {
        if (qint32(packed >> 32) != col || isBlank(cell.value)) {
            continue;
        }
        const CellAddr addr{qint32(packed & 0xffffffffu), qint32(col)};
        widest = qMax(widest, metrics.horizontalAdvance(m_document->displayTextAt(sheetIndex(), addr)));
        Q_UNUSED(wb);
    }
    // Autofit never squeezes below the default width or runs off the screen.
    return qBound(48.0, widest + 12.0, 600.0);
}

qint32 SpreadsheetItem::columnBoundaryAt(qreal x) const
{
    for (const Band &band : visibleColumnBands()) {
        if (std::abs(x - (band.pos + band.size)) <= kGripPx) {
            return band.index;
        }
    }
    return -1;
}

qint32 SpreadsheetItem::rowBoundaryAt(qreal y) const
{
    for (const Band &band : visibleRowBands()) {
        if (std::abs(y - (band.pos + band.size)) <= kGripPx) {
            return band.index;
        }
    }
    return -1;
}

qint32 SpreadsheetItem::filterButtonAt(const QPointF &gridPos) const
{
    const CellAddr cell = filterButtonCellAt(gridPos);
    return cell.isValid() ? cell.col : -1;
}

CellAddr SpreadsheetItem::filterButtonCellAt(const QPointF &gridPos) const
{
    const Sheet *sheet = activeSheet();
    if (sheet == nullptr) {
        return {};
    }
    // The sheet's filter and each table's: a button sits at the right edge of
    // a header cell, unless its column hides the button.
    for (const FilterView &view : filterViews(*sheet)) {
        const AutoFilter criteria = filterOf(*sheet, view);
        for (const Band &rowBand : visibleRowBands()) {
            if (rowBand.index != view.range.topLeft.row) {
                continue;
            }
            if (gridPos.y() < rowBand.pos || gridPos.y() > rowBand.pos + rowBand.size) {
                break;
            }
            for (const Band &colBand : visibleColumnBands()) {
                if (colBand.index < view.range.topLeft.col || colBand.index > view.range.bottomRight.col) {
                    continue;
                }
                const FilterColumn *column = criteria.column(colBand.index);
                if (column != nullptr && !column->showButton) {
                    continue;
                }
                const qreal right = colBand.pos + colBand.size;
                if (gridPos.x() >= right - kFilterButtonPx && gridPos.x() <= right) {
                    return {rowBand.index, colBand.index};
                }
            }
            break;
        }
    }
    return {};
}

void SpreadsheetItem::mousePressEvent(QMouseEvent *event)
{
    forceActiveFocus(Qt::MouseFocusReason);
    const QPointF pos = event->position();
    const bool extend = (event->modifiers() & Qt::ShiftModifier) != 0;
    const bool inColumnHeader = pos.y() >= colGutterPx() && pos.y() < headerHeight() && pos.x() >= headerWidth();
    const bool inRowHeader = pos.x() >= rowGutterPx() && pos.x() < headerWidth() && pos.y() >= headerHeight();
    const Sheet *sheet = activeSheet();
    event->accept();
    if (sheet == nullptr) {
        return;
    }
    // The outline gutter (M66): level buttons and +/- buttons.
    if (pos.x() < rowGutterPx() || pos.y() < colGutterPx()) {
        cancelEditor();
        if (!m_readOnly) {
            static_cast<void>(outlineClick(pos));
        }
        return;
    }
    if (pos.x() < headerWidth() && pos.y() < headerHeight()) {
        cancelEditor();
        selectUsedRange(); // the corner box selects the sheet
        return;
    }
    if (inColumnHeader) {
        cancelEditor();
        const qint32 boundary = columnBoundaryAt(pos.x() - headerWidth());
        if (boundary >= 0 && event->button() == Qt::LeftButton && !m_readOnly) {
            m_resizeColumn = boundary;
            m_resizeOriginal = sheet->columnWidth(boundary);
            m_resizeOrigin = pos.x();
            return;
        }
        // Ctrl+click on a header (or Add to Selection mode) adds the column as another area (M106).
        const bool addColumn = (event->modifiers() & Qt::ControlModifier) != 0 || m_addMode;
        if (addColumn) {
            m_extraAreas = selectionAreas();
            m_fixedAreas.clear();
            m_keepAreas = true;
        }
        selectColumn(cellAtPos({pos.x() - headerWidth(), 0}).col, extend);
        m_keepAreas = false;
        return;
    }
    if (inRowHeader) {
        cancelEditor();
        const qint32 boundary = rowBoundaryAt(pos.y() - headerHeight());
        if (boundary >= 0 && event->button() == Qt::LeftButton && !m_readOnly) {
            m_resizeRow = boundary;
            m_resizeOriginal = sheet->rowHeight(boundary);
            m_resizeOrigin = pos.y();
            return;
        }
        const bool addRow = (event->modifiers() & Qt::ControlModifier) != 0 || m_addMode;
        if (addRow) {
            m_extraAreas = selectionAreas();
            m_fixedAreas.clear();
            m_keepAreas = true;
        }
        selectRow(cellAtPos({0, pos.y() - headerHeight()}).row, extend);
        m_keepAreas = false;
        return;
    }
    cancelEditor();
    const QPointF gridPos = pos - QPointF(headerWidth(), headerHeight());
    // M82: a split bar is dragged, never clicked through; any other click
    // makes its pane the active one (the keyboard scrolls it).
    if (event->button() == Qt::LeftButton && splitBarAt(gridPos) != 0) {
        m_splitDrag = splitBarAt(gridPos);
        return;
    }
    m_activeRowPane = paneIndexAt(gridPos.y(), true);
    m_activeColPane = paneIndexAt(gridPos.x(), false);
    if (!m_readOnly && drawingPress(gridPos, event->button(), event->modifiers())) {
        if (event->button() == Qt::RightButton) emit contextMenuRequested(pos.x(), pos.y());
        return;
    }
    // M106 (D-123): the fill handle and the selection's border take the press first.
    if (m_pageLayout && !pageCellAt(gridPos)) {
        if (!m_readOnly && activeSheet()->display().whiteSpace && event->button() == Qt::LeftButton) {
            const auto rows = pagePanes(true), cols = pagePanes(false);
            for (const auto &row : rows) for (const auto &col : cols) {
                if (row.repeated || col.repeated || row.pageArea != col.pageArea) continue;
                const QRectF paper(col.paperStart, row.paperStart, col.paperEnd - col.paperStart, row.paperEnd - row.paperStart);
                const qreal top = row.paperStart + m_pageAxes.geometry.contentTopPt * m_zoom * 96.0 / 72.0;
                const qreal bottom = top + m_pageAxes.geometry.contentHeightPt * m_zoom * 96.0 / 72.0;
                if (paper.contains(gridPos) && (gridPos.y() < top || gridPos.y() > bottom)) {
                    emit pageHeaderFooterRequested(); return;
                }
            }
        }
        return; // paper gaps/margins never select a neighbouring cell
    }
    if (!m_readOnly && editDragPress(gridPos, event->button())) {
        return;
    }
    // The filter dropdown sits inside a header cell: test it before the
    // cell under it takes the click.
    if (event->button() == Qt::LeftButton && !m_readOnly) {
        const CellAddr filterCell = filterButtonCellAt(gridPos);
        if (filterCell.isValid()) {
            emit filterButtonClicked(int(filterCell.row), int(filterCell.col), pos.x(), pos.y());
            return;
        }
    }
    const CellAddr hit = cellAtPos(gridPos);
    // Ctrl+click follows a link (M66); a plain click selects, as always.
    if (event->button() == Qt::LeftButton && (event->modifiers() & Qt::ControlModifier) != 0 && hasLink(hit)) {
        setCursorCell(hit, false);
        emit linkActivated(int(hit.row), int(hit.col));
        return;
    }
    // M106: Ctrl+click (or any click while Add to Selection is on) adds an area.
    if (event->button() == Qt::LeftButton && !extend && ((event->modifiers() & Qt::ControlModifier) != 0 || m_addMode)) {
        m_extraAreas = selectionAreas();
        m_fixedAreas.clear();
        m_keepAreas = true;
        setCursorCell(hit, false);
        m_keepAreas = false;
        return;
    }
    if (event->button() == Qt::RightButton && !m_readOnly) {
        // A right-click inside the current selection keeps it: acting on a
        // multi-cell selection is the whole point of the context menu.
        if (!isSelected(hit)) {
            setCursorCell(hit, false);
        }
        emit contextMenuRequested(pos.x(), pos.y());
        return;
    }
    setCursorCell(hit, extend);
}

void SpreadsheetItem::mouseMoveEvent(QMouseEvent *event)
{
    const QPointF pos = event->position();
    Sheet *sheet = m_document != nullptr && m_document->workbook()->sheetCount() > 0
        ? &m_document->workbook()->sheetAt(sheetIndex())
        : nullptr;
    event->accept();
    if (sheet == nullptr) {
        return;
    }
    if (m_editDrag != EditDrag::None && (event->buttons() & Qt::LeftButton)) {
        editDragMove(pos - QPointF(headerWidth(), headerHeight())); // M106
        return;
    }
    if (m_splitDrag != 0) {
        // While dragging the bar stays inside the cell area; dropped at an
        // edge it goes away (mouseReleaseEvent).
        const QPointF gridPos = pos - QPointF(headerWidth(), headerHeight());
        if (m_splitDrag & 1) {
            setSplitX(qBound(qreal(30), gridPos.x() - kSplitBar / 2, viewportWidth() - 30 - kSplitBar));
        }
        if (m_splitDrag & 2) {
            setSplitY(qBound(qreal(30), gridPos.y() - kSplitBar / 2, viewportHeight() - 30 - kSplitBar));
        }
        return;
    }
    if (selectorMove(pos - QPointF(headerWidth(), headerHeight()), event->modifiers())) return;
    if (shapeMove(pos - QPointF(headerWidth(), headerHeight()), event->modifiers())) return;
    if (pictureMove(pos - QPointF(headerWidth(), headerHeight()), event->modifiers())) return;
    if (m_chartDrag.index >= 0) {
        chartMove(pos - QPointF(headerWidth(), headerHeight()));
        return;
    }
    if (m_resizeColumn >= 0) {
        const qreal width = qBound(kMinCellSize, m_resizeOriginal + (pos.x() - m_resizeOrigin) / renderZoom(),
                                   kMaxCellSize);
        // Live feedback writes straight to the sheet; the undoable step is
        // pushed on release from the ORIGINAL width.
        sheet->setColumnWidth(m_resizeColumn, width);
        updateScrollRanges();
        update();
        return;
    }
    if (m_resizeRow >= 0) {
        const qreal height = qBound(kMinCellSize, m_resizeOriginal + (pos.y() - m_resizeOrigin) / renderZoom(),
                                    kMaxCellSize);
        sheet->setRowHeight(m_resizeRow, height);
        updateScrollRanges();
        update();
        return;
    }
    if ((event->buttons() & Qt::LeftButton) && pos.x() >= headerWidth() && pos.y() >= headerHeight()) {
        if (m_pageLayout && !pageCellAt(pos - QPointF(headerWidth(), headerHeight()))) return;
        setCursorCell(cellAtPos(pos - QPointF(headerWidth(), headerHeight())), true);
    }
}

void SpreadsheetItem::mouseReleaseEvent(QMouseEvent *event)
{
    event->accept();
    if (m_editDrag != EditDrag::None) {
        editDragRelease(event->modifiers()); // M106: the fill handle or a move, reported
        return;
    }
    if (m_splitDrag != 0) {
        const QPointF gridPos = event->position() - QPointF(headerWidth(), headerHeight());
        const int bars = m_splitDrag;
        m_splitDrag = 0;
        if ((bars & 1) && (gridPos.x() < 20 || gridPos.x() > viewportWidth() - 20)) {
            setSplitX(0); // dropped at an edge: that bar goes away
        }
        if ((bars & 2) && (gridPos.y() < 20 || gridPos.y() > viewportHeight() - 20)) {
            setSplitY(0);
        }
        return;
    }
    if (!m_selectorDrag.id.isNull()) {
        selectorMove(event->position() - QPointF(headerWidth(), headerHeight()), event->modifiers());
        selectorRelease(); return;
    }
    if (shapeRelease()) return;
    if (pictureRelease()) return;
    if (chartRelease()) {
        return;
    }
    Sheet *sheet = m_document != nullptr && m_document->workbook()->sheetCount() > 0
        ? &m_document->workbook()->sheetAt(sheetIndex())
        : nullptr;
    if (sheet == nullptr) {
        return;
    }
    if (m_resizeColumn >= 0) {
        const qreal applied = sheet->columnWidth(m_resizeColumn);
        // AGENT-GUARD: put the original size back before reporting the new
        // one — the undo snapshot the host is about to take would otherwise
        // already contain the change and Ctrl+Z would do nothing.
        sheet->setColumnWidth(m_resizeColumn, m_resizeOriginal);
        const qint32 col = m_resizeColumn;
        m_resizeColumn = -1;
        emit columnWidthChanged(col, applied);
        return;
    }
    if (m_resizeRow >= 0) {
        const qreal applied = sheet->rowHeight(m_resizeRow);
        sheet->setRowHeight(m_resizeRow, m_resizeOriginal);
        const qint32 row = m_resizeRow;
        m_resizeRow = -1;
        emit rowHeightChanged(row, applied);
        return;
    }
    emit selectionReleased(selectionRange()); // M107: the Format Painter paints here
}

void SpreadsheetItem::mouseDoubleClickEvent(QMouseEvent *event)
{
    const QPointF pos = event->position();
    event->accept();
    if (pos.y() < headerHeight() && pos.x() >= headerWidth()) {
        const qint32 boundary = columnBoundaryAt(pos.x() - headerWidth());
        if (boundary >= 0 && !m_readOnly) {
            emit columnWidthChanged(boundary, autofitColumnWidth(boundary));
        }
        return;
    }
    if (pos.x() >= headerWidth() && pos.y() >= headerHeight()) {
        // M82: a double click on a split bar takes it away, as in Excel.
        if (const int bars = splitBarAt(pos - QPointF(headerWidth(), headerHeight())); bars != 0) {
            if (bars & 1) {
                setSplitX(0);
            }
            if (bars & 2) {
                setSplitY(0);
            }
            return;
        }
        // M105: a double click on a chart opens its Format pane (Excel).
        if (!m_readOnly && m_selectedChart >= 0 && chartAt(pos.x(), pos.y()) == m_selectedChart) {
            emit chartActivated(m_selectedChart);
            return;
        }
        if (!m_readOnly && !m_selectedSelector.isNull() && selectorAt(pos.x(), pos.y()) == m_selectedSelector) {
            m_selectorDrag = {}; emit selectorSettingsRequested(m_selectedSelector); return;
        }
        if (!m_readOnly && !m_selectedShape.isNull() && shapeAt(pos.x(), pos.y()) == m_selectedShape) {
            m_shapeDrag = {}; emit shapeActivated(m_selectedShape); return;
        }
        if (!m_readOnly && !m_selectedPicture.isNull() && pictureAt(pos.x(), pos.y()) == m_selectedPicture) {
            m_pictureDrag = {}; emit pictureActivated(m_selectedPicture); return;
        }
        // M106: a double click on the fill handle fills down to the end of the data beside it.
        if (overFillHandle(pos - QPointF(headerWidth(), headerHeight()))) {
            emit fillDoubleClicked(selectionRange());
            return;
        }
        if (m_pageLayout && !pageCellAt(pos - QPointF(headerWidth(), headerHeight()))) return;
        const CellAddr at = cellAtPos(pos - QPointF(headerWidth(), headerHeight()));
        setCursorCell(at);
        if (m_document != nullptr
            && CalcEng::pivotAt(*m_document->workbook(), sheetIndex(), at).isValid()) {
            emit pivotCellActivated(at.row, at.col); // a PivotTable's output is not typed into (M74)
            return;
        }
        startEditor();
    }
}

void SpreadsheetItem::hoverMoveEvent(QHoverEvent *event)
{
    const QPointF pos = event->position();
    // Resize affordance: the pointer says where the grab band is.
    if (pos.y() < headerHeight() && pos.x() >= headerWidth()) {
        setCursor(QCursor(columnBoundaryAt(pos.x() - headerWidth()) >= 0 ? Qt::SplitHCursor : Qt::ArrowCursor));
    } else if (pos.x() < headerWidth() && pos.y() >= headerHeight()) {
        setCursor(QCursor(rowBoundaryAt(pos.y() - headerHeight()) >= 0 ? Qt::SplitVCursor : Qt::ArrowCursor));
    } else if (selectorHover(pos - QPointF(headerWidth(), headerHeight()))) {
        // Selector hover uses detached layout rectangles, never report queries.
    } else if (int handle = -1; chartHit(pos - QPointF(headerWidth(), headerHeight()), &handle) >= 0) {
        // M105: a chart moves by its body and resizes by its handles.
        static const Qt::CursorShape shapes[] = {Qt::SizeFDiagCursor, Qt::SizeVerCursor, Qt::SizeBDiagCursor, Qt::SizeHorCursor,
                                                 Qt::SizeFDiagCursor, Qt::SizeVerCursor, Qt::SizeBDiagCursor, Qt::SizeHorCursor};
        setCursor(QCursor(handle >= 0 ? shapes[handle] : Qt::SizeAllCursor));
    } else if (overFillHandle(pos - QPointF(headerWidth(), headerHeight()))) {
        setCursor(QCursor(Qt::CrossCursor)); // M106: the fill handle
    } else if (overSelectionBorder(pos - QPointF(headerWidth(), headerHeight()))) {
        setCursor(QCursor(Qt::SizeAllCursor)); // M106: drag the selection by its border
    } else {
        const int bars = splitBarAt(pos - QPointF(headerWidth(), headerHeight()));
        setCursor(QCursor(bars == 3 ? Qt::SizeAllCursor : bars == 1 ? Qt::SplitHCursor
                                                        : bars == 2 ? Qt::SplitVCursor : Qt::ArrowCursor));
    }
    // Cell comments as a hover tooltip (the QML shows a Tk.ToolTip).
    QString comment;
    const Sheet *sheet = activeSheet();
    if (sheet != nullptr && pos.x() >= headerWidth() && pos.y() >= headerHeight()
        && (!m_pageLayout || pageCellAt(pos - QPointF(headerWidth(), headerHeight())))) {
        const CellAddr addr = cellAtPos(pos - QPointF(headerWidth(), headerHeight()));
        if (const auto *thread = commentThreadAt(sheet->threadedComments(), addr)) {
            comment = commentThreadTranscript(sheet->threadedComments(), thread->id);
            if (thread->done) comment += QStringLiteral("\n") + tr("Resolved");
        } else if (const CellComment *found = sheet->commentAt(addr)) {
            comment = found->author.isEmpty()
                ? found->text
                : QStringLiteral("%1:\n%2").arg(found->author, found->text);
        } else {
            comment = linkTip(addr); // where a link goes (M66)
        }
    }
    if (comment != m_hoverComment || (!comment.isEmpty() && pos != m_hoverPoint)) {
        m_hoverComment = comment;
        m_hoverPoint = pos;
        emit hoverChanged();
    }
}

void SpreadsheetItem::hoverLeaveEvent(QHoverEvent *event)
{
    Q_UNUSED(event);
    m_hoveredSelector = {}; m_selectorHover = -1; update();
    if (!m_hoverComment.isEmpty()) {
        m_hoverComment.clear();
        emit hoverChanged();
    }
}

void SpreadsheetItem::wheelEvent(QWheelEvent *event)
{
    // Ctrl+wheel zooms (View ▸ Zoom does the same), Shift+wheel scrolls
    // sideways, a plain wheel scrolls rows. Pixel deltas from a touchpad
    // win over the angle steps.
    const QPoint pixels = event->pixelDelta();
    const QPoint angle = event->angleDelta();
    if ((event->modifiers() & Qt::ControlModifier) || CalcOptions::instance().wheelZoom()) {
        const int steps = angle.y() / 120;
        if (steps != 0) {
            setZoom(m_zoom * (steps > 0 ? 1.25 : 0.8));
        }
        event->accept();
        return;
    }
    if (!m_readOnly) {
        const auto selected = selectorAt(event->position().x(), event->position().y());
        const int delta = pixels.isNull() ? angle.y() : pixels.y();
        if (!selected.isNull() && delta != 0) {
            emit selectorActionRequested(selected, {{QStringLiteral("kind"), int(delta > 0 ? CalcEng::SelectorHitKind::Previous : CalcEng::SelectorHitKind::Next)}}, int(event->modifiers()));
            event->accept(); return;
        }
    }
    qreal dx = 0;
    qreal dy = 0;
    if (!pixels.isNull()) {
        dx = -pixels.x();
        dy = -pixels.y();
    } else {
        dy = -(angle.y() / 120.0) * kDefaultRowPx * 3 * m_zoom;
        dx = -(angle.x() / 120.0) * 96.0 * m_zoom;
    }
    if (event->modifiers() & Qt::ShiftModifier) {
        std::swap(dx, dy);
    }
    // The pane under the pointer scrolls (M82: a split's panes each have
    // their own scroll; under a freeze only the scrolling part moves).
    const QPointF gridPos = event->position() - QPointF(headerWidth(), headerHeight());
    const QVector<AxisPane> rowList = panes(true);
    const QVector<AxisPane> colList = panes(false);
    int rowPane = paneIndexAt(gridPos.y(), true);
    int colPane = paneIndexAt(gridPos.x(), false);
    if (!rowList.at(rowPane).scrolls) {
        rowPane = int(rowList.size()) - 1;
    }
    if (!colList.at(colPane).scrolls) {
        colPane = int(colList.size()) - 1;
    }
    scrollPaneTo(colPane, false, colList.at(colPane).scroll + dx);
    scrollPaneTo(rowPane, true, rowList.at(rowPane).scroll + dy);
    event->accept();
}

void SpreadsheetItem::keyPressEvent(QKeyEvent *event)
{
    if (m_editing || m_document == nullptr) {
        // The QML field has focus while editing; nothing arrives here.
        event->ignore();
        return;
    }
    const bool extend = (event->modifiers() & Qt::ShiftModifier) != 0;
    const bool control = (event->modifiers() & Qt::ControlModifier) != 0;
    const CellRange used = usedRange();
    event->accept();
    if (!m_readOnly && !m_selectedSelector.isNull()) {
        if (!selectorKey(event)) event->ignore();
        return; // Object input must never start editing the latent cell selection.
    }
    if (!m_selectedShape.isNull() && !m_readOnly) {
        if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) { emit shapeDeleteRequested(m_selectedShape); return; }
        if (event->key() == Qt::Key_Escape) { selectShape({}); cancelPendingCut(); emit escapePressed(); return; }
        if (event->key() >= Qt::Key_Left && event->key() <= Qt::Key_Down) {
            const int step = control ? 10 : 1;
            const int dx = event->key() == Qt::Key_Left ? -step : event->key() == Qt::Key_Right ? step : 0;
            const int dy = event->key() == Qt::Key_Up ? -step : event->key() == Qt::Key_Down ? step : 0;
            emit shapeNudgeRequested(m_selectedShape, dx, dy); return;
        }
        if (event->key() == Qt::Key_Tab || event->key() == Qt::Key_Backtab) {
            QList<QUuid> shapes;
            for (const auto &image : m_document->workbook()->shapes)
                if (image.sheet == sheetIndex() && !image.hidden && image.isValid()) shapes.append(image.id);
            if (!shapes.isEmpty()) {
                const int direction = extend || event->key() == Qt::Key_Backtab ? -1 : 1;
                const int index = shapes.indexOf(m_selectedShape);
                selectShape(shapes.at((index + direction + shapes.size()) % shapes.size()));
            }
            return;
        }
        if (event->key() == Qt::Key_F2 || (!control && !event->text().isEmpty() && event->text().at(0).isPrint())) {
            emit shapeTextRequested(m_selectedShape, event->key() == Qt::Key_F2 ? QString() : event->text()); return;
        }
        event->ignore(); return;
    }
    if (!m_selectedPicture.isNull() && !m_readOnly) {
        if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) { emit pictureDeleteRequested(m_selectedPicture); return; }
        if (event->key() == Qt::Key_Escape) { selectPicture({}); cancelPendingCut(); emit escapePressed(); return; }
        if (event->key() >= Qt::Key_Left && event->key() <= Qt::Key_Down) {
            const int step = control ? 10 : 1;
            const int dx = event->key() == Qt::Key_Left ? -step : event->key() == Qt::Key_Right ? step : 0;
            const int dy = event->key() == Qt::Key_Up ? -step : event->key() == Qt::Key_Down ? step : 0;
            emit pictureNudgeRequested(m_selectedPicture, dx, dy); return;
        }
        if (event->key() == Qt::Key_Tab || event->key() == Qt::Key_Backtab) {
            QList<QUuid> pictures;
            for (const auto &image : m_document->workbook()->images)
                if (image.sheet == sheetIndex() && !image.hidden && image.isValid()) pictures.append(image.id);
            if (!pictures.isEmpty()) {
                const int direction = extend || event->key() == Qt::Key_Backtab ? -1 : 1;
                const int index = pictures.indexOf(m_selectedPicture);
                selectPicture(pictures.at((index + direction + pictures.size()) % pictures.size()));
            }
            return;
        }
        // Typing while an object is selected must not replace the cell beneath it.
        event->ignore(); return;
    }
    // M105: a selected chart takes Delete and Escape (the cells keep the rest).
    if (m_selectedChart >= 0 && !m_readOnly) {
        if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
            emit chartDeleteRequested(m_selectedChart);
            return;
        }
        if (event->key() == Qt::Key_Escape) {
            selectChart(-1);
            return;
        }
    }
    switch (event->key()) {
    case Qt::Key_Escape:
        cancelPendingCut();
        emit escapePressed(); // M107: puts the Format Painter down
        return;
    // Arrows step over hidden rows and columns, as in Excel (M66).
    case Qt::Key_Left:
    case Qt::Key_Backtab:
        setCursorCell(CellAddr{m_cursor.row, visibleStep(m_cursor.col, -1, false)}, extend);
        return;
    case Qt::Key_Right:
    case Qt::Key_Tab:
        setCursorCell(CellAddr{m_cursor.row, visibleStep(m_cursor.col, 1, false)}, extend);
        return;
    case Qt::Key_Up:
        setCursorCell(CellAddr{visibleStep(m_cursor.row, -1, true), m_cursor.col}, extend);
        return;
    case Qt::Key_Down:
        setCursorCell(CellAddr{visibleStep(m_cursor.row, 1, true), m_cursor.col}, extend);
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        enterStep(extend); return;
    case Qt::Key_PageDown:
        setCursorCell(CellAddr{m_cursor.row + 20, m_cursor.col}, extend);
        return;
    case Qt::Key_PageUp:
        setCursorCell(CellAddr{m_cursor.row - 20, m_cursor.col}, extend);
        return;
    case Qt::Key_Home:
        setCursorCell(control ? CellAddr{0, 0} : CellAddr{m_cursor.row, 0}, extend);
        return;
    case Qt::Key_End:
        // Ctrl+End is "the far corner of the data".
        setCursorCell(control && used.isValid()
                          ? used.bottomRight
                          : CellAddr{m_cursor.row, used.isValid() ? used.bottomRight.col : m_cursor.col},
                      extend);
        return;
    case Qt::Key_Delete:
    case Qt::Key_Backspace:
        // AGENT-GUARD: the item never mutates the document; the host owns
        // the undo step.
        if (!m_readOnly) {
            emit clearRequested(selectionRange());
        }
        return;
    case Qt::Key_F2:
        startEditor();
        return;
    default:
        break;
    }
    const QString text = event->text();
    if (!text.isEmpty() && text.at(0).isPrint() && !control
        && !(event->modifiers() & Qt::AltModifier)) {
        startEditorWith(text);
        return;
    }
    event->ignore();
}

} // namespace QindaOffice::Apps::QindaCalc
