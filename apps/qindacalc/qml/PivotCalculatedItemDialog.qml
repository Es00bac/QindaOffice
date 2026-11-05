// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

Tk.Dialog {
    id: dialog
    required property CalcHost host
    property var fields: []
    property var selection: ({ count: 0, field: -1, item: -1, formula: "" })
    readonly property var chosenField: field.currentIndex >= 0 && field.currentIndex < fields.length ? fields[field.currentIndex] : null
    readonly property var members: chosenField ? chosenField.items : []
    readonly property var calculated: members.filter(function(item) { return item.calculated })
    readonly property var chosenItem: existing.currentIndex > 0 && existing.currentIndex <= calculated.length ? calculated[existing.currentIndex - 1] : null
    property string error: ""
    property bool reopen: false
    objectName: "pivotCalculatedItemDialog"
    title: qsTr("Calculated Item")
    dialogWidth: Tk.Theme.size.dialogWidth
    primaryText: scoped.checked ? qsTr("Apply Formula") : chosenItem ? qsTr("Modify") : qsTr("Add")
    primaryEnabled: chosenField !== null && formula.text.trim().length > 0 && formula.text.trim() !== "="
                    && (scoped.checked || name.text.trim().length > 0)

    function formulaText(text) { return text.length === 0 ? "=" : text[0] === "=" ? text : "=" + text }
    function chooseItem() {
        name.text = chosenItem ? chosenItem.name : ""
        formula.text = formulaText(chosenItem ? chosenItem.formula : "")
    }
    function load() {
        fields = host.pivotItemFields()
        selection = host.pivotItemSelection()
        error = ""
        scoped.checked = false
        let selectedField = 0
        for (let i = 0; i < fields.length; ++i) if (fields[i].index === selection.field) selectedField = i
        field.currentIndex = fields.length > 0 ? selectedField : -1
        existing.currentIndex = 0
        for (let i = 0; i < calculated.length; ++i) if (calculated[i].index === selection.item) existing.currentIndex = i + 1
        member.currentIndex = members.length > 0 ? 0 : -1
        chooseItem()
    }
    onAccepted: {
        error = scoped.checked ? host.applyPivotItemCellFormula(formula.text)
                               : host.applyPivotCalculatedItem(chosenField.index, chosenItem ? chosenItem.index : -1, name.text, formula.text)
        reopen = error.length > 0
    }
    onClosed: if (reopen) { reopen = false; open() }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { objectName: "pivotItemError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.Caption {
            visible: dialog.fields.length === 0
            text: qsTr("Place an ungrouped source field on Rows or Columns first.")
            wrapMode: Text.WordWrap
        }
        Tk.PropertyRow {
            label: qsTr("Field")
            Tk.ComboBox {
                id: field
                objectName: "pivotItemField"
                model: dialog.fields.map(function(entry) { return entry.name })
                enabled: !scoped.checked
                onActivated: { existing.currentIndex = 0; member.currentIndex = 0; dialog.chooseItem() }
            }
        }
        Tk.PropertyRow {
            label: qsTr("Calculated item")
            Tk.ComboBox {
                id: existing
                objectName: "pivotItemExisting"
                model: [qsTr("New item")].concat(dialog.calculated.map(function(entry) { return entry.name }))
                enabled: !scoped.checked
                onActivated: dialog.chooseItem()
            }
        }
        Tk.PropertyRow { label: qsTr("Name"); Tk.TextField { id: name; objectName: "pivotItemName"; enabled: !scoped.checked } }
        Tk.CheckBox {
            id: scoped
            objectName: "pivotItemCellScope"
            text: qsTr("Apply to selected value cells")
            enabled: dialog.selection.count > 0
            onCheckedChanged: {
                if (checked) formula.text = dialog.formulaText(dialog.selection.formula)
                else dialog.chooseItem()
            }
        }
        Tk.PropertyRow { label: qsTr("Formula"); Tk.TextField { id: formula; objectName: "pivotItemFormula"; mono: true } }
        Tk.PropertyRow {
            label: qsTr("Items")
            Tk.ComboBox { id: member; objectName: "pivotItemMembers"; model: dialog.members.map(function(entry) { return entry.name }) }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            wrap: Tk.Flex.Wrap
            gap: Tk.Theme.space.sm
            Tk.Button {
                objectName: "pivotItemInsert"
                text: qsTr("Insert Item")
                enabled: member.currentIndex >= 0 && member.currentIndex < dialog.members.length
                onClicked: {
                    const reference = dialog.members[member.currentIndex].reference
                    const at = formula.cursorPosition
                    formula.insert(at, reference)
                    formula.cursorPosition = at + reference.length
                    formula.forceActiveFocus()
                }
            }
            Tk.Button {
                objectName: "pivotItemDelete"
                text: scoped.checked ? qsTr("Remove Cell Override") : qsTr("Delete Item")
                enabled: scoped.checked || dialog.chosenItem !== null
                onClicked: {
                    dialog.error = scoped.checked ? dialog.host.applyPivotItemCellFormula("")
                        : dialog.host.deletePivotCalculatedItem(dialog.chosenField.index, dialog.chosenItem.index)
                    if (dialog.error.length === 0) {
                        if (scoped.checked) {
                            dialog.selection = dialog.host.pivotItemSelection()
                            formula.text = dialog.formulaText(dialog.selection.formula)
                            if (dialog.selection.count === 0) scoped.checked = false
                        } else dialog.load()
                    }
                }
            }
        }
        Tk.Caption { text: qsTr("Item formulas apply to every connected PivotTable."); wrapMode: Text.WordWrap }
    }
}
