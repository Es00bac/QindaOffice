// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// One Analysis ToolPak tool's dialog (M108, D-125). The fields — Excel's
// labels, in Excel's order — come from the host as descriptors
// (CalcAnalysis::toolFields), so one dialog serves all nineteen tools: range
// boxes, numbers, check boxes and choices, then the output options (an
// Output Range or a New Worksheet Ply). A choice the later fields depend on
// (a distribution, the sampling method, the output place) asks the host for
// the fields again. OK runs the tool and writes its tables: one undo step.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property int tool: 0
    property var fields: []
    property var answers: ({})
    property string error: ""
    property bool reopen: false

    objectName: "dataAnalysisParamsDialog"
    title: dialog.host.analysis.toolNames()[dialog.tool] || qsTr("Data Analysis")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.3
    primaryText: qsTr("OK")
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    // Defaults of fields that have no answer yet join the answers.
    function adopt(list) {
        const next = Object.assign({}, dialog.answers)
        for (const f of list) {
            if (f.key && next[f.key] === undefined) next[f.key] = f.value
        }
        dialog.answers = next
        dialog.fields = list
    }
    function load(tool) {
        dialog.tool = tool
        dialog.error = ""
        dialog.answers = ({})
        dialog.adopt(dialog.host.analysis.toolFields(tool, ({})))
    }
    function setAnswer(key, value, refresh) {
        const next = Object.assign({}, dialog.answers)
        next[key] = value
        dialog.answers = next
        if (refresh) dialog.adopt(dialog.host.analysis.toolFields(dialog.tool, next))
    }
    onAccepted: {
        const problem = dialog.host.analysis.runTool(dialog.tool, dialog.answers)
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }

    Tk.Scroll {
        implicitHeight: Tk.Theme.size.row * 13
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.Notice { objectName: "dataAnalysisError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
            Repeater {
                model: dialog.fields
                Tk.Flex {
                    id: row
                    required property var modelData
                    required property int index
                    readonly property string key: modelData.key
                    direction: Tk.Flex.Column
                    gap: Tk.Theme.space.xs
                    Tk.SectionHeader { visible: row.modelData.kind === "section"; title: row.modelData.label }
                    Tk.CheckBox {
                        visible: row.modelData.kind === "check"
                        objectName: "toolField_" + row.key
                        text: row.modelData.label
                        checked: dialog.answers[row.key] === true
                        onToggled: dialog.setAnswer(row.key, checked, false)
                    }
                    Tk.PropertyRow {
                        visible: ["range", "number", "text", "choice"].indexOf(row.modelData.kind) >= 0
                        label: row.modelData.label
                        Loader {
                            sourceComponent: row.modelData.kind === "choice" ? choiceControl : fieldControl
                            Tk.Flex.grow: 1
                        }
                    }
                    Tk.Caption { visible: (row.modelData.hint || "").length > 0; text: row.modelData.hint || ""; muted: true }
                    Component {
                        id: fieldControl
                        Tk.TextField {
                            objectName: "toolField_" + row.key
                            mono: row.modelData.kind !== "text"
                            text: dialog.answers[row.key] === undefined ? "" : String(dialog.answers[row.key])
                            onTextEdited: dialog.setAnswer(row.key, text, false)
                        }
                    }
                    Component {
                        id: choiceControl
                        Tk.ComboBox {
                            objectName: "toolField_" + row.key
                            model: row.modelData.choices
                            currentIndex: Number(dialog.answers[row.key] || 0)
                            onActivated: function(i) { dialog.setAnswer(row.key, i, row.modelData.refresh === true) }
                        }
                    }
                }
            }
        }
    }
}
