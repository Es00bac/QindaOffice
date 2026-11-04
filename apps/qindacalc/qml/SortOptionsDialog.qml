// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Sort ▸ Options… (M108, D-125): case sensitive, and whether the sort runs
// top to bottom (rows move) or left to right (columns move). Seated beside
// the Sort dialog (CalcDataDialogs.qml); OK hands the answer to it.
Tk.Dialog {
    id: dialog

    required property SortDialog sort

    objectName: "sortOptionsDialog"
    title: qsTr("Sort Options")
    primaryText: qsTr("OK")

    function load() {
        caseBox.checked = dialog.sort.caseSensitive
        topToBottom.checked = !dialog.sort.leftToRight
        sideways.checked = dialog.sort.leftToRight
    }
    onAccepted: dialog.sort.setOptions(caseBox.checked, sideways.checked)

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.CheckBox { id: caseBox; objectName: "sortCaseSensitive"; text: qsTr("Case sensitive") }
        Tk.SectionHeader { title: qsTr("Orientation") }
        Tk.RadioButton {
            id: topToBottom; objectName: "sortTopToBottom"; text: qsTr("Sort top to bottom")
            onToggled: sideways.checked = !checked
        }
        Tk.RadioButton {
            id: sideways; objectName: "sortLeftToRight"; text: qsTr("Sort left to right")
            onToggled: topToBottom.checked = !checked
        }
    }
}
