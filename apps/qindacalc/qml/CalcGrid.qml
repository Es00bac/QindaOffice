// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Templates as T
import QindaTK as Tk
import QindaOffice.Shell
import QindaOffice.Calc

// The grid: the SpreadsheetItem with its two scroll bars (four under
// View ▸ Split, M82), the one live
// cell editor placed at editorRect (Return commits and moves down, Tab
// commits and moves right, Escape cancels, Ctrl+Shift+Enter enters an array
// formula), the comment tooltip and the context menu built from the host's
// entries; over all of it, a chart sheet's chart when one is active (M69).
// M82: View ▸ New Window's grid is one too, `viewOnly` on `viewSheet`
// (CalcViewWindows.qml) — no editor, no context menu, no chart sheet.
Item {
    id: root

    required property CalcHost host
    property var contextMenuNode: null
    property bool viewOnly: false
    property string viewSheet: ""
    readonly property SpreadsheetItem grid: sheet
    readonly property bool editorActiveFocus: editor.activeFocus || shapeEditor.editorActiveFocus
    function spellingDraft() { return root.host.shapeTools.textEditing ? shapeEditor.spellingDraft() : { text: editor.text, from: editor.selectionStart, to: editor.selectionEnd } }
    function applySpellingDraft(text) { if (root.host.shapeTools.textEditing) shapeEditor.applySpellingDraft(text); else editor.text = text }
    function focusSpellingDraft() { if (root.host.shapeTools.textEditing) shapeEditor.focusSpellingDraft(); else editor.forceActiveFocus() }


    // "=f" → "{=f}": the form an array formula takes (CalcHost::commitInput).
    function flushEditorForOutput() {
        Qt.inputMethod.commit()
        if (root.viewOnly) return
        if (root.host.shapeTools.textEditing) shapeEditor.flushForOutput()
        if (sheet.editing) sheet.commitEditor(editor.text, false)
    }

    function asArrayFormula(text) {
        const t = text.trim()
        return t.startsWith("=") ? "{" + t + "}" : t
    }

    SpreadsheetItem {
        id: sheet
        objectName: root.viewOnly ? "calcViewGrid" : "calcGrid"
        readOnly: root.viewOnly
        viewSheet: root.viewSheet
        anchors.left: parent.left
        anchors.leftMargin: pageVerticalRuler.visible ? pageVerticalRuler.width : 0
        anchors.top: parent.top
        anchors.topMargin: pageHorizontalRuler.visible ? pageHorizontalRuler.height : 0
        anchors.right: vbar.left
        anchors.bottom: hbar.top
        focus: true
        pageGap: Tk.Theme.space.lg
        headerColor: Tk.Theme.color.panel
        headerTextColor: Tk.Theme.color.textMuted
        headerLineColor: Tk.Theme.color.border
        selectionColor: Tk.Theme.color.accent
        cursorColor: Tk.Theme.color.accent
        Component.onCompleted: root.viewOnly ? root.host.attachViewGrid(sheet) : root.host.attachGrid(sheet)

        // Typing lands in the editor; the grid takes the focus back on
        // commit or cancel so the next key navigates again.
        Tk.TextField {
            id: editor
            objectName: "cellEditor"
            visible: sheet.editing
            x: sheet.editorRect.x
            y: sheet.editorRect.y
            width: Math.max(sheet.editorRect.width, 60)
            height: Math.max(sheet.editorRect.height, Tk.Theme.size.controlSm)
            font: Qt.font({family: sheet.cellFont.family, pointSize: sheet.cellFont.pointSize * sheet.renderZoom,
                           weight: sheet.cellFont.weight, italic: sheet.cellFont.italic})
            Connections {
                target: sheet
                function onEditingChanged() {
                    if (!sheet.editing) {
                        sheet.forceActiveFocus(Qt.OtherFocusReason)
                        return
                    }
                    editor.text = sheet.editorText
                    editor.forceActiveFocus(Qt.OtherFocusReason)
                    if (sheet.editorSelectAll) {
                        editor.selectAll()
                    } else {
                        editor.cursorPosition = editor.text.length
                    }
                }
            }
            Keys.onPressed: function(event) {
                const arrayEntry = (event.modifiers & Qt.ControlModifier) && (event.modifiers & Qt.ShiftModifier)
                if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && arrayEntry) {
                    // Ctrl+Shift+Enter: a legacy array formula (M69).
                    sheet.commitEditor(root.asArrayFormula(editor.text), true)
                    event.accepted = true
                } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                    sheet.commitEditor(editor.text, false)
                    if (!sheet.editing) sheet.enterStep(!!(event.modifiers & Qt.ShiftModifier))
                    event.accepted = true
                } else if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) {
                    sheet.commitEditor(editor.text, false)
                    sheet.stepCursor(0, event.key === Qt.Key_Tab ? 1 : -1)
                    event.accepted = true
                } else if (event.key === Qt.Key_Escape) {
                    sheet.cancelEditor()
                    event.accepted = true
                }
            }
            onActiveFocusChanged: if (!activeFocus && sheet.editing && !root.host.spelling.draftActive) sheet.commitEditor(editor.text, false)
        }

        ShapeTextEditor {
            id: shapeEditor
            objectName: "shapeEditorLayer"
            host: root.host
            grid: sheet
            enabled: !root.viewOnly
            width: sheet.width; height: sheet.height
        }

        Tk.ToolTip {
            objectName: "commentTip"
            visible: sheet.hoverComment.length > 0
            text: sheet.hoverComment
            x: sheet.hoverPoint.x + 12
            y: sheet.hoverPoint.y + 16
        }
    }
    Tk.Ruler {
        id: pageHorizontalRuler
        objectName: "pageHorizontalRuler"
        visible: sheet.pageLayout && root.host.viewTools.ruler
        x: sheet.x; y: 0; width: sheet.width; height: implicitHeight
        readonly property var metrics: sheet.pageMetrics
        origin: metrics.x || 0
        pixelsPerUnit: 96 * sheet.zoom
        unit: qsTr("in")
        majorEvery: 1; minorEvery: 0.125
        band: [origin, origin + (metrics.width || 0)]
        activeBand: [metrics.left || 0, metrics.right || 0]
        cursorPosition: sheet.editorRect.x
        markers: [{id: "left", position: metrics.left || 0, kind: "indent-left", draggable: !root.viewOnly},
                  {id: "right", position: metrics.right || 0, kind: "indent-right", draggable: !root.viewOnly}]
        onMarkerMoved: function(id, position) {
            const inches = id === "left" ? (position - origin) / pixelsPerUnit
                : (origin + metrics.width - position) / pixelsPerUnit
            root.host.viewTools.setPageMargin(id, inches)
        }
    }
    Tk.Ruler {
        id: pageVerticalRuler
        objectName: "pageVerticalRuler"
        visible: sheet.pageLayout && root.host.viewTools.ruler
        x: 0; y: sheet.y; width: implicitWidth; height: sheet.height
        orientation: Qt.Vertical
        readonly property var metrics: sheet.pageMetrics
        origin: metrics.y || 0
        pixelsPerUnit: 96 * sheet.zoom
        majorEvery: 1; minorEvery: 0.125
        band: [origin, origin + (metrics.height || 0)]
        activeBand: [metrics.top || 0, metrics.bottom || 0]
        cursorPosition: sheet.editorRect.y
        markers: []
    }
    Tk.ScrollBar {
        id: vbar
        objectName: "gridVScroll"
        visible: root.host.viewTools.verticalScroll
        width: visible ? implicitWidth : 0
        anchors.top: parent.top
        // M82: under View ▸ Split this bar scrolls the bottom panes and the
        // top panes get their own (splitVBar).
        anchors.topMargin: sheet.splitBarY > 0 ? sheet.splitBarY + sheet.splitBarWidth : 0
        anchors.right: parent.right
        anchors.bottom: hbar.top
        orientation: Qt.Vertical
        active: true
        policy: T.ScrollBar.AlwaysOn
        size: sheet.scrollHeight > 0 ? Math.min(1, sheet.viewportHeight / sheet.scrollHeight) : 1
        position: sheet.scrollHeight > 0 ? sheet.scrollY / sheet.scrollHeight : 0
        onPositionChanged: if (pressed || hovered) sheet.scrollY = position * sheet.scrollHeight
        stepSize: sheet.scrollHeight > 0 ? 20 / sheet.scrollHeight : 0.1
    }
    Tk.ScrollBar {
        id: hbar
        objectName: "gridHScroll"
        visible: root.host.viewTools.horizontalScroll
        height: visible ? implicitHeight : 0
        anchors.left: parent.left
        anchors.leftMargin: sheet.splitBarX > 0 ? sheet.splitBarX + sheet.splitBarWidth : 0
        anchors.right: vbar.left
        anchors.bottom: parent.bottom
        orientation: Qt.Horizontal
        active: true
        policy: T.ScrollBar.AlwaysOn
        size: sheet.scrollWidth > 0 ? Math.min(1, sheet.viewportWidth / sheet.scrollWidth) : 1
        position: sheet.scrollWidth > 0 ? sheet.scrollX / sheet.scrollWidth : 0
        onPositionChanged: if (pressed || hovered) sheet.scrollX = position * sheet.scrollWidth
        stepSize: sheet.scrollWidth > 0 ? 96 / sheet.scrollWidth : 0.1
    }

    // M82: the left and top panes' own scroll bars while the view is split.
    Tk.ScrollBar {
        id: splitHBar
        objectName: "gridSplitHScroll"
        visible: root.host.viewTools.horizontalScroll && sheet.splitBarX > 0
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        width: sheet.splitBarX
        orientation: Qt.Horizontal
        active: true
        policy: T.ScrollBar.AlwaysOn
        size: sheet.scrollWidth > 0 ? Math.min(1, sheet.splitX / sheet.scrollWidth) : 1
        position: sheet.scrollWidth > 0 ? sheet.splitScrollX / sheet.scrollWidth : 0
        onPositionChanged: if (pressed || hovered) sheet.splitScrollX = position * sheet.scrollWidth
        stepSize: sheet.scrollWidth > 0 ? 96 / sheet.scrollWidth : 0.1
    }
    Tk.ScrollBar {
        id: splitVBar
        objectName: "gridSplitVScroll"
        visible: root.host.viewTools.verticalScroll && sheet.splitBarY > 0
        anchors.top: parent.top
        anchors.right: parent.right
        height: sheet.splitBarY
        orientation: Qt.Vertical
        active: true
        policy: T.ScrollBar.AlwaysOn
        size: sheet.scrollHeight > 0 ? Math.min(1, sheet.splitY / sheet.scrollHeight) : 1
        position: sheet.scrollHeight > 0 ? sheet.splitScrollY / sheet.scrollHeight : 0
        onPositionChanged: if (pressed || hovered) sheet.splitScrollY = position * sheet.scrollHeight
        stepSize: sheet.scrollHeight > 0 ? 20 / sheet.scrollHeight : 0.1
    }

    // A chart sheet (M69, D-078): its chart in the grid's place, the size of
    // the window. M105 (D-122): drawn by the same painter as a chart on a
    // sheet (office_chart); the chart is editable (Chart Design, Format).
    Tk.Box {
        objectName: "chartSheetView"
        anchors.fill: parent
        visible: !root.viewOnly && root.host.chartSheetActive
        color: Tk.Theme.color.panel
        padding: Tk.Theme.space.lg
        ChartItem {
            objectName: "chartSheetChart"
            host: root.host
            chartIndex: root.host.chartSheetIndex
        }
    }

    Tk.IconButton {
        id: quickAnalysisButton
        objectName: "quickAnalysisButton"
        readonly property var selected: root.host.quickAnalysis.selection
        readonly property rect box: (sheet.scrollX + sheet.scrollY + sheet.zoom,
            sheet.rangeItemRect(selected.row0 || 0, selected.col0 || 0, selected.row1 || 0, selected.col1 || 0))
        visible: !root.viewOnly && root.host.viewTools.quickAnalysis && root.host.quickAnalysis.available && !sheet.editing
            && box.width > 0 && box.right > 0 && box.bottom > 0
            && box.right < sheet.width && box.bottom < sheet.height - height
        x: box.right + Tk.Theme.space.xs
        y: box.bottom + Tk.Theme.space.xs
        z: 5
        small: true
        iconName: "chart-no-axes-combined"
        tooltip: qsTr("Quick Analysis (Ctrl+Shift+Q)")
        onClicked: root.host.actions.trigger("calcQuickAnalysisAction")
    }
    QuickAnalysisPopover {
        host: root.host
        active: !root.viewOnly
        anchorItem: quickAnalysisButton.visible ? quickAnalysisButton : sheet
    }

    // M106 (D-123): the Paste Options button at the lower-right corner of what
    // was pasted; it lives until the next edit. Its menu makes the paste again
    // another way (Keep Source Formatting, Values, Formatting, Paste Link…).
    Tk.IconButton {
        id: pasteOptions
        objectName: "pasteOptionsButton"
        readonly property var info: root.viewOnly ? ({ visible: false }) : root.host.editing.pasteButton
        // The pasted range in this item's coordinates; the scroll and zoom are read so it follows them.
        readonly property rect box: info.visible === true
            ? (sheet.scrollX + sheet.scrollY + sheet.zoom, sheet.rangeItemRect(info.row0, info.col0, info.row1, info.col1))
            : Qt.rect(0, 0, 0, 0)
        visible: info.visible === true && box.width > 0 && box.right > 0 && box.bottom > 0
                 && box.right < sheet.width && box.bottom < sheet.height - height
        iconName: "clipboard-paste"
        iconColor: Tk.Theme.color.accent
        small: true
        tooltip: qsTr("Paste Options")
        x: box.right + 2
        y: box.bottom + 2
        z: 5
        onClicked: pasteMenu.popup(Qt.point(x, y + height))
    }
    MenuFromNode {
        id: pasteMenu
        objectName: "calcPasteOptionsMenu"
        node: ({ kind: "menu", id: "calcPasteOptionsMenu", title: "", children: root.host.editing.pasteOptionNodes })
        actions: root.host.actions
    }

    // M106 (D-123): the AutoFill Options button at the lower-right corner of what the
    // fill handle filled; it lives until the next edit. Its menu fills again another
    // way (Copy Cells, Fill Series, Fill Formatting Only, Fill Months, Linear Trend…).
    Tk.IconButton {
        id: fillOptions
        objectName: "autoFillOptionsButton"
        readonly property var info: root.viewOnly ? ({ visible: false }) : root.host.editing.fillButton
        readonly property rect box: info.visible === true
            ? (sheet.scrollX + sheet.scrollY + sheet.zoom, sheet.rangeItemRect(info.row0, info.col0, info.row1, info.col1))
            : Qt.rect(0, 0, 0, 0)
        visible: info.visible === true && box.width > 0 && box.right > 0 && box.bottom > 0
                 && box.right < sheet.width && box.bottom < sheet.height - height
        iconName: "list-plus"
        iconColor: Tk.Theme.color.accent
        small: true
        tooltip: qsTr("AutoFill Options")
        x: box.right + 2
        y: box.bottom + 2
        z: 5
        onClicked: fillMenu.popup(Qt.point(x, y + height))
    }
    MenuFromNode {
        id: fillMenu
        objectName: "calcAutoFillOptionsMenu"
        node: ({ kind: "menu", id: "calcAutoFillOptionsMenu", title: "", children: root.host.editing.fillOptionNodes })
        actions: root.host.actions
    }

    MenuFromNode {
        id: contextMenu
        objectName: "calcGridContextMenu"
        node: root.contextMenuNode
        actions: root.host.actions
    }
    Connections {
        target: root.host
        enabled: !root.viewOnly
        function onContextMenuRequested(x, y) {
            contextMenu.popup(sheet.mapToItem(root, x, y))
        }
    }
}
