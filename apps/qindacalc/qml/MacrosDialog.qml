// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Developer ▸ Macros (Alt+F8; M114, D-131): the workbook's macros — the
// public Subs without arguments, as Excel's dialog lists them — with Run,
// Edit, Create, Delete and Options. Create makes the typed name a new Sub
// in a standard module and opens the editor on it. Step Into is not here:
// QindaCalc's runtime has no debugger (docs/qindacalc.md).
Tk.Dialog {
    id: dialog

    required property CalcHost host
    readonly property CalcMacros macros: dialog.host.macros
    property string selected: ""
    signal optionsRequested(string name)

    objectName: "macrosDialog"
    title: qsTr("Macro")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.25
    primaryText: qsTr("Run")
    primaryEnabled: dialog.selected.length > 0 && dialog.exists(dialog.selected)
    secondaryText: qsTr("Cancel")

    function exists(name) {
        return dialog.macros.macroList.some(function(m) { return m.name.toLowerCase() === name.toLowerCase() })
    }
    function description(name) {
        const found = dialog.macros.macroList.find(function(m) { return m.name === name })
        return found ? (found.description.length > 0 ? found.description : qsTr("Macro %1").arg(found.name)) : ""
    }
    function load() {
        const list = dialog.macros.macroList
        dialog.selected = list.length > 0 ? list[0].name : ""
        nameField.text = dialog.selected
        problem.text = ""
    }
    function act(what) {
        const name = nameField.text.trim()
        let why = ""
        if (what === "edit") why = dialog.macros.editMacro(name)
        else if (what === "create") why = dialog.macros.createMacro(name)
        else if (what === "delete") why = dialog.macros.deleteMacro(name)
        problem.text = why
        if (why.length === 0) {
            if (what === "delete") dialog.load()
            else dialog.close()
        }
    }

    onAccepted: {
        const why = dialog.macros.runMacro(nameField.text.trim())
        if (why.length > 0) dialog.host.showStatusMessage(why, 8000)
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Label { text: qsTr("Macro name:") }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.sm
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.xs
                Tk.Flex.grow: 1
                Tk.TextField {
                    id: nameField
                    objectName: "macroNameField"
                    small: true
                    onTextEdited: dialog.selected = nameField.text.trim()
                }
                Tk.Box {
                    color: Tk.Theme.color.inputBg
                    borderWidth: Tk.Theme.size.border
                    borderColor: Tk.Theme.color.inputBorder
                    implicitHeight: 160
                    Tk.Scroll {
                        Tk.Flex {
                            direction: Tk.Flex.Column
                            gap: 0
                            Repeater {
                                model: dialog.macros.macroList
                                Tk.ListRow {
                                    required property var modelData
                                    objectName: "macroRow_" + modelData.name
                                    small: true
                                    text: modelData.name
                                    selected: modelData.name === dialog.selected
                                    onClicked: { dialog.selected = modelData.name; nameField.text = modelData.name }
                                    onDoubleClicked: { dialog.selected = modelData.name; nameField.text = modelData.name; dialog.accept() }
                                }
                            }
                            Tk.Label {
                                visible: dialog.macros.macroList.length === 0
                                muted: true
                                text: dialog.macros.hasProject ? qsTr("No macros") : qsTr("This workbook has no macros yet")
                            }
                        }
                    }
                }
            }
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.xs
                Tk.Button {
                    objectName: "macroEdit"
                    text: qsTr("Edit")
                    enabled: dialog.exists(nameField.text.trim())
                    onClicked: dialog.act("edit")
                }
                Tk.Button {
                    objectName: "macroCreate"
                    text: qsTr("Create")
                    enabled: nameField.text.trim().length > 0 && !dialog.exists(nameField.text.trim())
                    onClicked: dialog.act("create")
                }
                Tk.Button {
                    objectName: "macroDelete"
                    text: qsTr("Delete")
                    enabled: dialog.exists(nameField.text.trim())
                    onClicked: dialog.act("delete")
                }
                Tk.Button {
                    objectName: "macroOptions"
                    text: qsTr("Options…")
                    enabled: dialog.exists(nameField.text.trim())
                    onClicked: { dialog.optionsRequested(nameField.text.trim()); dialog.close() }
                }
            }
        }
        Tk.Label {
            objectName: "macroDescription"
            text: dialog.description(dialog.selected)
            wrapMode: Text.Wrap
            Tk.Flex.alignSelf: Tk.Flex.Stretch
        }
        Tk.Label {
            id: problem
            objectName: "macroProblem"
            visible: text.length > 0
            color: Tk.Theme.color.danger
            wrapMode: Text.Wrap
        }
    }
}
