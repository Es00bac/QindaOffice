// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Format Cells ▸ Font (M107, D-124): family, style (Regular, Italic, Bold,
// Bold Italic), size, Excel's four underlines, the colour (the workbook's
// theme colours with their tints, the standard colours, Automatic), the
// effects — strikethrough, superscript, subscript — and a preview drawn by
// the grid's own painter. A mixed selection shows an empty family or size
// until it is touched.
Loader {
    id: tab

    required property var dialog

    active: tab.dialog.visible
    sourceComponent: Component {
        Tk.Flex {
            id: page
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            readonly property var values: tab.dialog.values
            readonly property var families: tab.dialog.cells.fontNames()
            readonly property var sizes: ["8", "9", "10", "11", "12", "14", "16", "18", "20", "22", "24", "26", "28", "36", "48", "72"]
            readonly property var styles: [qsTr("Regular"), qsTr("Italic"), qsTr("Bold"), qsTr("Bold Italic")]
            readonly property int styleIndex: (page.values.bold ? 2 : 0) + (page.values.italic ? 1 : 0)
            readonly property var underlines: [qsTr("None"), qsTr("Single"), qsTr("Double"), qsTr("Single Accounting"), qsTr("Double Accounting")]

            Tk.Grid {
                columns: "1fr 1fr"
                gap: Tk.Theme.space.sm
                columnGap: Tk.Theme.space.md
                Tk.PropertyRow {
                    label: qsTr("Font")
                    Tk.ComboBox {
                        objectName: "fontFamily"
                        model: page.families
                        currentIndex: tab.dialog.isMixed("fontFamily") || page.values.fontFamily === "" ? -1 : page.families.indexOf(page.values.fontFamily)
                        placeholderText: page.values.fontFamily === "" ? qsTr("Default") : ""
                        onActivated: function(index) { tab.dialog.set("fontFamily", page.families[index]) }
                    }
                }
                Tk.PropertyRow {
                    label: qsTr("Font style")
                    Tk.ComboBox {
                        objectName: "fontStyle"
                        model: page.styles
                        currentIndex: tab.dialog.isMixed("bold") || tab.dialog.isMixed("italic") ? -1 : page.styleIndex
                        onActivated: function(index) {
                            tab.dialog.set("bold", index >= 2)
                            tab.dialog.set("italic", index % 2 === 1)
                        }
                    }
                }
                Tk.PropertyRow {
                    label: qsTr("Size")
                    Tk.ComboBox {
                        objectName: "fontSize"
                        editable: true
                        model: page.sizes
                        currentIndex: tab.dialog.isMixed("fontSize") ? -1 : page.sizes.indexOf(String(page.values.fontSize > 0 ? page.values.fontSize : 11))
                        onActivated: function(index) { tab.dialog.set("fontSize", Number(page.sizes[index])) }
                        onAccepted: if (Number(editText) > 0) tab.dialog.set("fontSize", Number(editText))
                    }
                }
                Tk.PropertyRow {
                    label: qsTr("Underline")
                    Tk.ComboBox {
                        objectName: "fontUnderline"
                        model: page.underlines
                        currentIndex: tab.dialog.isMixed("underline") ? -1 : page.values.underline
                        onActivated: function(index) { tab.dialog.set("underline", index) }
                    }
                }
                Tk.PropertyRow {
                    label: qsTr("Color")
                    FormatColorButton {
                        objectName: "fontColor"
                        host: tab.dialog.host
                        allowAutomatic: true
                        allowNone: false
                        value: tab.dialog.isMixed("fontColor") ? ({}) : (page.values.fontColor && page.values.fontColor.color ? page.values.fontColor : ({ "kind": "auto", "color": "#202028" }))
                        onPicked: function(color) { tab.dialog.set("fontColor", color.kind === "auto" ? ({}) : color) }
                    }
                }
            }
            Tk.SectionHeader { title: qsTr("Effects") }
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.md
                wrap: Tk.Flex.Wrap
                Tk.CheckBox {
                    objectName: "fontStrike"
                    tristate: tab.dialog.isMixed("strike")
                    text: qsTr("Strikethrough")
                    checkState: tab.dialog.checkState("strike")
                    onToggled: tab.dialog.set("strike", checkState === Qt.Checked)
                }
                Tk.CheckBox {
                    objectName: "fontSuperscript"
                    text: qsTr("Superscript")
                    checked: page.values.script === 1
                    onToggled: tab.dialog.set("script", checked ? 1 : 0)
                }
                Tk.CheckBox {
                    objectName: "fontSubscript"
                    text: qsTr("Subscript")
                    checked: page.values.script === 2
                    onToggled: tab.dialog.set("script", checked ? 2 : 0)
                }
            }
            Tk.SectionHeader { title: qsTr("Preview") }
            FormatPreviewItem {
                objectName: "fontPreview"
                implicitWidth: 260
                implicitHeight: 64
                fields: page.values
                text: qsTr("AaBbCc")
            }
        }
    }
}
