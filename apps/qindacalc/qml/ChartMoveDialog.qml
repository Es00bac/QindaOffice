// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Chart Design ▸ Move Chart (M105, D-122), Excel's dialog: the chart goes to a
// new chart sheet of its own (named here), or is an object on a worksheet —
// from a chart sheet that puts it back on the sheet. One undo step; the chart
// keeps its data and formatting.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    readonly property var tools: host.chartTools
    property var sheets: []
    property bool onChartSheet: false
    property string problem: ""

    objectName: "chartMoveDialog"
    title: qsTr("Move Chart")
    dialogWidth: Tk.Theme.size.dialogWidth
    primaryText: qsTr("OK")
    onAccepted: {
        const answer = dialog.tools.moveChart(newSheet.checked, sheetName.text,
                                              objectSheet.currentIndex >= 0 ? dialog.sheets[objectSheet.currentIndex].index : -1)
        if (answer.length > 0) dialog.host.showStatusMessage(answer, 8000)
    }

    function load() {
        const state = tools.moveState()
        onChartSheet = state.onChartSheet === true
        sheets = state.sheets || []
        sheetName.text = state.suggested || ""
        newSheet.checked = !onChartSheet
        objectIn.checked = onChartSheet
        objectSheet.currentIndex = 0
        problem = ""
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Label { text: qsTr("Choose where you want the chart to be placed:") }
        Tk.RadioButton {
            id: newSheet
            objectName: "chartMoveNewSheet"
            text: qsTr("New sheet:")
            enabled: !dialog.onChartSheet
            onToggled: if (checked) objectIn.checked = false
        }
        Tk.TextField {
            id: sheetName
            objectName: "chartMoveSheetName"
            enabled: newSheet.checked
            error: newSheet.checked && dialog.tools.sheetProblem(text).length > 0
        }
        Tk.RadioButton {
            id: objectIn
            objectName: "chartMoveObjectIn"
            text: qsTr("Object in:")
            onToggled: if (checked) newSheet.checked = false
        }
        Tk.ComboBox {
            id: objectSheet
            objectName: "chartMoveObjectSheet"
            enabled: objectIn.checked
            model: dialog.sheets
            textRole: "name"
        }
        Tk.Label {
            objectName: "chartMoveProblem"
            visible: newSheet.checked && dialog.tools.sheetProblem(sheetName.text).length > 0
            text: dialog.tools.sheetProblem(sheetName.text)
            color: Tk.Theme.color.danger
            wrapMode: Text.WordWrap
        }
    }
    primaryEnabled: newSheet.checked ? dialog.tools.sheetProblem(sheetName.text).length === 0 : (objectIn.checked && sheets.length > 0)
}
