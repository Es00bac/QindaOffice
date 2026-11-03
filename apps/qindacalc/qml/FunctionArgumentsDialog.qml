// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Formulas ▸ Function Arguments (M104, D-121): one field for each argument of
// the function as its signature names them — more appear as the last one is
// filled, up to what the function takes — each with the value it has now,
// the function's result, and the formula OK enters in the cell. A call already
// in the formula opens with its arguments filled in. Each field has Excel's
// collapse button: the dialog hides while cells are chosen on the sheet
// (CalcFormulaDialogs.qml runs the pick and calls pickDone).
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var info: ({})
    property var values: []
    property var preview: ({ values: [], result: "", formula: "", error: "" })
    property string formula: ""
    property int start: -1
    property int end: -1
    readonly property int signatureCount: (dialog.info.args || []).length
    readonly property int filled: {
        let last = -1
        for (let i = 0; i < dialog.values.length; ++i) if (String(dialog.values[i]).trim().length > 0) last = i
        return last
    }
    // The fields: what the signature lists, then one more (a group more, for a repeating pair) once the last is used.
    readonly property int fieldCount: {
        const cap = Math.max(1, dialog.info.maxArgs || 1)
        const step = Math.max(1, dialog.info.repeatSize || 1)
        const wanted = dialog.filled >= dialog.signatureCount - 1 && (dialog.info.repeatSize || 0) > 0
                       ? dialog.filled + 1 + step : dialog.signatureCount
        return Math.min(cap, Math.max(dialog.signatureCount, wanted, dialog.filled + 1))
    }

    signal pickRequested(int index)

    objectName: "functionArgumentsDialog"
    title: qsTr("Function Arguments")
    subtitle: dialog.info.name ? dialog.info.name + "  —  " + dialog.info.category : ""
    dialogWidth: Tk.Theme.size.dialogWidth * 1.35
    primaryText: qsTr("OK")
    primaryEnabled: dialog.preview.error.length === 0

    // `state` is CalcFormulas::functionDialogState: the function, its arguments' texts
    // when a call is being edited, and where that call sits in `formula`.
    function load(state, formula) {
        dialog.info = state
        dialog.formula = formula
        dialog.start = state.start
        dialog.end = state.end
        dialog.values = (state.values || []).slice()
        dialog.refresh()
    }
    function setValue(index, text) {
        const next = dialog.values.slice()
        while (next.length <= index) next.push("")
        next[index] = text
        dialog.values = next
        dialog.refresh()
    }
    function pickDone(index, text) {
        if (text !== null) dialog.setValue(index, text)
    }
    function refresh() {
        dialog.preview = dialog.host.formulas.previewFunction(dialog.info.name, dialog.values, dialog.formula, dialog.start, dialog.end)
    }
    onAccepted: dialog.host.formulas.insertFunction(dialog.info.name, dialog.values, dialog.formula, dialog.start, dialog.end)

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Mono { objectName: "functionArgumentsSyntax"; text: dialog.info.signature || ""; wrapMode: Text.Wrap; elide: Text.ElideNone }
        Repeater {
            model: dialog.fieldCount
            Tk.PropertyRow {
                id: row
                required property int index
                readonly property bool optional: index < dialog.signatureCount ? (dialog.info.args[index].optional === true) : true
                labelWidth: Tk.Theme.size.labelWidth * 1.2
                label: dialog.host.formulas.functionArgumentName(dialog.info.name, index) + (optional ? "" : " *")
                Tk.Flex {
                    direction: Tk.Flex.Row
                    gap: Tk.Theme.space.xs
                    align: Tk.Flex.Center
                    ReferenceField {
                        fieldName: "functionArg_" + row.index
                        Tk.Flex.grow: 1
                        text: row.index < dialog.values.length ? String(dialog.values[row.index]) : ""
                        onEdited: function(text) { dialog.setValue(row.index, text) }
                        onPickRequested: dialog.pickRequested(row.index)
                    }
                    Tk.Mono {
                        objectName: "functionArgValue_" + row.index
                        muted: true
                        text: row.index < dialog.preview.values.length && dialog.preview.values[row.index].length > 0
                              ? "= " + dialog.preview.values[row.index] : ""
                        elide: Text.ElideRight
                        Tk.Flex.basis: Tk.Theme.size.labelWidth * 1.5
                        Tk.Flex.shrink: 1
                    }
                }
            }
        }
        Tk.Notice { objectName: "functionDescriptionNotice"; variant: "info"; text: dialog.info.description || "" }
        Tk.Notice { objectName: "functionArgumentsError"; visible: dialog.preview.error.length > 0; variant: "danger"; text: dialog.preview.error }
        Tk.KeyValue { objectName: "functionResult"; key: qsTr("Formula result ="); value: dialog.preview.result }
        Tk.KeyValue { objectName: "functionFormula"; key: qsTr("Formula"); value: dialog.preview.formula }
    }
}
