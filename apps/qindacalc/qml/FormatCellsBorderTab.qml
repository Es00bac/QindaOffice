// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Format Cells ▸ Border (M107, D-124): the presets None, Outline and Inside,
// the diagram — click a side, an inside line or a diagonal, or use the
// buttons — Excel's line styles (None and thirteen) and the line colour (the
// theme colours, Automatic, More Colors…). The diagram draws the real line
// styles with the grid's own painter. An edge is set with the line style and
// colour chosen, or cleared when it already has exactly that line. Untouched
// edges of a mixed selection stay as they are.
Loader {
    id: tab

    required property var dialog

    active: tab.dialog.visible
    sourceComponent: Component {
        Tk.Flex {
            id: page
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.lg
            readonly property var values: tab.dialog.values
            readonly property var lineNames: tab.dialog.cells.lineStyleNames()
            readonly property bool inside: tab.dialog.base.insideVAvailable === true || tab.dialog.base.insideHAvailable === true
            // The line the next click draws: a style (1 … 13) and a colour.
            property int lineStyle: 1
            property var lineColor: ({ "kind": "auto", "color": "#000000", "slot": -1, "tint": 0, "index": -1 })

            function edgeOf(key) { return page.values.borders[key] || { "style": 0 } }
            function sameLine(edge) {
                return edge.style === page.lineStyle
                    && (edge.color && edge.color.color ? edge.color.color : "#000000") === (page.lineColor.kind === "auto" ? "#000000" : page.lineColor.color)
            }
            function toggle(key) {
                const edge = page.edgeOf(key)
                if (page.sameLine(edge)) tab.dialog.setEdge(key, 0, ({}))
                else tab.dialog.setEdge(key, page.lineStyle, page.lineColor.kind === "auto" ? ({}) : page.lineColor)
            }
            function setAll(keys, on) {
                for (const key of keys) {
                    if (on) tab.dialog.setEdge(key, page.lineStyle, page.lineColor.kind === "auto" ? ({}) : page.lineColor)
                    else tab.dialog.setEdge(key, 0, ({}))
                }
            }
            readonly property var outline: ["left", "right", "top", "bottom"]
            readonly property var insideLines: ["insideV", "insideH"]

            Tk.Flex {
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.sm
                Tk.SectionHeader { title: qsTr("Presets") }
                Tk.Flex {
                    direction: Tk.Flex.Row
                    gap: Tk.Theme.space.sm
                    Tk.Button {
                        objectName: "borderPresetNone"
                        text: qsTr("None")
                        onClicked: page.setAll(page.outline.concat(page.insideLines, ["diagUp", "diagDown"]), false)
                    }
                    Tk.Button {
                        objectName: "borderPresetOutline"
                        text: qsTr("Outline")
                        onClicked: page.setAll(page.outline, true)
                    }
                    Tk.Button {
                        objectName: "borderPresetInside"
                        text: qsTr("Inside")
                        enabled: page.inside
                        onClicked: page.setAll(page.insideLines.filter(function(key) {
                            return key === "insideV" ? tab.dialog.base.insideVAvailable === true : tab.dialog.base.insideHAvailable === true
                        }), true)
                    }
                }
                Tk.SectionHeader { title: qsTr("Border") }
                FormatPreviewItem {
                    objectName: "borderDiagram"
                    implicitWidth: 240
                    implicitHeight: 150
                    mode: "borders"
                    insideLines: page.inside
                    guideColor: Tk.Theme.color.textMuted
                    fields: page.values
                    onEdgeClicked: function(edge) { page.toggle(edge) }
                }
                Tk.Grid {
                    columns: "auto auto auto auto"
                    gap: Tk.Theme.space.xs
                    Repeater {
                        model: [{ "key": "top", "text": qsTr("Top") }, { "key": "bottom", "text": qsTr("Bottom") },
                                { "key": "left", "text": qsTr("Left") }, { "key": "right", "text": qsTr("Right") },
                                { "key": "insideH", "text": qsTr("Inside H") }, { "key": "insideV", "text": qsTr("Inside V") },
                                { "key": "diagDown", "text": qsTr("Diag ↘") }, { "key": "diagUp", "text": qsTr("Diag ↗") }]
                        Tk.Button {
                            required property var modelData
                            objectName: "borderEdge_" + modelData.key
                            small: true
                            text: modelData.text
                            variant: page.edgeOf(modelData.key).style > 0 ? "accent" : "default"
                            enabled: modelData.key === "insideH" ? tab.dialog.base.insideHAvailable === true
                                   : modelData.key === "insideV" ? tab.dialog.base.insideVAvailable === true : true
                            onClicked: page.toggle(modelData.key)
                        }
                    }
                }
            }
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.sm
                Tk.SectionHeader { title: qsTr("Line") }
                Tk.PropertyRow {
                    label: qsTr("Style")
                    Tk.ComboBox {
                        objectName: "borderLineStyle"
                        model: page.lineNames.slice(1)
                        currentIndex: page.lineStyle - 1
                        onActivated: function(index) { page.lineStyle = index + 1 }
                    }
                }
                Tk.PropertyRow {
                    label: qsTr("Color")
                    FormatColorButton {
                        objectName: "borderLineColor"
                        host: tab.dialog.host
                        allowAutomatic: true
                        allowNone: false
                        value: page.lineColor
                        onPicked: function(color) { page.lineColor = color.kind === undefined ? page.lineColor : color }
                    }
                }
                Tk.Caption { text: qsTr("Click the diagram or the buttons to draw or remove a line.") }
            }
        }
    }
}
