// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "calc_drawing_theme.h"
#include "selector_paint.h"

// The QindaCalc grid as a QtQuick item (conversion plan §5.2): a
// QQuickPaintedItem over the sparse engine, painting only the visible
// cells so 100k-cell sheets stay responsive. Single rectangular selection,
// keyboard navigation, row/column headers with boundary drags, frozen
// panes, autofilter buttons, comment markers; the in-cell editor is a
// Tk.TextField the QML grid places at `editorRect` and commits through
// commitEditor(). Scrolling is the item's own `scrollX/scrollY`, bound to
// two Tk.ScrollBars in CalcGrid.qml.
//
// AGENT-CONTRACT: the item never mutates the document except for the live
// header-resize feedback, which is rolled back before the signal
// (spreadsheet_item_input.cpp). Cell content is painted in fixed document
// colours (paper white, black text: D-004); the chrome colours (headers,
// selection, cursor, grid lines) are properties the QML binds to Tk.Theme.
//
// M82 (D-091): the grid is cut into PANES — one, the frozen and the
// scrolling part of each axis, or the two sides of a Split (View ▸ Split:
// four panes, each pair scrolling on its own, the bars dragged) — and each
// pane is painted on its own with Excel's text overflow
// (calc_text_overflow.h). Split is the window's view state, like the zoom:
// never the document's, never an undo step.
//
// Files: spreadsheet_item.cpp (geometry, cursor, scroll, editor contract),
// spreadsheet_item_panes.cpp (panes, Split), spreadsheet_item_paint.cpp,
// spreadsheet_item_cells.cpp (the cells of a pane), spreadsheet_item_input.cpp.

#include "calc_audit_view.h"
#include "calc_header_assets.h"
#include "error_check.h"
#include "chart_model.h"
#include "pivot_style.h"
#include "page_layout.h"
#include "value.h"
#include "workbook.h"

#include <QColor>
#include <QFont>
#include <QHash>
#include <QImage>
#include <QQuickPaintedItem>
#include <QPointer>
#include <QSharedPointer>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <optional>

namespace CalcEng = QindaOffice::Calc;
namespace QindaOffice::Apps::QindaCalc {

class SpreadsheetDocument;

class SpreadsheetItem : public QQuickPaintedItem {
    QTimer m_cutAnimation;
    qreal m_cutDashOffset = 0;
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int cursorRow READ cursorRow NOTIFY cursorChanged)
    Q_PROPERTY(int cursorCol READ cursorCol NOTIFY cursorChanged)
    Q_PROPERTY(QString cursorText READ cursorText NOTIFY cursorChanged)
    Q_PROPERTY(QString selectionText READ selectionText NOTIFY cursorChanged)
    Q_PROPERTY(QString formulaText READ formulaText NOTIFY cursorChanged)
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY zoomChanged)
    Q_PROPERTY(bool pageLayout READ pageLayout WRITE setPageLayout NOTIFY pageLayoutChanged)
    Q_PROPERTY(qreal renderZoom READ renderZoom NOTIFY pageViewChanged)
    Q_PROPERTY(qreal pageGap READ pageGap WRITE setPageGap NOTIFY pageViewChanged)
    Q_PROPERTY(QVariantMap pageMetrics READ pageMetrics NOTIFY pageViewChanged)
    Q_PROPERTY(qreal scrollX READ scrollX WRITE setScrollX NOTIFY scrollChanged)
    Q_PROPERTY(qreal scrollY READ scrollY WRITE setScrollY NOTIFY scrollChanged)
    // Total scrollable extent (px at the current zoom) and the visible
    // part of it, for the scroll bars.
    Q_PROPERTY(qreal scrollWidth READ scrollWidth NOTIFY scrollChanged)
    Q_PROPERTY(qreal scrollHeight READ scrollHeight NOTIFY scrollChanged)
    Q_PROPERTY(qreal viewportWidth READ viewportWidth NOTIFY scrollChanged)
    Q_PROPERTY(qreal viewportHeight READ viewportHeight NOTIFY scrollChanged)
    // M82: View ▸ Split. splitX / splitY: where the vertical / horizontal
    // bar starts in the cell area (0 = that split is off); the left and top
    // panes scroll by splitScrollX / splitScrollY, the others by scrollX /
    // scrollY (the scroll bars the window always shows).
    Q_PROPERTY(bool split READ isSplit NOTIFY splitChanged)
    Q_PROPERTY(qreal splitX READ splitX WRITE setSplitX NOTIFY splitChanged)
    Q_PROPERTY(qreal splitY READ splitY WRITE setSplitY NOTIFY splitChanged)
    Q_PROPERTY(qreal splitScrollX READ splitScrollX WRITE setSplitScrollX NOTIFY scrollChanged)
    Q_PROPERTY(qreal splitScrollY READ splitScrollY WRITE setSplitScrollY NOTIFY scrollChanged)
    // The bars in ITEM coordinates (the headers included), for the window's
    // second pair of scroll bars; 0 while that split is off.
    Q_PROPERTY(qreal splitBarX READ splitBarX NOTIFY splitChanged)
    Q_PROPERTY(qreal splitBarY READ splitBarY NOTIFY splitChanged)
    Q_PROPERTY(qreal splitBarWidth READ splitBarWidth CONSTANT)
    // M82: View ▸ New Window's grid (CalcViewWindows.qml): the sheet it
    // shows by name (empty: the document's active sheet, as the document
    // window's grid does) and whether it only views — no editor, no edit,
    // no resize; its selection, scroll, zoom and Split are its own.
    Q_PROPERTY(QString viewSheet READ viewSheet WRITE setViewSheet NOTIFY viewSheetChanged)
    Q_PROPERTY(bool readOnly READ isReadOnly WRITE setReadOnly NOTIFY readOnlyChanged)
    Q_PROPERTY(bool editing READ isEditing NOTIFY editingChanged)
    Q_PROPERTY(QRectF editorRect READ editorRect NOTIFY editorGeometryChanged)
    Q_PROPERTY(QString editorText READ editorText NOTIFY editingChanged)
    Q_PROPERTY(bool editorSelectAll READ editorSelectAll NOTIFY editingChanged)
    Q_PROPERTY(QFont cellFont READ cellFont WRITE setCellFont NOTIFY cellFontChanged)
    Q_PROPERTY(QString hoverComment READ hoverComment NOTIFY hoverChanged)
    Q_PROPERTY(QPointF hoverPoint READ hoverPoint NOTIFY hoverChanged)
    // Chrome colours (Tk.Theme roles, bound from QML).
    Q_PROPERTY(QColor headerColor READ headerColor WRITE setHeaderColor NOTIFY chromeChanged)
    Q_PROPERTY(QColor headerTextColor READ headerTextColor WRITE setHeaderTextColor NOTIFY chromeChanged)
    Q_PROPERTY(QColor headerLineColor READ headerLineColor WRITE setHeaderLineColor NOTIFY chromeChanged)
    Q_PROPERTY(QColor selectionColor READ selectionColor WRITE setSelectionColor NOTIFY chromeChanged)
    Q_PROPERTY(QColor cursorColor READ cursorColor WRITE setCursorColor NOTIFY chromeChanged)
    // M105 (D-122): the chart selected on the sheet (its index in the
    // workbook's charts), -1 when none.
    Q_PROPERTY(int selectedChart READ selectedChart NOTIFY selectedChartChanged)
    Q_PROPERTY(QUuid selectedPicture READ selectedPicture NOTIFY selectedPictureChanged)
    Q_PROPERTY(QUuid selectedShape READ selectedShape NOTIFY selectedShapeChanged)
    Q_PROPERTY(QUuid selectedSelector READ selectedSelector NOTIFY selectedSelectorChanged)
public:
    // What the selection was made of (M66): Data ▸ Group groups the
    // columns of a selection made from the column headers, else rows.
    enum SelectionKind { CellSelection, RowSelection, ColumnSelection };
    Q_ENUM(SelectionKind)

    explicit SpreadsheetItem(QQuickItem *parent = nullptr);

    void setDocument(SpreadsheetDocument *document);
    // GUI-thread visual preview only. Caller owns the detached document;
    // editing, selection, undo and persistence keep the real document.
    void setVisualPreview(SpreadsheetDocument *document);
    [[nodiscard]] bool hasVisualPreview() const { return !m_visualPreview.isNull(); }
    [[nodiscard]] SpreadsheetDocument *document() const { return m_document; }

    // ---- cursor and selection ----
    [[nodiscard]] CalcEng::CellAddr anchor() const { return m_anchor; }
    [[nodiscard]] CalcEng::CellAddr cursorCell() const { return m_cursor; }
    [[nodiscard]] int cursorRow() const { return m_cursor.row; }
    [[nodiscard]] int cursorCol() const { return m_cursor.col; }
    [[nodiscard]] QString cursorText() const;
    [[nodiscard]] QString selectionText() const;
    [[nodiscard]] QString formulaText() const;
    Q_INVOKABLE void setCursorCell(int row, int col, bool extendSelection = false);
    Q_INVOKABLE void enterStep(bool reverse = false);
    void setCursorCell(const CalcEng::CellAddr &addr, bool extendSelection = false);
    // Active area's rectangle, independent of an imported interior cursor.
    [[nodiscard]] CalcEng::CellRange selectionRange() const;
    [[nodiscard]] SelectionKind selectionKind() const { return m_selectionKind; }
    // The populated block of the active sheet, or an invalid range.
    [[nodiscard]] CalcEng::CellRange usedRange() const;
    Q_INVOKABLE void selectUsedRange();
    // Whole-row / whole-column selection, bounded by the USED range (a
    // literal million-row selection would hang every range command).
    Q_INVOKABLE void selectColumn(int col, bool extendSelection);
    Q_INVOKABLE void selectRow(int row, bool extendSelection);

    // ---- M105 (D-122): charts on the sheet (spreadsheet_item_charts.cpp) ----
    [[nodiscard]] int selectedChart() const { return m_selectedChart; }
    Q_INVOKABLE void selectChart(int index);
    // The chart under an item-coordinate point (the topmost), -1 when none.
    Q_INVOKABLE int chartAt(qreal x, qreal y) const;
    // A chart's frame in item coordinates (headers included); empty when it
    // is not on the sheet shown.
    Q_INVOKABLE QRectF chartItemRect(int index) const;
    // Test seam: the grab handle (0..7, clockwise from the top left) of the
    // selected chart, in item coordinates.
    Q_INVOKABLE QPointF chartHandle(int handle) const;
    QUuid selectedPicture() const { return m_selectedPicture; }
    Q_INVOKABLE void selectPicture(const QUuid &id);
    Q_INVOKABLE QUuid pictureAt(qreal x, qreal y) const;
    Q_INVOKABLE QRectF pictureItemRect(const QUuid &id) const;
    Q_INVOKABLE QPointF pictureHandle(int handle) const;
    QUuid selectedShape() const { return m_selectedShape; }
    Q_INVOKABLE void selectShape(const QUuid &id);
    Q_INVOKABLE QUuid shapeAt(qreal x, qreal y) const;
    Q_INVOKABLE QRectF shapeItemRect(const QUuid &id) const;
    Q_INVOKABLE QPointF shapeHandle(int handle) const;
    void setEditingShape(const QUuid &id);
    QUuid selectedSelector() const { return m_selectedSelector; }
    Q_INVOKABLE void selectSelector(const QUuid &id);
    Q_INVOKABLE QUuid selectorAt(qreal x, qreal y) const;
    Q_INVOKABLE QRectF selectorItemRect(const QUuid &id) const;
    Q_INVOKABLE QPointF selectorHandle(int handle) const;
    // ---- M106 (D-123), spreadsheet_item_areas.cpp: several areas selected at once ----
    // Ctrl+click or Ctrl+drag adds an area; Shift+F8 (Add to Selection) makes plain clicks add.
    // The areas, those added first and the one being edited (anchor..cursor) last — one for an
    // ordinary selection. Commands that format or clear apply to every area; the cursor is in
    // the last.
    [[nodiscard]] QList<CalcEng::CellRange> selectionAreas() const;
    [[nodiscard]] bool isMultiSelection() const { return m_fixedAreas.isEmpty() ? !m_extraAreas.isEmpty() : m_fixedAreas.size() > 1; }
    [[nodiscard]] bool isSelected(const CalcEng::CellAddr &addr) const;
    // Replaces the selection with `areas`, the last of them active; empty keeps it.
    void setSelectionAreas(const QList<CalcEng::CellRange> &areas);
    // Atomic view import (VBA): retain area order and an active cell anywhere
    // inside them. Invalid input leaves the current view intact.
    bool setSelectionState(const QList<CalcEng::CellRange> &areas, const CalcEng::CellAddr &active);
    [[nodiscard]] bool addMode() const { return m_addMode; }
    Q_INVOKABLE void setAddMode(bool on);
    // The areas as the name box and status bar show them: "A1:B2,D4:D9" ("A1" for one cell).
    [[nodiscard]] QString areasText() const;

    // ---- view ----
    [[nodiscard]] qreal zoom() const { return m_zoom; }
    [[nodiscard]] bool pageLayout() const { return m_pageLayout; }
    [[nodiscard]] qreal renderZoom() const { return m_zoom * (m_pageLayout ? m_pageAxes.geometry.scale : 1.0); }
    [[nodiscard]] qreal pageGap() const { return m_pageGap; }
    void setPageLayout(bool enabled);
    void setPageGap(qreal gap);
    [[nodiscard]] QVariantMap pageMetrics() const;
    void setZoom(qreal zoom);
    Q_INVOKABLE void zoomToSelection();
    [[nodiscard]] qreal scrollX() const { return m_scrollX; }
    void setScrollX(qreal value);
    [[nodiscard]] qreal scrollY() const { return m_scrollY; }
    void setScrollY(qreal value);
    [[nodiscard]] qreal scrollWidth() const { return m_scrollWidth; }
    [[nodiscard]] qreal scrollHeight() const { return m_scrollHeight; }
    [[nodiscard]] qreal viewportWidth() const;
    [[nodiscard]] qreal viewportHeight() const;
    // Semantic projection of the exact bands used by painting/hit-testing,
    // including frozen panes and filtered rows. Indices are zero-based.
    [[nodiscard]] QList<qint32> visibleRows() const
    {
        QList<qint32> rows;
        for (const auto &band : visibleRowBands()) rows.append(band.index);
        return rows;
    }
    [[nodiscard]] QList<qint32> visibleColumns() const
    {
        QList<qint32> columns;
        for (const auto &band : visibleColumnBands()) columns.append(band.index);
        return columns;
    }
    // Freeze state is DOCUMENT state (Sheet::freezeRows/Cols — it
    // round-trips to xlsx and rides undo/recovery); the item reads through.
    [[nodiscard]] CalcEng::CellAddr frozen() const;
    [[nodiscard]] int frozenRow() const { return frozen().row; }
    [[nodiscard]] int frozenCol() const { return frozen().col; }
    // The cursor cell in ITEM coordinates (grid position plus the header
    // offset); cellRect() is in GRID coordinates (inside the painter's
    // translate). Use this outside the painter only.
    [[nodiscard]] QRectF cursorItemRect() const;
    Q_INVOKABLE qreal autofitColumnWidth(int col) const;
    // M106 (D-123), spreadsheet_item_edit.cpp: the cells from (row0, col0) to
    // (row1, col1) as a rectangle in ITEM coordinates (the headers included) — where
    // the floating Paste Options and AutoFill Options buttons sit.
    Q_INVOKABLE QRectF rangeItemRect(int row0, int col0, int row1, int col1) const;
    // Test seam: the grid-space top of a row (collapses onto the row above
    // when a filter hides it).
    Q_INVOKABLE int rowTopForTest(int row) const { return rowTop(row); }
    Q_INVOKABLE int colLeftForTest(int col) const { return colLeft(col); }
    Q_INVOKABLE void refreshAll();
    [[nodiscard]] QFont cellFont() const;
    [[nodiscard]] QFont configuredCellFont() const { return m_font; }
    void setCellFont(const QFont &font);

    // ---- M82: Split (spreadsheet_item_panes.cpp) ----
    [[nodiscard]] bool isSplit() const { return splitX() > 0 || splitY() > 0; }
    [[nodiscard]] qreal splitX() const { return m_split.x; }
    [[nodiscard]] qreal splitY() const { return m_split.y; }
    void setSplitX(qreal x);
    void setSplitY(qreal y);
    [[nodiscard]] qreal splitScrollX() const { return m_split.scrollX; }
    [[nodiscard]] qreal splitScrollY() const { return m_split.scrollY; }
    void setSplitScrollX(qreal value);
    void setSplitScrollY(qreal value);
    [[nodiscard]] qreal splitBarX() const { return !m_pageLayout && m_split.x > 0 ? headerWidth() + m_split.x : 0; }
    [[nodiscard]] qreal splitBarY() const { return !m_pageLayout && m_split.y > 0 ? headerHeight() + m_split.y : 0; }
    [[nodiscard]] static qreal splitBarWidth() { return kSplitBar; }
    // Excel's View ▸ Split: off when on; else at the cursor cell's top-left
    // corner — both bars, only the vertical one for a cursor in row 1, only
    // the horizontal one in column A, the middle of the view for A1.
    Q_INVOKABLE void toggleSplit();
    Q_INVOKABLE void clearSplit();
    // The width of the bar between split panes, in the cell area.
    static constexpr qreal kSplitBar = 6;

    // ---- M82: New Window's grid (spreadsheet_item_views.cpp) ----
    [[nodiscard]] QString viewSheet() const { return m_viewSheet; }
    void setViewSheet(const QString &sheet);
    [[nodiscard]] bool isReadOnly() const { return m_readOnly; }
    void setReadOnly(bool readOnly);
    // The engine index of the sheet on show (-1 without a document).
    [[nodiscard]] qint32 sheetIndex() const;

    // ---- M82: a Custom View's window part (spreadsheet_item_views.cpp) ----
    // A sheet as this window shows it: the zoom (the window's), a split's
    // bars (px in the cell area, 0: none) and the first cell of the first
    // pane and of the far, bottom-right one (a split's or frozen panes').
    // Only the sheet on show has scroll positions; another sheet gives its
    // split and A1.
    struct SheetWindow {
        qreal zoom = 1;
        qreal splitX = 0;
        qreal splitY = 0;
        CalcEng::CellAddr topLeft{0, 0};
        CalcEng::CellAddr farTopLeft{0, 0};
    };
    [[nodiscard]] SheetWindow sheetWindow(const QString &sheet) const;
    // Puts a sheet's window back: on the sheet on show the zoom, the split
    // and the scroll positions; on another sheet its split, for when it is
    // shown.
    void setSheetWindow(const QString &sheet, const SheetWindow &window);

    // ---- the editor contract (QML places a Tk.TextField at editorRect) ----
    [[nodiscard]] bool isEditing() const { return m_editing; }
    [[nodiscard]] QRectF editorRect() const;
    [[nodiscard]] QString editorText() const { return m_editorText; }
    [[nodiscard]] bool editorSelectAll() const { return m_editorSelectAll; }
    Q_INVOKABLE void startEditor();
    // A printable key while navigating: the editor opens with that text.
    Q_INVOKABLE void startEditorWith(const QString &text);
    // Commits `text`; emits editCommitted only when it differs from the
    // cell's input. `moveDown` is Return's commit-and-advance.
    Q_INVOKABLE void commitEditor(const QString &text, bool moveDown);
    Q_INVOKABLE void cancelEditor();
    Q_INVOKABLE void stepCursor(int rowDelta, int colDelta);
    // The formula bar commits through the same contract.
    Q_INVOKABLE void commitFormulaBar(const QString &text);

    // ---- hover (comment tooltip) ----
    [[nodiscard]] QString hoverComment() const { return m_hoverComment; }
    [[nodiscard]] QPointF hoverPoint() const { return m_hoverPoint; }

    // ---- chrome colours ----
    [[nodiscard]] QColor headerColor() const { return m_headerColor; }
    void setHeaderColor(const QColor &c) { setChrome(m_headerColor, c); }
    [[nodiscard]] QColor headerTextColor() const { return m_headerTextColor; }
    void setHeaderTextColor(const QColor &c) { setChrome(m_headerTextColor, c); }
    [[nodiscard]] QColor headerLineColor() const { return m_headerLineColor; }
    void setHeaderLineColor(const QColor &c) { setChrome(m_headerLineColor, c); }
    [[nodiscard]] QColor selectionColor() const { return m_selectionColor; }
    void setSelectionColor(const QColor &c) { setChrome(m_selectionColor, c); }
    [[nodiscard]] QColor cursorColor() const { return m_cursorColor; }
    void setCursorColor(const QColor &c) { setChrome(m_cursorColor, c); }

    // ---- M78 (D-087): Page Break Preview and Circle Invalid Data ----
    // What View ▸ Page Break Preview draws over the sheet: the print area,
    // the rows and columns that begin a page (manual breaks solid,
    // automatic ones dashed) and each page's number. nullopt: Normal view.
    struct PageBreakView {
        CalcEng::CellRange area;
        QList<qint32> rowStarts;
        QList<qint32> colStarts;
        QList<bool> rowManual;
        QList<bool> colManual;
        struct Page {
            CalcEng::CellRange body;
            int number = 1;
        };
        QList<Page> pages;
    };
    void setPageBreakView(const std::optional<PageBreakView> &view);
    [[nodiscard]] bool pageBreakPreview() const { return m_pageBreaks.has_value(); }
    // The cells Circle Invalid Data rings in red (empty: none).
    void setInvalidCells(const QList<CalcEng::CellAddr> &cells);
    [[nodiscard]] const QList<CalcEng::CellAddr> &invalidCells() const { return m_invalidCells; }

    // ---- M104 (D-121): formula auditing (spreadsheet_item_audit.cpp) ----
    // The arrows Trace Precedents / Dependents / Error draw, in this sheet's
    // cells, and Excel's green error indicators (background error checking).
    void setAuditArrows(const QList<AuditArrowView> &arrows);
    [[nodiscard]] const QList<AuditArrowView> &auditArrows() const { return m_auditArrows; }
    void setErrorChecking(const CalcEng::ErrorCheckOptions &options);
    [[nodiscard]] const CalcEng::ErrorCheckOptions &errorChecking() const { return m_errorOptions; }

    static constexpr int kHeaderWidth = 52;
    static constexpr int kHeaderHeight = 24;
    // The outline gutter (M66, D-075): one step per level, beside the row
    // headers and above the column headers, only when the sheet is grouped.
    static constexpr int kGutterStep = 14;
    [[nodiscard]] qreal rowGutterPx() const;
    [[nodiscard]] qreal colGutterPx() const;
    // Where the grid starts in item coordinates: the headers plus the gutter.
    [[nodiscard]] bool showHeadings() const { return activeSheet() == nullptr || activeSheet()->display().headings; }
    [[nodiscard]] qreal headerWidth() const { return rowGutterPx() + (showHeadings() ? kHeaderWidth : 0); }
    [[nodiscard]] qreal headerHeight() const { return colGutterPx() + (showHeadings() ? kHeaderHeight : 0); }

signals:
    void cursorChanged();
    // Any change to the selected block (cursor move, drag, header click).
    void selectionChanged(const CalcEng::CellRange &range);
    // M107 (D-124): a mouse gesture that selected cells ended (the Format
    // Painter paints then), and Escape was pressed with no editor open.
    void selectionReleased(const CalcEng::CellRange &range);
    void escapePressed();
    void editCommitted(const CalcEng::CellAddr &addr, const QString &input);
    // Delete/Backspace over the selection; the host owns the undo step.
    void clearRequested(const CalcEng::CellRange &range);
    // Right-click inside the grid (item coordinates), the cell under the
    // pointer already selected. The window shows the context menu.
    void contextMenuRequested(qreal x, qreal y);
    // A header drag finished: the host applies it as one undo step.
    void columnWidthChanged(int col, qreal px);
    void rowHeightChanged(int row, qreal px);
    // The autofilter dropdown in a header cell was clicked (item coords): the
    // header cell is (row, column) — a table's filter sits in its own header
    // row (M108, D-125).
    void filterButtonClicked(int row, int column, qreal x, qreal y);
    // M66: Ctrl+click on a cell with a link; the outline gutter's level
    // buttons and +/- buttons (the host changes the document).
    void linkActivated(int row, int col);
    // M74: a double click on a PivotTable's output (Excel: Show Details on a
    // value) — the editor does not open there.
    void pivotCellActivated(int row, int col);
    void outlineLevelClicked(bool rows, int level);
    // M106 (D-123), spreadsheet_item_drag.cpp: the fill handle dragged from `source` over `extended`
    // (Ctrl held: the opposite of the plain drag) or double-clicked, the selection dragged by its
    // border to `to` (Ctrl copies, Shift inserts), and Add to Selection switched.
    void fillRequested(const CalcEng::CellRange &source, const CalcEng::CellRange &extended, bool ctrl);
    void fillDoubleClicked(const CalcEng::CellRange &source);
    void moveRequested(const CalcEng::CellRange &source, const CalcEng::CellAddr &to, bool copy, bool insert);
    void addModeChanged();
    void outlineToggled(bool rows, int line, int level);
    // M105: a chart was selected or deselected on the sheet; a drag moved or
    // resized one (the host makes it one undo step); Delete over a selected
    // chart.
    void selectedChartChanged();
    void selectedPictureChanged();
    void pictureGeometryRequested(const QUuid &id, const QRectF &frame);
    void pictureRotationRequested(const QUuid &id, qreal rotation);
    void pictureDeleteRequested(const QUuid &id);
    void pictureNudgeRequested(const QUuid &id, qreal dx, qreal dy);
    void pictureActivated(const QUuid &id);
    void selectedSelectorChanged();
    void selectorActionRequested(const QUuid &id, const QVariantMap &action, int modifiers);
    void selectorFrameRequested(const QUuid &id, const QRectF &frame);
    void selectorSettingsRequested(const QUuid &id);
    void selectorDeleteRequested(const QUuid &id);
    void selectedShapeChanged();
    void shapeGeometryRequested(const QUuid &id, const QRectF &frame);
    void shapeRotationRequested(const QUuid &id, qreal rotation);
    void shapeDeleteRequested(const QUuid &id);
    void shapeNudgeRequested(const QUuid &id, qreal dx, qreal dy);
    void shapeActivated(const QUuid &id);
    void shapeTextRequested(const QUuid &id, const QString &initial);
    void chartFrameRequested(int index, const QRectF &frame);
    void chartGeometryRequested(int index, int row, int col, int offsetX, int offsetY, int widthPx, int heightPx);
    void chartDeleteRequested(int index);
    void chartActivated(int index); // a double click on the chart
    void zoomChanged();
    // Ruler visibility changes grid geometry. Mode notification must not share
    // the geometry signal, or anchor updates reenter the visibility binding.
    void pageLayoutChanged();
    void pageViewChanged();
    void pageHeaderFooterRequested();
    void formulaEditRequested(const QString &text, bool selectAll);
    void scrollChanged();
    void splitChanged();
    void viewSheetChanged();
    void readOnlyChanged();
    void editingChanged();
    void editorGeometryChanged();
    void backgroundDecodeFailed(const QString &message);
    void cellFontChanged();
    void hoverChanged();
    void chromeChanged();

protected:
    void paint(QPainter *painter) override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void updatePolish() override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void hoverMoveEvent(QHoverEvent *event) override;
    void hoverLeaveEvent(QHoverEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    bool event(QEvent *event) override; // spreadsheet_item_charts.cpp: Delete over a selected chart

private:
    // One visible row or column: index, GRID position and size. Painting,
    // the header bands and hit-testing all walk the same two lists.
    struct Band {
        qint32 index = 0;
        qreal pos = 0;
        qreal size = 0;
    };
    // A pane along one axis (M82): the part of the cell area it takes, the
    // lines it shows and how far it is scrolled. The frozen part of an axis
    // never scrolls; a split's two sides scroll independently.
    struct AxisPane {
        qreal start = 0;   // grid position where the pane begins
        qreal end = 0;     // and ends
        qint32 base = 0;   // the first line of its region
        qint32 limit = -1; // one past its last line (-1: to the sheet's end)
        qreal scroll = 0;  // px scrolled past `base`
        bool scrolls = true;
        int pageArea = -1;
        int pageBand = -1;
        bool repeated = false;
        qreal paperStart = 0;
        qreal paperEnd = 0;
    };
    [[nodiscard]] QVector<AxisPane> panes(bool rows) const;
    [[nodiscard]] QVector<AxisPane> pagePanes(bool rows) const;
    void rebuildPageLayout();
    [[nodiscard]] bool pageCellAt(const QPointF &position) const;
    void paintPageFurniture(QPainter &p);
    bool m_pageLayout = false;
    qreal m_pageGap = 0; // supplied by Tk.Theme
    CalcEng::PageAxesLayout m_pageAxes;
    HeaderAssetsCache m_headerAssets;
    [[nodiscard]] QVector<Band> paneBands(const AxisPane &pane, bool rows) const;
    // The pane `line` is measured in: by index under a freeze, the pane
    // being painted (else the active one) under a split.
    [[nodiscard]] int paneIndexFor(qint32 line, bool rows) const;
    [[nodiscard]] int paneIndexAt(qreal pos, bool rows) const;
    [[nodiscard]] qreal lineStart(qint32 line, const AxisPane &pane, bool rows) const;
    [[nodiscard]] qreal lineSize(qint32 line, bool rows) const;
    void scrollPaneTo(int index, bool rows, qreal value);
    void scrollIntoView(const CalcEng::CellAddr &addr);
    // Every pane's bands, frozen / left / top first (headers, hit tests).
    [[nodiscard]] QVector<Band> visibleRowBands() const;
    [[nodiscard]] QVector<Band> visibleColumnBands() const;
    [[nodiscard]] qreal frozenHeightPx() const;
    [[nodiscard]] qreal frozenWidthPx() const;
    [[nodiscard]] qreal maxScroll(bool rows) const;
    void updateScrollRanges();
    [[nodiscard]] QString inputTextAt(const CalcEng::CellAddr &addr) const;
    [[nodiscard]] QRectF cellRect(const CalcEng::CellAddr &addr) const;
    [[nodiscard]] QFont scaledFont() const;
    [[nodiscard]] qreal colWidthPx(qint32 col) const;
    [[nodiscard]] qreal rowHeightPx(qint32 row) const;
    [[nodiscard]] qreal visibleRowHeightPx(qint32 row, const QSet<qint32> &hidden) const;
    [[nodiscard]] CalcEng::CellAddr cellAtPos(const QPointF &gridPos) const;
    [[nodiscard]] int rowTop(qint32 row) const;
    [[nodiscard]] int colLeft(qint32 col) const;
    [[nodiscard]] qint32 columnBoundaryAt(qreal x) const;
    [[nodiscard]] qint32 rowBoundaryAt(qreal y) const;
    [[nodiscard]] qint32 filterButtonAt(const QPointF &gridPos) const;
    // The header cell whose dropdown button is at `gridPos` — of the sheet's
    // filter or a table's — or an invalid address.
    [[nodiscard]] CalcEng::CellAddr filterButtonCellAt(const QPointF &gridPos) const;
    [[nodiscard]] const CalcEng::Sheet *activeSheet() const;
    // Decoded pictures, keyed by their shared bytes. The entry keeps the
    // byte array alive, so an address can never be recycled under a stale
    // cache entry; without the decode cache a scroll would re-decode every
    // photo on the sheet, every frame.
    struct CachedImage {
        QSharedPointer<const QByteArray> bytes;
        QImage image;
    };
    mutable QHash<quintptr, CachedImage> m_imageCache;
    void emitSelectionChanged();
    void paintHeaderBands(QPainter &p);
    void paintDrawings(QPainter &p);
    bool drawingPress(const QPointF &gridPos, Qt::MouseButton button, Qt::KeyboardModifiers modifiers = Qt::NoModifier);
    void paintImages(QPainter &p, qsizetype index, bool overlay);
    void paintShapes(QPainter &p, qsizetype index, bool overlay);
    void paintSelectors(QPainter &, qsizetype index, bool overlay);
    qsizetype selectorIndex(const QUuid &) const;
    QRectF selectorGridRect(const CalcEng::SelectorView &) const;
    QUuid selectorHit(const QPointF &, int *handle) const;
    bool selectorPress(const QPointF &, Qt::MouseButton, Qt::KeyboardModifiers);
    bool selectorMove(const QPointF &, Qt::KeyboardModifiers);
    bool selectorRelease();
    bool selectorHover(const QPointF &);
    bool selectorKey(QKeyEvent *);
    void invalidateSelectors();
    QUuid m_selectedSelector, m_hoveredSelector;
    qint32 m_selectorHover = -1, m_selectorFocus = -1;
    QHash<QUuid, CalcEng::SelectorPresentation> m_selectorLayouts;
    struct SelectorDrag {
        QUuid id, sheetId;
        CalcEng::SelectorView before;
        QRectF original, live;
        QPointF origin;
        int handle = -1;
        bool geometry = false;
        Qt::KeyboardModifiers modifiers;
        CalcEng::SelectorHit first, last;
    } m_selectorDrag;
    QRectF pictureGridRect(const CalcEng::ImageSpec &image) const;
    QUuid pictureHit(const QPointF &gridPos, int *handle) const;
    bool picturePress(const QPointF &gridPos, Qt::MouseButton button);
    bool pictureMove(const QPointF &gridPos, Qt::KeyboardModifiers modifiers);
    bool pictureRelease();
    void invalidatePictures();
    QUuid m_selectedPicture;
    struct PictureDrag {
        QUuid id;
        CalcEng::ImageSpec before;
        int handle = -1;
        QPointF origin;
        QRectF original, live;
        QUuid sheetId;
        qreal rotation = 0;
    } m_pictureDrag;
    QRectF shapeGridRect(const CalcEng::ShapeSpec &image) const;
    QUuid shapeHit(const QPointF &gridPos, int *handle) const;
    bool shapePress(const QPointF &gridPos, Qt::MouseButton button);
    bool shapeMove(const QPointF &gridPos, Qt::KeyboardModifiers modifiers);
    bool shapeRelease();
    void invalidateShapes();
    QUuid m_selectedShape;
    struct ShapeDrag {
        QUuid id;
        CalcEng::ShapeSpec before;
        int handle = -1;
        QPointF origin;
        QRectF original, live;
        QUuid sheetId;
        qreal rotation = 0;
    } m_shapeDrag;
    QUuid m_editingShape;
    // M105 (D-122): spreadsheet_item_charts.cpp.
    void paintCharts(QPainter &p, qsizetype index, bool overlay);
    [[nodiscard]] QRectF chartGridRect(const CalcEng::ChartSpec &chart) const;
    [[nodiscard]] int chartHit(const QPointF &gridPos, int *handle) const;
    bool chartPress(const QPointF &gridPos, Qt::MouseButton button);
    bool chartMove(const QPointF &gridPos);
    bool chartRelease();
    void invalidateCharts();
    struct ChartDrag {
        int index = -1;
        int handle = -1;     // -1: a move; 0..7: the grab handle resizing
        QPointF origin;      // the press, grid coordinates
        QRectF original;     // the frame then
        QRectF live;         // the frame now
        CalcEng::ChartSpec before;
        QUuid sheetId;
    };
    ChartDrag m_chartDrag;
    int m_selectedChart = -1;
    QUuid m_selectedChartId;
    mutable QHash<int, QindaOffice::Chart::Model> m_chartModels;
    // spreadsheet_item_outline.cpp (M66): the gutter, the link look and
    // the spill border, and stepping over hidden rows and columns.
    void paintOutline(QPainter &p);
    void paintSpillBorder(QPainter &p);
    [[nodiscard]] bool outlineClick(const QPointF &pos);
    [[nodiscard]] bool hasLink(const CalcEng::CellAddr &addr) const;
    [[nodiscard]] QString linkTip(const CalcEng::CellAddr &addr) const;
    [[nodiscard]] qint32 visibleStep(qint32 from, int delta, bool rows) const;
    // spreadsheet_item_pivot.cpp (M74): the PivotTable look of a cell, its
    // rules, the empty pivot's placeholder; the theme's colours, cached.
    [[nodiscard]] const QVector<CalcEng::Rgb> &pivotTheme() const;
    [[nodiscard]] std::optional<CalcEng::PivotCellLook> pivotLookAt(const CalcEng::Sheet &sheet,
                                                                    const CalcEng::CellAddr &addr) const;
    void paintPivotRules(QPainter &p, const QRectF &cell, const CalcEng::PivotCellLook &look) const;
    void paintPivotPlaceholders(QPainter &p);
    mutable QVector<CalcEng::Rgb> m_pivotTheme;
    mutable QByteArray m_pivotThemeKey;
    void paintGrid(QPainter &p);
    // spreadsheet_item_cells.cpp (M82): one pane's cells — fills, grid
    // lines (none under overflowing text), text with Excel's overflow,
    // markers, borders — and the split bars.
    void paintSheetBackground(QPainter &p, const AxisPane &rows, const AxisPane &columns);
    QByteArray m_backgroundBytes;
    QImage m_backgroundImage;
    void paintPaneCells(QPainter &p, const QVector<Band> &rows, const QVector<Band> &cols, const AxisPane &colPane);
    void paintSplitBars(QPainter &p);
    // A split bar under `pos` (grid coordinates): 1 vertical, 2 horizontal,
    // 3 their crossing, 0 none.
    [[nodiscard]] int splitBarAt(const QPointF &gridPos) const;
    // spreadsheet_item_drag.cpp (M106): the fill handle and drag-and-drop of the selection.
    enum class EditDrag { None, Fill, Move };
    [[nodiscard]] QRectF selectionGridRect() const;
    [[nodiscard]] bool editGesturesAllowed() const;
    [[nodiscard]] bool overFillHandle(const QPointF &gridPos) const;
    [[nodiscard]] bool overSelectionBorder(const QPointF &gridPos) const;
    bool editDragPress(const QPointF &gridPos, Qt::MouseButton button);
    bool editDragMove(const QPointF &gridPos);
    bool editDragRelease(Qt::KeyboardModifiers modifiers);
    void paintSelectionFrame(QPainter &p);
    EditDrag m_editDrag = EditDrag::None;
    CalcEng::CellRange m_dragSource;
    CalcEng::CellRange m_dragPreview;
    CalcEng::CellAddr m_dragGrab; // the cell a move was picked up by
    // spreadsheet_item_areas.cpp (M106): the areas before the active one; Add to Selection mode;
    // a click that adds an area keeps them (setCursorCell would drop them otherwise).
    QList<CalcEng::CellRange> m_extraAreas;
    // AGENT-GUARD (D-140): an imported selection is independent of its cursor;
    // activating an interior cell must not resize it or include the gaps.
    QList<CalcEng::CellRange> m_fixedAreas;
    bool m_pendingCursorScroll = false;
    bool m_addMode = false;
    bool m_keepAreas = false;
    void setChrome(QColor &slot, const QColor &value);
    // spreadsheet_item_overlay.cpp (M78): Page Break Preview and the
    // invalid-data circles, in grid coordinates.
    void paintPageBreaks(QPainter &p);
    void paintInvalidCircles(QPainter &p);
    std::optional<PageBreakView> m_pageBreaks;
    QList<CalcEng::CellAddr> m_invalidCells;
    // spreadsheet_item_audit.cpp (M104): painted inside paintGrid's pane loop.
    void paintAuditOverlay(QPainter &p, const QVector<Band> &rows, const QVector<Band> &cols);
    void paintErrorIndicators(QPainter &p, const QVector<Band> &rows, const QVector<Band> &cols);
    void paintAuditArrows(QPainter &p);
    QList<AuditArrowView> m_auditArrows;
    CalcEng::ErrorCheckOptions m_errorOptions;

    // M82: the split of the sheet on show (kept per sheet name while the
    // window lives), the pane being painted (-1 outside paint()) and the
    // pane the user last clicked or scrolled (keyboard moves scroll it).
    struct SplitState {
        qreal x = 0;
        qreal y = 0;
        qreal scrollX = 0;
        qreal scrollY = 0;
    };
    SplitState m_split;
    QHash<QString, SplitState> m_splits;
    QString m_splitSheet;
    void syncSplitSheet();
    int m_paintRowPane = -1;
    int m_paintColPane = -1;
    int m_activeRowPane = 0;
    int m_activeColPane = 0;
    int m_splitDrag = 0; // the bar being dragged (splitBarAt), 0 none
    QString m_viewSheet; // M82: New Window's sheet (empty: the active one)
    bool m_readOnly = false;

    SpreadsheetDocument *m_document = nullptr;
    QPointer<SpreadsheetDocument> m_visualPreview;
    // AGENT-GUARD: A1, never {-1,-1} — the selection readouts describe a
    // phantom cell otherwise.
    CalcEng::CellAddr m_anchor{0, 0};
    CalcEng::CellAddr m_cursor{0, 0};
    SelectionKind m_selectionKind = CellSelection;
    DrawingThemeCache m_shapeTheme;
    qreal m_zoom = 1.0;
    qreal m_scrollX = 0;
    qreal m_scrollY = 0;
    qreal m_scrollWidth = 0;
    qreal m_scrollHeight = 0;
    QFont m_font;
    QFont m_lastEffectiveFont;
    bool m_editing = false;
    QString m_editorText;
    bool m_editorSelectAll = true;
    QString m_hoverComment;
    QPointF m_hoverPoint;
    qint32 m_resizeColumn = -1;
    qint32 m_resizeRow = -1;
    qreal m_resizeOriginal = 0;
    qreal m_resizeOrigin = 0;
    QColor m_headerColor{0xe8, 0xe8, 0xec};
    QColor m_headerTextColor{0x30, 0x30, 0x38};
    QColor m_headerLineColor{0xb0, 0xb0, 0xb8};
    QColor m_selectionColor{0x3d, 0x7b, 0xe0};
    QColor m_cursorColor{0x2a, 0x5b, 0xb0};

    static constexpr int kGripPx = 4;
    static constexpr int kFilterButtonPx = 16;
    static constexpr int kDefaultRowPx = 20;
};

} // namespace QindaOffice::Apps::QindaCalc
