// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Go To Special (M106, D-123): Notes, Constants and Formulas (by the type of
// result), Blanks, Current region, Current array, Objects, Row and Column
// differences, Precedents and Dependents (Direct only or All levels), Last
// cell, Visible cells only, Conditional formats and Data validation (All or
// Same). The selection becomes those cells, as several areas.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var state: ({})
    property int kind: 1
    property bool allLevels: false
    property bool same: false
    property bool numbers: true
    property bool text: true
    property bool logicals: true
    property bool errors: true

    readonly property var kindLabels: [qsTr("Notes"), qsTr("Constants"), qsTr("Formulas"), qsTr("Blanks"),
        qsTr("Current region"), qsTr("Current array"), qsTr("Objects"), qsTr("Row differences"),
        qsTr("Column differences"), qsTr("Precedents"), qsTr("Dependents"), qsTr("Last cell"),
        qsTr("Visible cells only"), qsTr("Conditional formats"), qsTr("Data validation")]

    objectName: "goToSpecialDialog"
    title: qsTr("Go To Special")
    subtitle: dialog.state.single === true ? qsTr("Searching the whole sheet") : qsTr("Searching the selection")
    dialogWidth: Tk.Theme.size.dialogWidth + 120
    primaryText: qsTr("OK")

    function load() {
        dialog.state = dialog.host.editing.goToSpecialState()
        dialog.kind = 1
        dialog.allLevels = false
        dialog.same = false
        dialog.numbers = dialog.text = dialog.logicals = dialog.errors = true
    }
    onAccepted: {
        const why = dialog.host.editing.applyGoToSpecial({
            kind: dialog.kind, numbers: dialog.numbers, text: dialog.text, logicals: dialog.logicals,
            errors: dialog.errors, allLevels: dialog.allLevels, same: dialog.same })
        if (why.length > 0) dialog.host.showStatusMessage(why, 6000)
    }

    Tk.Flex {
        direction: Tk.Flex.Row
        gap: Tk.Theme.space.lg
        Tk.Flex {
            Tk.Flex.grow: 1
            direction: Tk.Flex.Column
            gap: 0
            Tk.SectionHeader { title: qsTr("Select") }
            Repeater {
                model: dialog.kindLabels
                Tk.RadioButton {
                    required property string modelData
                    required property int index
                    objectName: "goToSpecialKind_" + index
                    text: modelData
                    small: true
                    checked: dialog.kind === index
                    onToggled: if (checked) dialog.kind = index
                }
            }
        }
        Tk.Flex {
            Tk.Flex.grow: 1
            direction: Tk.Flex.Column
            gap: 0
            // Constants and Formulas: the types of value that count.
            Tk.SectionHeader { title: qsTr("Constants / Formulas"); visible: dialog.kind === 1 || dialog.kind === 2 }
            Tk.CheckBox { objectName: "goToSpecialNumbers"; text: qsTr("Numbers"); small: true; visible: dialog.kind === 1 || dialog.kind === 2
                          checked: dialog.numbers; onToggled: dialog.numbers = checked }
            Tk.CheckBox { objectName: "goToSpecialText"; text: qsTr("Text"); small: true; visible: dialog.kind === 1 || dialog.kind === 2
                          checked: dialog.text; onToggled: dialog.text = checked }
            Tk.CheckBox { objectName: "goToSpecialLogicals"; text: qsTr("Logicals"); small: true; visible: dialog.kind === 1 || dialog.kind === 2
                          checked: dialog.logicals; onToggled: dialog.logicals = checked }
            Tk.CheckBox { objectName: "goToSpecialErrors"; text: qsTr("Errors"); small: true; visible: dialog.kind === 1 || dialog.kind === 2
                          checked: dialog.errors; onToggled: dialog.errors = checked }
            // Precedents and Dependents: how far.
            Tk.SectionHeader { title: qsTr("Levels"); visible: dialog.kind === 9 || dialog.kind === 10 }
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: 0
                visible: dialog.kind === 9 || dialog.kind === 10
                Tk.RadioButton { objectName: "goToSpecialDirect"; text: qsTr("Direct only"); small: true
                                 checked: !dialog.allLevels; onToggled: if (checked) dialog.allLevels = false }
                Tk.RadioButton { objectName: "goToSpecialAllLevels"; text: qsTr("All levels"); small: true
                                 checked: dialog.allLevels; onToggled: if (checked) dialog.allLevels = true }
            }
            // Conditional formats and Data validation: all, or the same as the active cell's.
            Tk.SectionHeader { title: qsTr("Of"); visible: dialog.kind === 13 || dialog.kind === 14 }
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: 0
                visible: dialog.kind === 13 || dialog.kind === 14
                Tk.RadioButton { objectName: "goToSpecialAll"; text: qsTr("All"); small: true
                                 checked: !dialog.same; onToggled: if (checked) dialog.same = false }
                Tk.RadioButton { objectName: "goToSpecialSame"; text: qsTr("Same"); small: true
                                 checked: dialog.same; onToggled: if (checked) dialog.same = true }
            }
        }
    }
}
