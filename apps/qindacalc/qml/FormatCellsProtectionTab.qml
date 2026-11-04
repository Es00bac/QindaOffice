// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Format Cells ▸ Protection (M107, D-124): Locked and Hidden. They take
// effect once the sheet is protected (Review ▸ Protect Sheet): a locked cell
// refuses edits, a hidden one keeps its formula out of the formula bar.
Loader {
    id: tab

    required property var dialog

    active: tab.dialog.visible
    sourceComponent: Component {
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.CheckBox {
                objectName: "protectionLocked"
                tristate: tab.dialog.isMixed("locked")
                text: qsTr("Locked")
                checkState: tab.dialog.checkState("locked")
                onToggled: tab.dialog.set("locked", checkState === Qt.Checked)
            }
            Tk.CheckBox {
                objectName: "protectionHidden"
                tristate: tab.dialog.isMixed("hidden")
                text: qsTr("Hidden")
                checkState: tab.dialog.checkState("hidden")
                onToggled: tab.dialog.set("hidden", checkState === Qt.Checked)
            }
            Tk.Caption {
                text: qsTr("Locking cells or hiding formulas has no effect until you protect the worksheet (Review ▸ Protect Sheet).")
            }
        }
    }
}
