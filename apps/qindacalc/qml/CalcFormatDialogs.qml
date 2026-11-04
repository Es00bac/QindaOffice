// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// The M107 dialogs (D-124) and the host requests that open them: Format Cells
// (Ctrl+1, Format ▸ Format Cells, the group launchers, the cell context menu),
// the Cell Styles gallery with New / Modify Cell Style and Merge Styles, the
// Table Styles gallery with New / Modify Table Style and its element editor,
// Move or Copy Sheet and Default Width.
// AGENT-GUARD: a QtObject, not an Item — the window seats ONE content child
// (Tk.AppWindow); the dialogs reach the window's overlay through hostItem.
QtObject {
    id: root

    required property CalcHost host
    property Item hostItem: null
    // True while Format Cells edits a cell style's own format (the style dialog's Format…).
    property bool styleEditing: false

    property FormatCellsDialog formatCells: FormatCellsDialog { host: root.host; hostItem: root.hostItem }
    property CellStylesGallery cellStyles: CellStylesGallery {
        host: root.host
        hostItem: root.hostItem
        onNewRequested: {
            root.cellStyles.close()
            root.cellStyle.load("")
            root.cellStyle.open()
        }
        onModifyRequested: function(name) {
            root.cellStyles.close()
            root.cellStyle.load(name)
            root.cellStyle.open()
        }
        onMergeRequested: {
            root.cellStyles.close()
            root.mergeStyles.load()
            root.mergeStyles.open()
        }
    }
    property CellStyleDialog cellStyle: CellStyleDialog {
        host: root.host
        hostItem: root.hostItem
        onFormatRequested: {
            root.styleEditing = true
            root.host.formatCells.beginStyleEdit()
            root.formatCells.load("number")
            root.formatCells.open()
        }
    }
    property MergeStylesDialog mergeStyles: MergeStylesDialog { host: root.host; hostItem: root.hostItem }
    property TableStylesGallery tableStyles: TableStylesGallery {
        host: root.host
        hostItem: root.hostItem
        onNewRequested: {
            root.tableStyles.close()
            root.tableStyle.load("")
            root.tableStyle.open()
        }
        onModifyRequested: function(name) {
            root.tableStyles.close()
            root.tableStyle.load(name)
            root.tableStyle.open()
        }
    }
    property TableStyleDialog tableStyle: TableStyleDialog {
        host: root.host
        hostItem: root.hostItem
        onElementRequested: function(type) {
            root.tableElement.load(type)
            root.tableElement.open()
        }
    }
    property TableElementDialog tableElement: TableElementDialog {
        host: root.host
        hostItem: root.hostItem
        onFormatted: function(type) { root.tableStyle.elementApplied(type) }
    }
    property MoveCopyDialog moveCopy: MoveCopyDialog { host: root.host; hostItem: root.hostItem }
    property DefaultWidthDialog defaultWidth: DefaultWidthDialog { host: root.host; hostItem: root.hostItem }

    property Connections formatCellsRequests: Connections {
        target: root.host.formatCells
        function onOpenRequested(tab) {
            root.styleEditing = false
            root.formatCells.load(tab)
            root.formatCells.open()
        }
    }
    // A cell style's own format is back from Format Cells: the style dialog shows it.
    property Connections formatCellsClosed: Connections {
        target: root.formatCells
        function onClosed() {
            if (root.styleEditing) {
                root.styleEditing = false
                root.host.formatCells.endStyleEdit()
                root.cellStyle.refresh()
            }
        }
    }
    property Connections cellStyleRequests: Connections {
        target: root.host.formatCells.cellStyles
        function onGalleryRequested() {
            root.cellStyles.load()
            root.cellStyles.open()
        }
        function onDialogRequested(name) {
            root.cellStyle.load(name)
            root.cellStyle.open()
        }
        function onMergeRequested() {
            root.mergeStyles.load()
            root.mergeStyles.open()
        }
    }
    property Connections tableStyleRequests: Connections {
        target: root.host.formatCells.tableStyles
        function onGalleryRequested() {
            root.tableStyles.load()
            root.tableStyles.open()
        }
        function onDialogRequested(name) {
            root.tableStyle.load(name)
            root.tableStyle.open()
        }
    }
    property Connections hostRequests: Connections {
        target: root.host.formatCells
        function onDefaultWidthRequested() {
            root.defaultWidth.load()
            root.defaultWidth.open()
        }
        function onMoveCopyRequested() {
            root.moveCopy.load()
            root.moveCopy.open()
        }
    }
}
