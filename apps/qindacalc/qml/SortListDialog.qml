// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Sort ▸ Order ▸ Custom List… (M108, D-125): the ordered lists Excel offers
// (Sun, Mon, Tue … / Sunday, Monday … / Jan, Feb … / January, February …); the
// level sorts by the position of its values in the chosen one.
Tk.Dialog {
    id: dialog

    required property SortDialog sort
    property int level: 0
    property int chosen: 0

    objectName: "sortCustomListDialog"
    title: qsTr("Custom Lists")
    primaryText: qsTr("OK")

    function load(level) {
        dialog.level = level
        dialog.chosen = 0
    }
    onAccepted: dialog.sort.setList(dialog.level, dialog.sort.lists[dialog.chosen] || [])

    Tk.Scroll {
        implicitHeight: Tk.Theme.size.row * 6
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: 0
            Repeater {
                model: dialog.sort.lists
                Tk.ListRow {
                    required property var modelData
                    required property int index
                    objectName: "sortCustomList_" + index
                    text: modelData.join(", ")
                    selected: dialog.chosen === index
                    onClicked: dialog.chosen = index
                }
            }
        }
    }
}
