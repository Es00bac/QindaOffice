// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// The Custom AutoFilter dialog (M108, D-125): up to two conditions on a
// column — equals, does not equal, is greater than (or equal to), is less
// than (or equal to), begins / ends with, contains, and their negations — joined by And or Or,
// with ? for any one character and * for any run. The Equals…, Begins With…,
// Greater Than … and Between… of the Text, Number and Date Filters menus open
// it with their operator set.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property int column: -1
    property var state: ({})
    property string error: ""
    property bool reopen: false

    objectName: "customFilterDialog"
    title: qsTr("Custom AutoFilter")
    subtitle: qsTr("Show rows where the value")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.15
    primaryText: qsTr("OK")
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    // `preset` is a CustomChoice index (a menu choice starts a fresh condition),
    // -1 for Between (>= and <=), -2 for Custom Filter… (the column's own).
    function load(column, preset) {
        dialog.column = column
        dialog.state = dialog.host.customFilterState(column)
        dialog.error = ""
        const rows = dialog.state.rows || []
        if (preset === -2) {
            op1.currentIndex = rows[0].choice
            value1.text = rows[0].operand
            op2.currentIndex = rows[1].choice
            value2.text = rows[1].operand
            both.checked = dialog.state.and !== false
        } else {
            op1.currentIndex = preset === -1 ? 3 : preset
            op2.currentIndex = preset === -1 ? 5 : 0
            value1.text = ""
            value2.text = ""
            both.checked = true
        }
        either.checked = !both.checked
    }
    onAccepted: {
        const problem = dialog.host.applyFilterChoice(dialog.column, {
            type: "custom", and: both.checked,
            rows: [{ choice: op1.currentIndex, operand: value1.text }, { choice: op2.currentIndex, operand: value2.text }]
        })
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { objectName: "customFilterError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            Tk.ComboBox { id: op1; objectName: "customFilterOp1"; small: true; model: dialog.state.choices || []; Tk.Flex.grow: 1; Tk.Flex.basis: 0 }
            Tk.TextField { id: value1; objectName: "customFilterValue1"; small: true; Tk.Flex.grow: 1; Tk.Flex.basis: 0 }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.md
            Tk.RadioButton { id: both; objectName: "customFilterAnd"; text: qsTr("And"); checked: true; onToggled: either.checked = !checked }
            Tk.RadioButton { id: either; objectName: "customFilterOr"; text: qsTr("Or"); onToggled: both.checked = !checked }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            Tk.ComboBox { id: op2; objectName: "customFilterOp2"; small: true; model: dialog.state.choices || []; Tk.Flex.grow: 1; Tk.Flex.basis: 0 }
            Tk.TextField { id: value2; objectName: "customFilterValue2"; small: true; Tk.Flex.grow: 1; Tk.Flex.basis: 0 }
        }
        Tk.Caption { text: qsTr("Use ? to represent any single character. Use * to represent any series of characters.") }
    }
}
