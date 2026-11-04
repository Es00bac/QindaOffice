// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Format ▸ Default Width (M107, D-124): the standard column width of the
// sheet, in characters of the default font (Excel's unit; 8.43 for a new
// sheet). Columns that were never sized take it; a column set by hand keeps
// its own width. It is written as the sheet's `defaultColWidth`.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property string error: ""
    property bool reopen: false
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    objectName: "defaultWidthDialog"
    title: qsTr("Standard Width")
    dialogWidth: 340
    primaryText: qsTr("OK")

    function load() {
        field.value = dialog.host.formatCells.defaultWidthCharacters()
        dialog.error = ""
    }
    onAccepted: {
        const problem = dialog.host.formatCells.applyDefaultWidth(field.value)
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }
    onOpened: field.forceActiveFocus(Qt.TabFocusReason)

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.PropertyRow {
            label: qsTr("Standard column width")
            Tk.NumberField { id: field; objectName: "defaultWidthValue"; from: 0; to: 255; decimals: 2 }
        }
        Tk.Notice {
            objectName: "defaultWidthError"
            visible: dialog.error.length > 0
            variant: "danger"
            text: dialog.error
        }
    }
}
