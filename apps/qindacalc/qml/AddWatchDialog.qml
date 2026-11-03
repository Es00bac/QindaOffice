// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Watch Window ▸ Add Watch (M104, D-121): "Select the cells that you would
// like to watch the value of" — a reference typed or chosen on the sheet
// (every cell of a range is watched). Excel's refusal reopens the dialog.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property string error: ""

    property bool reopen: false
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }
    signal pickRequested()

    objectName: "addWatchDialog"
    title: qsTr("Add Watch")
    primaryText: qsTr("Add")
    primaryEnabled: field.text.trim().length > 0

    function load() {
        field.text = dialog.host.formulas.watchDefault()
        dialog.error = ""
    }
    function pickDone(token, text) {
        if (text !== null) field.text = "=" + text
    }
    onAccepted: {
        const problem = dialog.host.formulas.addWatch(field.text)
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }
    onOpened: field.forceActiveFocus(Qt.TabFocusReason)

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { objectName: "addWatchError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.Caption { text: qsTr("Select the cells that you would like to watch the value of:") }
        ReferenceField { id: field; fieldName: "addWatchRef"; onPickRequested: dialog.pickRequested() }
    }
}
