// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Formulas ▸ Calculation Options ▸ Formula Options (M104, D-121): Excel's
// File ▸ Options ▸ Formulas for this workbook — Workbook Calculation
// (Automatic, Automatic except for data tables, Manual) with Recalculate
// workbook before saving, Enable iterative calculation with its Maximum
// Iterations and Maximum Change, and Set precision as displayed (which rounds
// the numbers to what their formats show, permanently), and the Error Checking
// Rules with Enable background error checking and Reset Ignored Errors. One
// undo step for the calculation settings; the rules are the window's.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var calc: ({})
    property var rules: []
    property int ignored: 0
    property bool resetIgnored: false
    property string error: ""

    property bool reopen: false
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    objectName: "formulaOptionsDialog"
    title: qsTr("Formula Options")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.5
    primaryText: qsTr("OK")

    function load() {
        dialog.calc = dialog.host.formulas.calcOptionsState()
        mode.currentIndex = dialog.calc.mode
        onSave.checked = dialog.calc.calcOnSave
        iterate.checked = dialog.calc.iterate
        count.value = dialog.calc.iterateCount
        delta.value = dialog.calc.iterateDelta
        precision.checked = dialog.calc.precisionAsDisplayed
        const errors = dialog.host.formulas.errorOptionsState()
        background.checked = errors.background
        dialog.rules = errors.rules
        dialog.ignored = errors.ignored
        dialog.resetIgnored = false
        dialog.error = ""
    }
    onAccepted: {
        const problem = dialog.host.formulas.applyCalcOptions({
            mode: mode.currentIndex, calcOnSave: onSave.checked, iterate: iterate.checked, iterateCount: Math.round(count.value),
            iterateDelta: delta.value, precisionAsDisplayed: precision.checked
        })
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
            return
        }
        dialog.host.formulas.applyErrorOptions({ background: background.checked, rules: dialog.rules }, dialog.resetIgnored)
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { objectName: "formulaOptionsError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.SectionHeader { title: qsTr("Calculation options") }
        Tk.PropertyRow {
            labelWidth: Tk.Theme.size.labelWidth * 1.4
            label: qsTr("Workbook Calculation")
            Tk.ComboBox {
                id: mode
                objectName: "optionsCalcMode"
                model: [qsTr("Automatic"), qsTr("Automatic except for data tables"), qsTr("Manual")]
            }
        }
        Tk.CheckBox { id: onSave; objectName: "optionsCalcOnSave"; text: qsTr("Recalculate workbook before saving"); enabled: mode.currentIndex === 2 }
        Tk.CheckBox { id: iterate; objectName: "optionsIterate"; text: qsTr("Enable iterative calculation") }
        Tk.PropertyRow {
            label: qsTr("Maximum Iterations")
            Tk.NumberField { id: count; objectName: "optionsIterations"; from: 1; to: 32767; stepSize: 1; decimals: 0; enabled: iterate.checked
                             onValueModified: function(v) { count.value = v } }
        }
        Tk.PropertyRow {
            label: qsTr("Maximum Change")
            Tk.NumberField { id: delta; objectName: "optionsMaxChange"; from: 0; to: 1000000; stepSize: 0.001; decimals: 6; enabled: iterate.checked
                             onValueModified: function(v) { delta.value = v } }
        }
        Tk.CheckBox { id: precision; objectName: "optionsPrecision"; text: qsTr("Set precision as displayed") }
        Tk.Notice {
            objectName: "optionsPrecisionWarning"
            visible: precision.checked && !dialog.calc.precisionAsDisplayed
            variant: "warning"
            text: qsTr("Data will permanently lose accuracy: numbers are rounded to what their formats show.")
        }
        Tk.SectionHeader { title: qsTr("Error checking") }
        Tk.CheckBox { id: background; objectName: "optionsBackgroundCheck"; text: qsTr("Enable background error checking") }
        Repeater {
            model: dialog.rules
            Tk.CheckBox {
                required property var modelData
                objectName: "optionsRule_" + modelData.rule
                small: true
                text: modelData.name
                checked: modelData.on
                onToggled: {
                    const next = dialog.rules.slice()
                    next[modelData.rule] = Object.assign({}, modelData, { on: checked })
                    dialog.rules = next
                }
            }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.sm
            align: Tk.Flex.Center
            Tk.Button {
                objectName: "optionsResetIgnored"; small: true; text: qsTr("Reset Ignored Errors")
                available: dialog.ignored > 0
                variant: dialog.resetIgnored ? "accent" : "default"
                onClicked: dialog.resetIgnored = !dialog.resetIgnored
            }
            Tk.Caption { muted: true; text: dialog.resetIgnored ? qsTr("Ignored errors will be cleared.") : qsTr("%1 ignored.").arg(dialog.ignored) }
        }
    }
}
