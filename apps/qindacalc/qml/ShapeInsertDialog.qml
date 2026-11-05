// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc
Tk.Dialog {
    id: dialog
    required property CalcHost host
    property string problem: ""
    property bool reopen: false
    objectName: "shapeInsertDialog"
    title: qsTr("Insert Shape")
    dialogWidth: Tk.Theme.size.dialogWidth
    primaryText: qsTr("Insert")
    onOpened: problem = ""
    onClosed: if (reopen) { reopen = false; open() }
    onAccepted: {
        problem = host.shapeTools.insert(host.shapeTools.presets[choice.currentIndex].id, false)
        reopen = problem.length > 0
    }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.md
        Tk.Label { text: qsTr("Shape"); font.bold: true }
        Tk.ComboBox {
            id: choice
            objectName: "shapePresetChoice"
            model: dialog.host.shapeTools.presets
            textRole: "label"
            currentIndex: model.findIndex(function(entry) { return entry.id === "rect" })
        }
        ShapePreviewItem {
            objectName: "shapeInsertPreview"
            host: dialog.host
            geometry: choice.currentIndex >= 0 ? dialog.host.shapeTools.presets[choice.currentIndex].id : "rect"
            implicitHeight: Tk.Theme.size.row * 5
        }
        Tk.Notice { objectName: "shapeInsertProblem"; visible: dialog.problem.length > 0; text: dialog.problem; variant: "danger" }
    }
}
