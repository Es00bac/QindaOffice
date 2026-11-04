// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Insert and Delete (Ctrl+Shift++, Ctrl+-) over cells, and Insert Copied Cells
// / Insert Cut Cells (M106, D-123): which way the cells shift — right or down
// to make room, left or up to close the gap — or the whole row or column.
// One undo step; Excel's refusal (a table or merged cell cut in two, part of
// an array…) is said in the status bar and nothing changes.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property string mode: "insert"
    property int choice: 0
    property var state: ({})

    readonly property bool inserting: dialog.mode !== "delete"
    readonly property bool wholeLines: dialog.mode === "insert" || dialog.mode === "delete"
    readonly property var labels: dialog.inserting
        ? [qsTr("Shift cells right"), qsTr("Shift cells down"), qsTr("Entire row"), qsTr("Entire column")]
        : [qsTr("Shift cells left"), qsTr("Shift cells up"), qsTr("Entire row"), qsTr("Entire column")]

    objectName: "insertDeleteCellsDialog"
    title: dialog.mode === "delete" ? qsTr("Delete")
         : dialog.mode === "insertCopied" ? qsTr("Insert Paste")
         : dialog.mode === "insertCut" ? qsTr("Insert Paste") : qsTr("Insert")
    subtitle: dialog.state.range || ""
    dialogWidth: 340
    primaryText: qsTr("OK")

    function load(mode) {
        dialog.mode = mode
        dialog.state = dialog.host.editing.cellsDialogState(mode)
        dialog.choice = 0
    }
    onAccepted: dialog.host.editing.applyCells(dialog.mode, dialog.choice)

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: 0
        Repeater {
            model: dialog.wholeLines ? 4 : 2
            Tk.RadioButton {
                required property int index
                objectName: "insertDeleteCellsChoice_" + index
                text: dialog.labels[index]
                checked: dialog.choice === index
                onToggled: if (checked) dialog.choice = index
            }
        }
    }
}
