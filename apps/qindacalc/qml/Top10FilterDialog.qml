// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Top 10 AutoFilter (M108, D-125): the Top or Bottom N Items or Percent of a
// column's numbers. Ties at the last place stay in, as in Excel.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property int column: -1
    property string error: ""
    property bool reopen: false

    objectName: "top10FilterDialog"
    title: qsTr("Top 10 AutoFilter")
    subtitle: qsTr("Show")
    primaryText: qsTr("OK")
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    function load(column) {
        const state = dialog.host.customFilterState(column)
        dialog.column = column
        dialog.error = ""
        end.currentIndex = state.top === false ? 1 : 0
        amount.value = state.count || 10
        unit.currentIndex = state.percent === true ? 1 : 0
    }
    onAccepted: {
        const problem = dialog.host.applyFilterChoice(dialog.column, {
            type: "top10", top: end.currentIndex === 0, percent: unit.currentIndex === 1, count: amount.value
        })
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { objectName: "top10Error"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            Tk.ComboBox { id: end; objectName: "top10End"; small: true; model: [qsTr("Top"), qsTr("Bottom")] }
            Tk.NumberField { id: amount; objectName: "top10Count"; small: true; from: 1; to: 500; stepSize: 1; value: 10; Tk.Flex.grow: 1 }
            Tk.ComboBox { id: unit; objectName: "top10Unit"; small: true; model: [qsTr("Items"), qsTr("Percent")] }
        }
    }
}
