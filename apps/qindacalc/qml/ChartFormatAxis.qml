// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// The Format pane for an axis (M105, D-122), Excel's Axis Options: bounds and
// units (Automatic or a number), the logarithmic scale and its base, values in
// reverse order, where the axis crosses, tick marks, the label position and
// number format, and a value axis's display units.
Tk.Flex {
    id: page

    property var form: ({})
    signal edited(var change)
    readonly property bool value: form.axisKind === "value"
    readonly property var tickModes: ["none", "in", "out", "cross"]
    readonly property var tickTexts: [qsTr("None"), qsTr("Inside"), qsTr("Outside"), qsTr("Cross")]

    direction: Tk.Flex.Column
    gap: Tk.Theme.space.sm

    // One bound or unit: an Automatic box and a number.
    component Bound: Tk.PropertyRow {
        id: row
        property string key: ""
        property string objectPrefix: ""
        readonly property bool auto: page.form[key] === null || page.form[key] === undefined
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            align: Tk.Flex.Center
            Tk.NumberField {
                objectName: row.objectPrefix + "Value"
                enabled: !row.auto
                decimals: 4
                from: -1e15; to: 1e15
                value: row.auto ? 0 : page.form[row.key]
                onValueModified: function(v) { const c = {}; c[row.key] = v; page.edited(c) }
            }
            Tk.CheckBox {
                objectName: row.objectPrefix + "Auto"
                text: qsTr("Auto")
                checked: row.auto
                onToggled: { const c = {}; c[row.key] = checked ? null : (page.form[row.key] || 0); page.edited(c) }
            }
        }
    }

    Tk.CheckBox {
        objectName: "chartAxisVisible"
        text: qsTr("Show this axis")
        checked: page.form.visible !== false
        onToggled: page.edited({ visible: checked })
    }
    Tk.SectionHeader { visible: page.value; title: qsTr("Bounds") }
    Bound { visible: page.value; label: qsTr("Minimum"); key: "min"; objectPrefix: "chartAxisMin" }
    Bound { visible: page.value; label: qsTr("Maximum"); key: "max"; objectPrefix: "chartAxisMax" }
    Bound { visible: page.value; label: qsTr("Major unit"); key: "major"; objectPrefix: "chartAxisMajor" }
    Bound { visible: page.value; label: qsTr("Minor unit"); key: "minor"; objectPrefix: "chartAxisMinor" }
    Tk.SectionHeader { visible: page.form.modern !== true; title: qsTr("Scale") }
    Tk.Flex {
        visible: page.value && page.form.modern !== true
        direction: Tk.Flex.Row
        gap: Tk.Theme.space.xs
        align: Tk.Flex.Center
        Tk.CheckBox {
            objectName: "chartAxisLog"
            text: qsTr("Logarithmic scale")
            checked: page.form.logScale === true
            onToggled: page.edited({ logScale: checked })
        }
        Tk.NumberField {
            objectName: "chartAxisLogBase"
            visible: page.form.logScale === true
            from: 2; to: 1000; stepSize: 1; decimals: 0; prefix: qsTr("Base ")
            value: page.form.logBase || 10
            onValueModified: function(v) { page.edited({ logBase: v }) }
        }
    }
    Tk.CheckBox {
        visible: page.form.modern !== true
        objectName: "chartAxisReversed"
        text: page.value ? qsTr("Values in reverse order") : qsTr("Categories in reverse order")
        checked: page.form.reversed === true
        onToggled: page.edited({ reversed: checked })
    }
    Tk.PropertyRow {
        visible: page.form.modern !== true
        label: qsTr("Crosses")
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            align: Tk.Flex.Center
            Tk.ComboBox {
                objectName: "chartAxisCrosses"
                readonly property var values: ["autoZero", "at", "max"]
                model: [qsTr("Automatic"), qsTr("At position"), qsTr("Maximum")]
                currentIndex: Math.max(0, values.indexOf(page.form.crosses === "min" ? "autoZero" : page.form.crosses))
                onActivated: function(i) { page.edited({ crosses: values[i] }) }
            }
            Tk.NumberField {
                objectName: "chartAxisCrossesAt"
                visible: page.form.crosses === "at"
                decimals: 3; from: -1e15; to: 1e15
                value: page.form.crossesAt || 0
                onValueModified: function(v) { page.edited({ crosses: "at", crossesAt: v }) }
            }
        }
    }
    Tk.SectionHeader { visible: page.form.modern !== true; title: qsTr("Tick Marks") }
    Tk.PropertyRow {
        visible: page.form.modern !== true
        label: qsTr("Major type")
        Tk.ComboBox {
            objectName: "chartAxisMajorTick"
            model: page.tickTexts
            currentIndex: page.tickModes.indexOf(page.form.majorTick)
            onActivated: function(i) { page.edited({ majorTick: page.tickModes[i] }) }
        }
    }
    Tk.PropertyRow {
        visible: page.form.modern !== true
        label: qsTr("Minor type")
        Tk.ComboBox {
            objectName: "chartAxisMinorTick"
            model: page.tickTexts
            currentIndex: page.tickModes.indexOf(page.form.minorTick)
            onActivated: function(i) { page.edited({ minorTick: page.tickModes[i] }) }
        }
    }
    Tk.SectionHeader { visible: page.form.modern !== true; title: qsTr("Labels") }
    Tk.PropertyRow {
        visible: page.form.modern !== true
        label: qsTr("Position")
        Tk.ComboBox {
            objectName: "chartAxisTickLabels"
            readonly property var values: ["nextTo", "low", "high", "none"]
            model: [qsTr("Next to axis"), qsTr("Low"), qsTr("High"), qsTr("None")]
            currentIndex: values.indexOf(page.form.tickLabels)
            onActivated: function(i) { page.edited({ tickLabels: values[i] }) }
        }
    }
    Tk.PropertyRow {
        label: qsTr("Number format")
        Tk.TextField {
            objectName: "chartAxisNumberFormat"
            mono: true
            text: page.form.numberFormat || ""
            placeholderText: qsTr("General")
            onAccepted: page.edited({ numberFormat: text, sourceLinked: false })
        }
    }
    Tk.CheckBox {
        objectName: "chartAxisSourceLinked"
        text: qsTr("Linked to source")
        checked: page.form.sourceLinked === true
        onToggled: page.edited({ sourceLinked: checked })
    }
    Tk.PropertyRow {
        visible: page.value && page.form.modern !== true
        label: qsTr("Display units")
        Tk.ComboBox {
            objectName: "chartAxisDisplayUnit"
            readonly property var values: ["", "hundreds", "thousands", "tenThousands", "hundredThousands", "millions",
                                           "tenMillions", "hundredMillions", "billions", "trillions"]
            model: [qsTr("None"), qsTr("Hundreds"), qsTr("Thousands"), qsTr("Ten thousands"), qsTr("Hundred thousands"),
                    qsTr("Millions"), qsTr("Ten millions"), qsTr("Hundred millions"), qsTr("Billions"), qsTr("Trillions")]
            currentIndex: Math.max(0, values.indexOf(page.form.displayUnit || ""))
            onActivated: function(i) { page.edited({ displayUnit: values[i] }) }
        }
    }
    Tk.CheckBox {
        objectName: "chartAxisUnitLabel"
        visible: page.value && (page.form.displayUnit || "").length > 0
        text: qsTr("Show display units label on chart")
        checked: page.form.displayUnitLabel === true
        onToggled: page.edited({ displayUnitLabel: checked })
    }
}
