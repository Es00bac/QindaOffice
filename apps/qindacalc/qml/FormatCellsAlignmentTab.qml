// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Format Cells ▸ Alignment (M107, D-124): Excel's horizontal and vertical
// placements, indent, orientation (a dial and degrees, or vertical text),
// wrap text, shrink to fit, merge cells and the text direction. Wrap and
// shrink exclude each other, an indent belongs to Left, Right and
// Distributed. Orientation is stored in Excel's encoding (1°–90° counter-
// clockwise, 91–180 for 1°–90° clockwise, 255 for the letters stacked);
// the dial and the field show -90…90 (positive: counterclockwise).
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
            // Excel's horizontal values, in the order of its list.
            readonly property var horizontal: [
                { "text": qsTr("General"), "value": 0 }, { "text": qsTr("Left (Indent)"), "value": 4 },
                { "text": qsTr("Center"), "value": 1 }, { "text": qsTr("Right (Indent)"), "value": 2 },
                { "text": qsTr("Fill"), "value": 3 }, { "text": qsTr("Justify"), "value": 5 },
                { "text": qsTr("Center Across Selection"), "value": 6 }, { "text": qsTr("Distributed (Indent)"), "value": 7 }]
            readonly property var vertical: [qsTr("Top"), qsTr("Center"), qsTr("Bottom"), qsTr("Justify"), qsTr("Distributed")]
            readonly property bool stacked: page.values.rotation === 255
            readonly property int degrees: page.stacked ? 0 : (page.values.rotation > 90 ? -(page.values.rotation - 90) : page.values.rotation)
            readonly property bool indentable: [4, 2, 7].indexOf(page.values.halign) >= 0
            function indexOfValue(value) {
                for (let i = 0; i < page.horizontal.length; ++i) if (page.horizontal[i].value === value) return i
                return 0
            }
            function setDegrees(angle) {
                const clamped = Math.max(-90, Math.min(90, Math.round(angle)))
                tab.dialog.set("rotation", clamped >= 0 ? clamped : 90 - clamped)
            }

            Tk.SectionHeader { title: qsTr("Text alignment") }
            Tk.Grid {
                columns: "1fr 1fr"
                gap: Tk.Theme.space.sm
                columnGap: Tk.Theme.space.md
                Tk.PropertyRow {
                    label: qsTr("Horizontal")
                    Tk.ComboBox {
                        objectName: "alignHorizontal"
                        model: page.horizontal.map(function(e) { return e.text })
                        currentIndex: tab.dialog.isMixed("halign") ? -1 : page.indexOfValue(page.values.halign)
                        onActivated: function(index) { tab.dialog.set("halign", page.horizontal[index].value) }
                    }
                }
                Tk.PropertyRow {
                    label: qsTr("Indent")
                    Tk.NumberField {
                        objectName: "alignIndent"
                        from: 0
                        to: 250
                        enabled: page.indentable
                        mixed: tab.dialog.isMixed("indent")
                        value: page.values.indent
                        onValueModified: function(v) { tab.dialog.set("indent", Math.round(v)) }
                    }
                }
                Tk.PropertyRow {
                    label: qsTr("Vertical")
                    Tk.ComboBox {
                        objectName: "alignVertical"
                        model: page.vertical
                        currentIndex: tab.dialog.isMixed("valign") ? -1 : page.values.valign
                        onActivated: function(index) { tab.dialog.set("valign", index) }
                    }
                }
                Tk.PropertyRow {
                    label: qsTr("Text direction")
                    Tk.ComboBox {
                        objectName: "alignDirection"
                        model: [qsTr("Context"), qsTr("Left-to-Right"), qsTr("Right-to-Left")]
                        currentIndex: tab.dialog.isMixed("direction") ? -1 : page.values.direction
                        onActivated: function(index) { tab.dialog.set("direction", index) }
                    }
                }
            }
            Tk.SectionHeader { title: qsTr("Text control") }
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.md
                wrap: Tk.Flex.Wrap
                Tk.CheckBox {
                    objectName: "alignWrap"
                    tristate: tab.dialog.isMixed("wrap")
                    text: qsTr("Wrap text")
                    checkState: tab.dialog.checkState("wrap")
                    onToggled: tab.dialog.set("wrap", checkState === Qt.Checked)
                }
                Tk.CheckBox {
                    objectName: "alignShrink"
                    tristate: tab.dialog.isMixed("shrink")
                    text: qsTr("Shrink to fit")
                    checkState: tab.dialog.checkState("shrink")
                    onToggled: tab.dialog.set("shrink", checkState === Qt.Checked)
                }
                Tk.CheckBox {
                    objectName: "alignMerge"
                    enabled: page.values.canMerge === true || page.values.merge === true
                    tristate: tab.dialog.isMixed("merge")
                    text: qsTr("Merge cells")
                    checkState: tab.dialog.checkState("merge")
                    onToggled: tab.dialog.set("merge", checkState === Qt.Checked)
                }
            }
            Tk.SectionHeader { title: qsTr("Orientation") }
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.lg
                align: Tk.Flex.Center
                Tk.Knob {
                    objectName: "alignDial"
                    from: -90
                    to: 90
                    decimals: 0
                    unit: "°"
                    stepSize: 1
                    silent: true
                    showValue: false
                    numericEntry: false
                    enabled: !page.stacked
                    value: page.degrees
                    tooltip: qsTr("Text angle")
                    onGestureCommitted: function(value) { page.setDegrees(value) }
                }
                Tk.PropertyRow {
                    label: qsTr("Degrees")
                    Tk.NumberField {
                        objectName: "alignDegrees"
                        from: -90
                        to: 90
                        enabled: !page.stacked
                        mixed: tab.dialog.isMixed("rotation")
                        value: page.degrees
                        suffix: "°"
                        onValueModified: function(v) { page.setDegrees(v) }
                    }
                }
                Tk.CheckBox {
                    objectName: "alignStacked"
                    text: qsTr("Vertical text")
                    checked: page.stacked
                    onToggled: tab.dialog.set("rotation", checked ? 255 : 0)
                }
            }
        }
    }
}
