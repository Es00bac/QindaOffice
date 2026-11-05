// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk

Tk.Flex {
    id: page
    required property var geometry
    signal edited(var change)
    objectName: "chartPlacementEditor"
    direction: Tk.Flex.Column
    gap: Tk.Theme.space.sm
    Tk.Label { text: qsTr("Size and properties"); font.weight: Font.DemiBold }
    Tk.ComboBox {
        objectName: "chartPlacementMode"
        model: [qsTr("Move with cells"), qsTr("Move and size with cells"), qsTr("Keep fixed on the sheet")]
        currentIndex: page.geometry.placement || 0
        onActivated: function(i) { page.edited({ placement: i }) }
    }
    Tk.CheckBox {
        objectName: "chartLockAspect"
        text: qsTr("Lock aspect ratio")
        checked: page.geometry.lockAspect === true
        onToggled: page.edited({ lockAspect: checked })
    }
    Tk.CheckBox {
        objectName: "chartLocked"
        text: qsTr("Locked when sheet is protected")
        checked: page.geometry.locked !== false
        onToggled: page.edited({ locked: checked })
    }
    Tk.CheckBox {
        objectName: "chartPrintable"
        text: qsTr("Print chart")
        checked: page.geometry.printable !== false
        onToggled: page.edited({ printable: checked })
    }
}
