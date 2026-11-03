// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Formulas ▸ Create from Selection (Ctrl+Shift+F3; M104, D-121): names from
// the labels at the edges of the selection — top row, left column, bottom row,
// right column — each referring to the rest of its column or row. The notice
// says how many names the choice makes and which existing ones it replaces.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var preview: ({ names: [], replaces: [], skipped: [] })
    property string error: ""

    objectName: "createNamesDialog"
    title: qsTr("Create Names from Selection")
    primaryText: qsTr("OK")
    primaryEnabled: dialog.preview.names.length > 0

    function load() {
        top.checked = true
        left.checked = false
        bottom.checked = false
        right.checked = false
        dialog.error = ""
        dialog.update()
    }
    function update() {
        dialog.preview = dialog.host.formulas.createNamesPreview(top.checked, left.checked, bottom.checked, right.checked)
    }
    onAccepted: {
        const problem = dialog.host.formulas.createNames(top.checked, left.checked, bottom.checked, right.checked)
        if (problem.length > 0) dialog.error = problem
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.xs
        Tk.Caption { text: qsTr("Create names from values in the:") }
        Tk.CheckBox { id: top; objectName: "createNamesTop"; text: qsTr("Top row"); onToggled: dialog.update() }
        Tk.CheckBox { id: left; objectName: "createNamesLeft"; text: qsTr("Left column"); onToggled: dialog.update() }
        Tk.CheckBox { id: bottom; objectName: "createNamesBottom"; text: qsTr("Bottom row"); onToggled: dialog.update() }
        Tk.CheckBox { id: right; objectName: "createNamesRight"; text: qsTr("Right column"); onToggled: dialog.update() }
        Tk.Notice {
            objectName: "createNamesSummary"
            variant: dialog.preview.names.length > 0 ? "info" : "warning"
            text: dialog.preview.names.length > 0
                  ? qsTr("%1 names will be made.").arg(dialog.preview.names.length)
                    + (dialog.preview.replaces.length > 0 ? " " + qsTr("These already exist and will be replaced: %1.").arg(dialog.preview.replaces.join(", ")) : "")
                    + (dialog.preview.skipped.length > 0 ? " " + qsTr("Not usable as names: %1.").arg(dialog.preview.skipped.join(", ")) : "")
                  : qsTr("Choose a side whose cells hold the labels.")
        }
        Tk.Notice { objectName: "createNamesError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
    }
}
