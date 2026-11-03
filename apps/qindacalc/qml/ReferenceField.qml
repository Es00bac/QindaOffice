// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk

// A reference typed or picked from the grid (M104, D-121): the text field and
// Excel's collapse button, which hides the owning dialog so the cells can be
// chosen on the sheet — the field's text is what the pick ends with
// (CalcFormulaDialogs.qml runs the session). Used by Function Arguments,
// Define Name and Add Watch.
Tk.Flex {
    id: field

    property string fieldName: "referenceField"
    property alias text: input.text
    property alias mono: input.mono
    property string pickTooltip: qsTr("Select cells on the sheet")

    signal pickRequested()
    signal edited(string text)

    direction: Tk.Flex.Row
    gap: Tk.Theme.space.xs
    align: Tk.Flex.Center

    Tk.TextField {
        id: input
        objectName: field.fieldName
        mono: true
        Tk.Flex.grow: 1
        onTextEdited: field.edited(text)
    }
    Tk.IconButton {
        objectName: field.fieldName + "Pick"
        small: true
        iconName: "chevrons-up-down"
        tooltip: field.pickTooltip
        onClicked: field.pickRequested()
    }
}
