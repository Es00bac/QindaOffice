// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs as Dialogs
import QindaTK as Tk
import QindaOffice.Calc

// Merge Styles (M107, D-124): the cell styles of another workbook file come
// into this one. A style that is new arrives; one with the same name keeps
// this workbook's definition unless "Merge styles that have the same name" is
// on (Excel asks the same question). Their theme colours follow this
// workbook's theme. One undo step.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property string path: ""
    property bool replace: false
    property string outcome: ""

    objectName: "mergeStylesDialog"
    title: qsTr("Merge Styles")
    dialogWidth: Tk.Theme.size.dialogWidth
    primaryText: qsTr("Merge")
    primaryEnabled: dialog.path.length > 0
    function load() {
        dialog.path = ""
        dialog.replace = false
        dialog.outcome = ""
    }
    onAccepted: {
        const answer = dialog.host.formatCells.cellStyles.merge(dialog.path, dialog.replace)
        dialog.outcome = answer.error.length > 0 ? answer.error : qsTr("%1 styles merged.").arg(answer.merged)
        dialog.host.showStatusMessage(dialog.outcome, 8000)
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.PropertyRow {
            label: qsTr("Merge styles from")
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.sm
                Tk.TextField {
                    objectName: "mergeStylesPath"
                    Tk.Flex.grow: 1
                    text: dialog.path
                    placeholderText: qsTr("A workbook file (.xlsx)")
                    onTextEdited: dialog.path = text
                }
                Tk.Button { objectName: "mergeStylesBrowse"; text: qsTr("Browse…"); onClicked: chooser.open() }
            }
        }
        Tk.CheckBox {
            objectName: "mergeStylesReplace"
            text: qsTr("Merge styles that have the same name")
            checked: dialog.replace
            onToggled: dialog.replace = checked
        }
    }
    Dialogs.FileDialog {
        id: chooser
        title: qsTr("Merge Styles")
        nameFilters: [qsTr("Excel workbooks (*.xlsx *.xlsm)"), qsTr("All files (*)")]
        onAccepted: dialog.path = selectedFile.toString().replace(/^file:\/\//, "")
    }
}
