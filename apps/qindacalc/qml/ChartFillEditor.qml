// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// The Format pane's Fill and Border rows (M105, D-122): Automatic, None or a
// Solid colour, and the border's width. `form` is CalcCharts::formatState's
// map (fillMode, fillColor, lineMode, lineColor, lineWidth); a change goes
// out as the keys that changed.
Tk.Flex {
    id: root

    property var form: ({})
    property bool withLine: true
    property string fillLabel: qsTr("Fill")
    signal edited(var change)

    readonly property var modes: ["auto", "none", "solid"]

    direction: Tk.Flex.Column
    gap: Tk.Theme.space.xs

    Tk.PropertyRow {
        label: root.fillLabel
        visible: root.form.fillMode !== undefined
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            align: Tk.Flex.Center
            Tk.Segmented {
                objectName: "chartFillMode"
                model: [qsTr("Automatic"), qsTr("None"), qsTr("Solid")]
                currentIndex: root.modes.indexOf(root.form.fillMode)
                onActivated: function(i) { root.edited({ fillMode: root.modes[i] }) }
            }
            Tk.ColorButton {
                objectName: "chartFillColor"
                visible: root.form.fillMode === "solid"
                color: root.form.fillColor || "#4472c4"
                onColorSelected: function(c) { root.edited({ fillMode: "solid", fillColor: c.toString() }) }
            }
        }
    }
    Tk.PropertyRow {
        label: qsTr("Border")
        visible: root.withLine && root.form.lineMode !== undefined
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            align: Tk.Flex.Center
            Tk.Segmented {
                objectName: "chartLineMode"
                model: [qsTr("Automatic"), qsTr("None"), qsTr("Solid")]
                currentIndex: root.modes.indexOf(root.form.lineMode)
                onActivated: function(i) { root.edited({ lineMode: root.modes[i] }) }
            }
            Tk.ColorButton {
                objectName: "chartLineColor"
                visible: root.form.lineMode === "solid"
                color: root.form.lineColor || "#808080"
                onColorSelected: function(c) { root.edited({ lineMode: "solid", lineColor: c.toString() }) }
            }
        }
    }
    Tk.PropertyRow {
        label: qsTr("Width")
        visible: root.withLine && root.form.lineMode === "solid"
        Tk.NumberField {
            objectName: "chartLineWidth"
            from: 0.25; to: 20; stepSize: 0.25; decimals: 2; suffix: " pt"
            value: root.form.lineWidth || 0.75
            onValueModified: function(v) { root.edited({ lineWidth: v }) }
        }
    }
}
