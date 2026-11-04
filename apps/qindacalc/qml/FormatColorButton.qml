// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs as Dialogs
import QindaTK as Tk
import QindaOffice.Calc

// Excel's colour picker for a cell format (M107, D-124): the workbook's theme
// colours with their tints (ten columns by six rows), the ten standard colours,
// Automatic and No Color where the property has them, and More Colors…. A
// choice is a colour map the Format Cells controller understands ({kind: "theme"
// | "rgb" | "auto", color, slot, tint}); a theme colour keeps its slot and tint
// and follows the workbook's theme. Two palette entries of one RGB (an accent
// that is also a standard colour) answer the first, the theme's.
Tk.ColorButton {
    id: button

    required property CalcHost host
    property var value: ({})
    property bool allowAutomatic: false
    property bool allowNone: true
    // [{name, color, kind, slot, tint}]: the theme colours, then the standard ones.
    readonly property var entries: button.host.formatCells.paletteColors()

    signal picked(var color)

    small: true
    columns: 10
    colors: button.entries.map(function(entry) { return { "name": entry.name, "color": entry.color } })
    automaticEntry: button.allowAutomatic
    noColorEntry: button.allowNone
    onColorSelected: function(c) {
        const hex = c.toString().toLowerCase()
        for (let i = 0; i < button.entries.length; ++i) {
            if (String(button.entries[i].color).toLowerCase() === hex) {
                button.picked(button.entries[i])
                return
            }
        }
        button.picked(button.host.formatCells.color(hex))
    }
    onAutomaticSelected: button.picked({ "kind": "auto", "color": "#000000", "slot": -1, "tint": 0, "index": -1 })
    onNoColorSelected: button.picked({})
    onCustomRequested: custom.open()

    // AGENT-NOTE: Tk.ColorButton assigns `color` and `colorMode` itself when a swatch is
    // picked, which would end a plain binding; the swatch follows `value` through Bindings.
    Binding {
        target: button
        property: "color"
        value: button.value && button.value.color ? button.value.color : Tk.Theme.color.surface
    }
    Binding {
        target: button
        property: "colorMode"
        value: button.value && button.value.kind === "auto" ? "automatic"
             : (!button.value || !button.value.color) ? "none" : "color"
    }

    Dialogs.ColorDialog {
        id: custom
        title: qsTr("More Colors")
        onAccepted: button.picked(button.host.formatCells.color(selectedColor.toString()))
    }
}
