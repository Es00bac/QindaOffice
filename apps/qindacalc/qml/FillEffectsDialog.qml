// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Fill Effects (M107, D-124): Excel's two-colour gradients — Horizontal,
// Vertical, Diagonal up, Diagonal down, From corner and From center, each in
// four variants — with a sample drawn by the grid's painter. OK hands the
// gradient back as the cell format's own (linear at an angle, or a path
// growing from a corner or the centre).
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property int shading: 0
    property int variant: 0
    property var color1: ({ "kind": "rgb", "color": "#ffffff", "slot": -1, "tint": 0, "index": -1 })
    property var color2: ({ "kind": "rgb", "color": "#4f81bd", "slot": -1, "tint": 0, "index": -1 })
    signal chosen(var gradient)

    readonly property var shadings: [qsTr("Horizontal"), qsTr("Vertical"), qsTr("Diagonal up"), qsTr("Diagonal down"),
                                     qsTr("From corner"), qsTr("From center")]
    // The gradient the choices make. Linear: degree is clockwise from left-to-right (90 runs
    // top to bottom); variants 3 and 4 mirror the colours through the middle. From corner: the
    // four corners; from center: the colour spreads out or in.
    readonly property var gradient: {
        const a = dialog.color1
        const b = dialog.color2
        const flipped = dialog.variant % 2 === 1
        const first = flipped ? b : a
        const second = flipped ? a : b
        const mirrored = dialog.variant >= 2 && dialog.shading < 4
        const stops = mirrored ? [{ "position": 0, "color": first }, { "position": 0.5, "color": second }, { "position": 1, "color": first }]
                               : [{ "position": 0, "color": first }, { "position": 1, "color": second }]
        if (dialog.shading < 4) {
            return { "path": false, "degree": [90, 0, 315, 45][dialog.shading], "left": 0, "right": 0, "top": 0, "bottom": 0, "stops": stops }
        }
        if (dialog.shading === 4) {
            const corner = [[0, 0], [1, 0], [0, 1], [1, 1]][dialog.variant]
            return { "path": true, "degree": 0, "left": corner[0], "right": corner[0], "top": corner[1], "bottom": corner[1],
                     "stops": [{ "position": 0, "color": a }, { "position": 1, "color": b }] }
        }
        return { "path": true, "degree": 0, "left": 0.5, "right": 0.5, "top": 0.5, "bottom": 0.5,
                 "stops": dialog.variant % 2 === 0 ? [{ "position": 0, "color": a }, { "position": 1, "color": b }]
                                                    : [{ "position": 0, "color": b }, { "position": 1, "color": a }] }
    }

    objectName: "fillEffectsDialog"
    title: qsTr("Fill Effects")
    dialogWidth: Tk.Theme.size.dialogWidth
    primaryText: qsTr("OK")
    onAccepted: dialog.chosen(dialog.gradient)

    Tk.Flex {
        direction: Tk.Flex.Row
        gap: Tk.Theme.space.lg
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.PropertyRow {
                label: qsTr("Color 1")
                FormatColorButton {
                    objectName: "gradientColor1"
                    host: dialog.host
                    allowNone: false
                    value: dialog.color1
                    onPicked: function(color) { dialog.color1 = color }
                }
            }
            Tk.PropertyRow {
                label: qsTr("Color 2")
                FormatColorButton {
                    objectName: "gradientColor2"
                    host: dialog.host
                    allowNone: false
                    value: dialog.color2
                    onPicked: function(color) { dialog.color2 = color }
                }
            }
            Tk.SectionHeader { title: qsTr("Shading styles") }
            Repeater {
                model: dialog.shadings
                Tk.RadioButton {
                    required property string modelData
                    required property int index
                    objectName: "gradientShading_" + index
                    text: modelData
                    checked: dialog.shading === index
                    onClicked: { dialog.shading = index; dialog.variant = 0 }
                }
            }
        }
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.SectionHeader { title: qsTr("Variants") }
            Tk.Grid {
                columns: "auto auto"
                gap: Tk.Theme.space.sm
                Repeater {
                    model: 4
                    Tk.Button {
                        required property int index
                        objectName: "gradientVariant_" + index
                        text: String(index + 1)
                        variant: dialog.variant === index ? "accent" : "default"
                        onClicked: dialog.variant = index
                    }
                }
            }
            Tk.SectionHeader { title: qsTr("Sample") }
            FormatPreviewItem {
                objectName: "gradientSample"
                implicitWidth: 160
                implicitHeight: 90
                fields: ({ "gradient": dialog.gradient })
                text: ""
            }
        }
    }
}
