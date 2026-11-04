// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Format Cells ▸ Fill (M107, D-124): the background colour (the theme
// colours with their tints, the standard colours, No Color, More Colors…),
// Fill Effects… (two-colour gradients), the pattern colour and the pattern
// style (Excel's eighteen), with a sample drawn by the grid's own painter. A
// pattern is drawn in the pattern colour over the background; a solid fill is
// the background colour; a gradient replaces both.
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
            readonly property bool gradient: page.values.gradient !== undefined && page.values.gradient !== null
                                             && page.values.gradient.stops !== undefined
            readonly property var patterns: tab.dialog.cells.patternNames()

            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.lg
                Tk.Flex {
                    direction: Tk.Flex.Column
                    gap: Tk.Theme.space.sm
                    Tk.PropertyRow {
                        label: qsTr("Background Color")
                        FormatColorButton {
                            objectName: "fillColor"
                            host: tab.dialog.host
                            allowNone: true
                            value: tab.dialog.isMixed("fill") ? ({}) : (page.values.fill || ({}))
                            onPicked: function(color) { tab.dialog.set("fill", color) }
                        }
                    }
                    Tk.Button {
                        objectName: "fillEffects"
                        text: qsTr("Fill Effects…")
                        onClicked: effects.open()
                    }
                    Tk.PropertyRow {
                        label: qsTr("Pattern Color")
                        FormatColorButton {
                            objectName: "fillPatternColor"
                            host: tab.dialog.host
                            allowAutomatic: true
                            allowNone: false
                            value: tab.dialog.isMixed("patternColor") ? ({}) : (page.values.patternColor && page.values.patternColor.color
                                    ? page.values.patternColor : ({ "kind": "auto", "color": "#000000" }))
                            onPicked: function(color) { tab.dialog.set("patternColor", color.kind === "auto" ? ({}) : color) }
                        }
                    }
                    Tk.PropertyRow {
                        label: qsTr("Pattern Style")
                        Tk.ComboBox {
                            objectName: "fillPattern"
                            model: page.patterns
                            currentIndex: tab.dialog.isMixed("pattern") ? -1 : Math.max(0, page.values.pattern - 1)
                            onActivated: function(index) { tab.dialog.set("pattern", index + 1) }
                        }
                    }
                }
                Tk.Flex {
                    direction: Tk.Flex.Column
                    gap: Tk.Theme.space.xs
                    Tk.SectionHeader { title: qsTr("Sample") }
                    FormatPreviewItem {
                        objectName: "fillSample"
                        implicitWidth: 180
                        implicitHeight: 96
                        fields: page.values
                        text: ""
                    }
                }
            }
            FillEffectsDialog {
                id: effects
                host: tab.dialog.host
                hostItem: tab.dialog.hostItem
                onChosen: function(gradient) { tab.dialog.set("gradient", gradient) }
            }
        }
    }
}
