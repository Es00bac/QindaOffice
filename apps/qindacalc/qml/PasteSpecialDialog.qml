// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Edit ▸ Paste Special… (Ctrl+Alt+V, M106, D-123): what to paste (All, All
// using Source theme, Formulas, Values, Formats, Comments and Notes,
// Validation, All except borders, Column widths, Formulas and number
// formats, Values and number formats, All merging conditional formats), the
// Operation on the cells under it, Skip blanks and Transpose, and Paste Link.
// One undo step; a refusal is Excel's message in the status bar.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var state: ({})
    property int what: 0
    property int operation: 0
    property bool skipBlanks: false
    property bool transpose: false

    readonly property var whatLabels: [qsTr("All"), qsTr("All using Source theme"), qsTr("Formulas"), qsTr("Values"),
        qsTr("Formats"), qsTr("Comments and Notes"), qsTr("Validation"), qsTr("All except borders"),
        qsTr("Column widths"), qsTr("Formulas and number formats"), qsTr("Values and number formats"),
        qsTr("All merging conditional formats")]
    readonly property var operationLabels: [qsTr("None"), qsTr("Add"), qsTr("Subtract"), qsTr("Multiply"), qsTr("Divide")]
    // An operation works on what pastes numbers or formulas (Excel greys it out otherwise).
    readonly property bool operationApplies: [0, 1, 2, 3, 7, 9, 10, 11].indexOf(dialog.what) >= 0

    objectName: "pasteSpecialDialog"
    title: qsTr("Paste Special")
    subtitle: dialog.state.source === "html" ? qsTr("A table from another program")
        : dialog.state.source === "text" ? qsTr("Text") : ""
    dialogWidth: Tk.Theme.size.dialogWidth + 140
    primaryText: qsTr("OK")
    primaryEnabled: dialog.state.source !== undefined && dialog.state.source !== ""

    function load() {
        dialog.state = dialog.host.editing.pasteSpecialState()
        dialog.what = 0
        dialog.operation = 0
        dialog.skipBlanks = false
        dialog.transpose = false
    }
    onAccepted: dialog.host.editing.applyPasteSpecial(dialog.what, dialog.operationApplies ? dialog.operation : 0,
                                                      dialog.skipBlanks, dialog.transpose, false)

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.lg
            Tk.Flex {
                Tk.Flex.grow: 1
                direction: Tk.Flex.Column
                gap: 0
                Tk.SectionHeader { title: qsTr("Paste") }
                Repeater {
                    model: dialog.whatLabels
                    Tk.RadioButton {
                        required property string modelData
                        required property int index
                        objectName: "pasteSpecialWhat_" + index
                        text: modelData
                        small: true
                        checked: dialog.what === index
                        onToggled: if (checked) dialog.what = index
                    }
                }
            }
            Tk.Flex {
                Tk.Flex.grow: 1
                direction: Tk.Flex.Column
                gap: 0
                Tk.SectionHeader { title: qsTr("Operation") }
                Repeater {
                    model: dialog.operationLabels
                    Tk.RadioButton {
                        required property string modelData
                        required property int index
                        objectName: "pasteSpecialOperation_" + index
                        text: modelData
                        small: true
                        enabled: dialog.operationApplies || index === 0
                        checked: dialog.operation === index
                        onToggled: if (checked) dialog.operation = index
                    }
                }
                Tk.Spacer { }
                Tk.CheckBox {
                    objectName: "pasteSpecialSkipBlanks"
                    text: qsTr("Skip blanks")
                    checked: dialog.skipBlanks
                    onToggled: dialog.skipBlanks = checked
                }
                Tk.CheckBox {
                    objectName: "pasteSpecialTranspose"
                    text: qsTr("Transpose")
                    checked: dialog.transpose
                    onToggled: dialog.transpose = checked
                }
            }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            Tk.Button {
                objectName: "pasteSpecialLink"
                text: qsTr("Paste Link")
                iconName: "link"
                enabled: dialog.state.canLink === true
                tooltip: enabled ? qsTr("Paste formulas that refer to the copied cells")
                                 : qsTr("Paste Link needs cells copied from this workbook")
                onClicked: {
                    dialog.host.editing.applyPasteSpecial(0, 0, false, false, true)
                    dialog.close()
                }
            }
        }
    }
}
