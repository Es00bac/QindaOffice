// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Data ▸ Subtotal (M108, D-125): At each change in <column>, Use function
// <Sum … Varp>, Add subtotal to <columns>, Replace current subtotals, Page
// break between groups, Summary below data, and Remove All. The rows are
// inserted with SUBTOTAL formulas and an outline; one undo step.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var state: ({})
    property var picked: []
    property string error: ""
    property bool reopen: false

    objectName: "subtotalDialog"
    title: qsTr("Subtotal")
    subtitle: dialog.state.list || ""
    dialogWidth: Tk.Theme.size.dialogWidth * 1.1
    primaryText: qsTr("OK")
    tertiaryText: qsTr("Remove All")
    primaryEnabled: dialog.picked.length > 0
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    function load() {
        dialog.state = dialog.host.subtotalState()
        const columns = dialog.state.columns || []
        change.currentIndex = 0
        fn.currentIndex = 0
        dialog.picked = dialog.state.suggested !== undefined ? [dialog.state.suggested] : []
        replace.checked = true
        breaks.checked = false
        below.checked = true
        dialog.error = ""
    }
    function toggle(column, on) {
        const next = dialog.picked.filter(function(c) { return c !== column })
        if (on) next.push(column)
        dialog.picked = next
    }
    onAccepted: {
        const columns = dialog.state.columns || []
        const problem = dialog.host.applySubtotal({
            list: dialog.state.list, groupColumn: columns.length > 0 ? columns[change.currentIndex].index : 0,
            function: fn.currentIndex, columns: dialog.picked, replace: replace.checked,
            pageBreaks: breaks.checked, summaryBelow: below.checked
        })
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }
    onTertiary: dialog.host.removeAllSubtotals()

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { objectName: "subtotalError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.PropertyRow {
            label: qsTr("At each change in")
            Tk.ComboBox { id: change; objectName: "subtotalChange"; model: (dialog.state.columns || []).map(function(c) { return c.name }) }
        }
        Tk.PropertyRow {
            label: qsTr("Use function")
            Tk.ComboBox { id: fn; objectName: "subtotalFunction"; model: dialog.state.functions || [] }
        }
        Tk.SectionHeader { title: qsTr("Add subtotal to") }
        Tk.Scroll {
            implicitHeight: Tk.Theme.size.row * 5
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: 0
                Repeater {
                    model: dialog.state.columns || []
                    Tk.CheckBox {
                        required property var modelData
                        objectName: "subtotalColumn_" + modelData.index
                        text: modelData.name
                        checked: dialog.picked.indexOf(modelData.index) >= 0
                        onToggled: dialog.toggle(modelData.index, checked)
                    }
                }
            }
        }
        Tk.CheckBox { id: replace; objectName: "subtotalReplace"; text: qsTr("Replace current subtotals"); checked: true }
        Tk.CheckBox { id: breaks; objectName: "subtotalPageBreaks"; text: qsTr("Page break between groups") }
        Tk.CheckBox { id: below; objectName: "subtotalBelow"; text: qsTr("Summary below data"); checked: true }
    }
}
