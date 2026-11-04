// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Format Cells (M107, D-124): Excel's six tabs — Number, Alignment, Font,
// Border, Fill, Protection — over the whole selection. The dialog edits a draft:
// `base` is what the selection looks like when it opens (CalcFormatCells.state:
// each field's value, and `mixed`, the keys whose value differs across the
// selection), `changes` holds only what the user touched, and OK hands those
// back as ONE undo step. An untouched field of a mixed selection is never
// written. `values` is the base with the changes laid over it, for the tabs
// and the previews. Ctrl+1, Format ▸ Format Cells, the group launchers and the
// cell context menu all open it (CalcFormatCells.openRequested).
Tk.Dialog {
    id: dialog

    required property CalcHost host
    readonly property var cells: dialog.host.formatCells
    property var base: ({})
    property var changes: ({})
    property int tab: 0
    property string error: ""
    readonly property var tabIds: ["number", "alignment", "font", "border", "fill", "protection"]
    // The base with the touched fields laid over it (the border lines edge by edge).
    readonly property var values: {
        const merged = Object.assign({}, dialog.base, dialog.changes)
        const borders = Object.assign({}, dialog.base.borders || {})
        const touched = dialog.changes.borders || {}
        for (const key in touched) borders[key] = touched[key]
        merged.borders = borders
        return merged
    }

    // A refusal (a number format Excel would not take) reopens the dialog with the reason.
    property bool reopen: false
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    objectName: "formatCellsDialog"
    title: qsTr("Format Cells")
    subtitle: dialog.base.selection !== undefined ? dialog.base.selection : ""
    dialogWidth: Tk.Theme.size.dialogWidth * 1.7
    primaryText: qsTr("OK")

    function load(tabName) {
        dialog.base = dialog.cells.state()
        dialog.changes = ({})
        dialog.error = ""
        dialog.tab = Math.max(0, dialog.tabIds.indexOf(tabName))
    }
    function set(key, value) {
        const next = Object.assign({}, dialog.changes)
        next[key] = value
        dialog.changes = next
    }
    // One border line: style (BorderStyle as int, 0 none) and colour map.
    function setEdge(edge, style, color) {
        const borders = Object.assign({}, dialog.changes.borders || {})
        borders[edge] = { "style": style, "color": color }
        dialog.set("borders", borders)
    }
    function isMixed(key) {
        return (dialog.base.mixed || []).indexOf(key) >= 0 && !(key in dialog.changes)
    }
    // A tri-state check for a boolean field: partially checked while the selection is mixed.
    function checkState(key) {
        return dialog.isMixed(key) ? Qt.PartiallyChecked : (dialog.values[key] === true ? Qt.Checked : Qt.Unchecked)
    }
    onAccepted: {
        const problem = dialog.cells.apply(dialog.changes)
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.TabStrip {
            objectName: "formatCellsTabs"
            model: [qsTr("Number"), qsTr("Alignment"), qsTr("Font"), qsTr("Border"), qsTr("Fill"), qsTr("Protection")]
            currentIndex: dialog.tab
            onTabActivated: function(index) { dialog.tab = index }
        }
        Tk.Notice {
            objectName: "formatCellsError"
            visible: dialog.error.length > 0
            variant: "danger"
            text: dialog.error
        }
        FormatCellsNumberTab { dialog: dialog; visible: dialog.tab === 0 }
        FormatCellsAlignmentTab { dialog: dialog; visible: dialog.tab === 1 }
        FormatCellsFontTab { dialog: dialog; visible: dialog.tab === 2 }
        FormatCellsBorderTab { dialog: dialog; visible: dialog.tab === 3 }
        FormatCellsFillTab { dialog: dialog; visible: dialog.tab === 4 }
        FormatCellsProtectionTab { dialog: dialog; visible: dialog.tab === 5 }
    }
}
