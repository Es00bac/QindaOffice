// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Format Table Element (M107, D-124): what one element of a table style
// (the header row, the first column stripe, …) does to the cells it covers —
// bold, italic and strikethrough (unset leaves the cell's own), the font
// colour, the fill, the six lines (left, right, top, bottom, and between the
// columns and between the rows) and, for a stripe, how many rows or columns
// wide it is. Only what is set is written; Clear removes the element's
// format. The cell's own formatting always wins over a table style.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property string type: ""
    property var format: ({})
    readonly property bool stripe: dialog.type.indexOf("Stripe") >= 0
    readonly property var lineKeys: [
        { "key": "top", "text": qsTr("Top") }, { "key": "bottom", "text": qsTr("Bottom") },
        { "key": "left", "text": qsTr("Left") }, { "key": "right", "text": qsTr("Right") },
        { "key": "horizontal", "text": qsTr("Between rows") }, { "key": "vertical", "text": qsTr("Between columns") }]
    signal formatted(string type)

    objectName: "tableElementDialog"
    title: qsTr("Format Table Element")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.3
    primaryText: qsTr("OK")
    tertiaryText: qsTr("Clear")
    onTertiary: {
        dialog.host.formatCells.tableStyles.setElement(dialog.type, ({}))
        dialog.formatted(dialog.type)
        dialog.close()
    }

    function load(elementType) {
        dialog.type = elementType
        dialog.format = dialog.host.formatCells.tableStyles.element(elementType)
    }
    function set(key, value) {
        const next = Object.assign({}, dialog.format)
        next[key] = value
        dialog.format = next
    }
    // Unset (null), on, off — what a table style may say about a font style.
    function triState(key) {
        const value = dialog.format[key]
        return value === null || value === undefined ? Qt.PartiallyChecked : (value ? Qt.Checked : Qt.Unchecked)
    }
    onAccepted: {
        dialog.host.formatCells.tableStyles.setElement(dialog.type, dialog.format)
        dialog.formatted(dialog.type)
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.md
            wrap: Tk.Flex.Wrap
            Repeater {
                model: [{ "key": "bold", "text": qsTr("Bold") }, { "key": "italic", "text": qsTr("Italic") }, { "key": "strike", "text": qsTr("Strikethrough") }]
                Tk.CheckBox {
                    required property var modelData
                    objectName: "tableElementFont_" + modelData.key
                    tristate: true
                    text: modelData.text
                    checkState: dialog.triState(modelData.key)
                    onToggled: dialog.set(modelData.key, checkState === Qt.PartiallyChecked ? null : checkState === Qt.Checked)
                }
            }
        }
        Tk.PropertyRow {
            label: qsTr("Font color")
            FormatColorButton {
                objectName: "tableElementFontColor"
                host: dialog.host
                allowNone: true
                value: dialog.format.fontColor || ({})
                onPicked: function(color) { dialog.set("fontColor", color) }
            }
        }
        Tk.PropertyRow {
            label: qsTr("Fill")
            FormatColorButton {
                objectName: "tableElementFill"
                host: dialog.host
                allowNone: true
                value: dialog.format.fill || ({})
                onPicked: function(color) { dialog.set("fill", color) }
            }
        }
        Tk.PropertyRow {
            visible: dialog.stripe
            label: qsTr("Stripe size")
            Tk.NumberField {
                objectName: "tableElementStripeSize"
                from: 1
                to: 9
                decimals: 0
                value: dialog.format.stripeSize || 1
                onValueModified: function(v) { dialog.set("stripeSize", Math.round(v)) }
            }
        }
        Tk.SectionHeader { title: qsTr("Lines") }
        Repeater {
            model: dialog.lineKeys
            Tk.Flex {
                required property var modelData
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.sm
                align: Tk.Flex.Center
                Tk.Label { text: modelData.text; Tk.Flex.basis: 110 }
                Tk.ComboBox {
                    objectName: "tableElementLine_" + modelData.key
                    model: dialog.host.formatCells.lineStyleNames()
                    currentIndex: dialog.format[modelData.key] && dialog.format[modelData.key].style !== undefined ? dialog.format[modelData.key].style : 0
                    onActivated: function(index) {
                        const edge = dialog.format[modelData.key]
                        dialog.set(modelData.key, index === 0 ? ({}) : { "style": index, "color": edge && edge.color ? edge.color : ({}) })
                    }
                }
                FormatColorButton {
                    objectName: "tableElementLineColor_" + modelData.key
                    host: dialog.host
                    allowAutomatic: true
                    allowNone: false
                    enabled: !!(dialog.format[modelData.key] && dialog.format[modelData.key].style > 0)
                    value: dialog.format[modelData.key] && dialog.format[modelData.key].color ? dialog.format[modelData.key].color : ({ "kind": "auto", "color": "#000000" })
                    onPicked: function(color) {
                        const edge = dialog.format[modelData.key]
                        dialog.set(modelData.key, { "style": edge.style, "color": color.kind === "auto" ? ({}) : color })
                    }
                }
            }
        }
    }
}
