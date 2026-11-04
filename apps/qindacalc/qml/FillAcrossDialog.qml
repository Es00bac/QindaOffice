// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Fill ▸ Across Worksheets (M106, D-123): the selected cells of this sheet
// copied to the same cells of the other grouped sheets — All, Contents or
// Formats. One undo step.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property int what: 0

    objectName: "fillAcrossDialog"
    title: qsTr("Fill Across Worksheets")
    dialogWidth: 320
    primaryText: qsTr("OK")

    function load() { dialog.what = 0 }
    onAccepted: {
        const why = dialog.host.editing.applyFillAcross(dialog.what)
        if (why.length > 0) dialog.host.showStatusMessage(why, 6000)
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: 0
        Tk.Caption { text: qsTr("Fill") }
        Repeater {
            model: [qsTr("All"), qsTr("Contents"), qsTr("Formats")]
            Tk.RadioButton {
                required property string modelData
                required property int index
                objectName: "fillAcross_" + index
                text: modelData
                checked: dialog.what === index
                onToggled: if (checked) dialog.what = index
            }
        }
    }
}
