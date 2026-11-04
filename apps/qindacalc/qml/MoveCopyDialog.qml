// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Move or Copy (M107, D-124): the active sheet goes before another sheet of
// this workbook, or to the end, and "Create a copy" leaves the original where
// it is and puts a copy (named "Sheet1 (2)" unless you type a name) at the
// chosen place. Moving a sheet to another open workbook is not offered: a
// QindaCalc window owns one workbook and the windows do not exchange sheets,
// so the "To book" list Excel shows would have one entry. One undo step.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var info: ({ "sheets": [], "active": 0, "name": "" })
    property int before: 0
    property bool copy: false
    property string copyName: ""
    property string error: ""
    property bool reopen: false
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    objectName: "moveCopyDialog"
    title: qsTr("Move or Copy")
    subtitle: dialog.info.name
    dialogWidth: Tk.Theme.size.dialogWidth
    primaryText: qsTr("OK")

    function load() {
        dialog.info = dialog.host.formatCells.moveCopyState()
        dialog.before = Math.min(dialog.info.active + 1, dialog.info.sheets.length)
        dialog.copy = false
        dialog.copyName = ""
        dialog.error = ""
    }
    onAccepted: {
        const problem = dialog.host.formatCells.moveOrCopySheet(dialog.before, dialog.copy, dialog.copyName)
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.PropertyRow {
            label: qsTr("To book")
            Tk.ComboBox {
                objectName: "moveCopyBook"
                model: [qsTr("(this workbook)")]
                currentIndex: 0
                enabled: false
            }
        }
        Tk.SectionHeader { title: qsTr("Before sheet") }
        Tk.Scroll {
            implicitHeight: 150
            Tk.Flex {
                direction: Tk.Flex.Column
                Repeater {
                    model: dialog.info.sheets.concat([qsTr("(move to end)")])
                    Tk.ListRow {
                        required property string modelData
                        required property int index
                        objectName: "moveCopySheet_" + index
                        text: modelData
                        selected: dialog.before === index
                        onClicked: dialog.before = index
                    }
                }
            }
        }
        Tk.CheckBox {
            objectName: "moveCopyCreateCopy"
            text: qsTr("Create a copy")
            checked: dialog.copy
            onToggled: dialog.copy = checked
        }
        Tk.PropertyRow {
            visible: dialog.copy
            label: qsTr("Name of the copy")
            Tk.TextField {
                objectName: "moveCopyName"
                text: dialog.copyName
                placeholderText: qsTr("Automatic")
                onTextEdited: dialog.copyName = text
            }
        }
        Tk.Notice {
            objectName: "moveCopyError"
            visible: dialog.error.length > 0
            variant: "danger"
            text: dialog.error
        }
    }
}
