// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Formulas ▸ Use in Formula ▸ Paste Names (F3; M104, D-121): the names a
// formula on this sheet can use — the workbook's and the sheet's own — and OK
// pastes the chosen one into the formula; Paste List writes every name and
// what it refers to into the sheet from the active cell down.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var names: []
    property string selected: ""

    signal chosen(string name)

    objectName: "pasteNamesDialog"
    title: qsTr("Paste Name")
    primaryText: qsTr("OK")
    tertiaryText: qsTr("Paste List")
    primaryEnabled: dialog.selected.length > 0

    function load() {
        dialog.names = dialog.host.formulas.nameChoices
        dialog.selected = dialog.names.length > 0 ? dialog.names[0].name : ""
    }
    onAccepted: dialog.chosen(dialog.selected)
    onTertiary: {
        dialog.host.formulas.pasteNameList()
        dialog.close()
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.SectionHeader { title: qsTr("Paste name"); count: String(dialog.names.length) }
        Tk.Scroll {
            objectName: "pasteNameList"
            implicitHeight: Tk.Theme.size.row * 7
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: 0
                Repeater {
                    model: dialog.names
                    Tk.ListRow {
                        required property var modelData
                        objectName: "pasteName_" + modelData.name
                        text: modelData.name
                        secondaryText: modelData.refersTo
                        selected: dialog.selected === modelData.name
                        onClicked: dialog.selected = modelData.name
                        onDoubleClicked: { dialog.selected = modelData.name; dialog.accept() }
                    }
                }
                Tk.Caption {
                    visible: dialog.names.length === 0
                    muted: true
                    text: qsTr("There are no names to paste.")
                }
            }
        }
    }
}
