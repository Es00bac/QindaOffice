// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Formulas ▸ Define Name — Excel's New Name and Edit Name (M104, D-121): the
// name (Excel's rules), its scope (the workbook, or one sheet; fixed when
// editing), a comment and what it refers to — a reference chosen on the sheet,
// a value, a formula or a LAMBDA. OK is one undo step; Excel's message
// reopens the dialog.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var scopes: []
    property string oldName: ""
    property int oldScope: -2          // -2: a new name
    property string error: ""
    readonly property bool editing: dialog.oldScope !== -2

    // A refusal shows its reason in the dialog again, once the closing
    // transition has run (open() during it would be lost).
    property bool reopen: false
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }
    signal pickRequested()
    signal saved()

    objectName: "nameEditDialog"
    title: dialog.editing ? qsTr("Edit Name") : qsTr("New Name")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.2
    primaryText: qsTr("OK")
    primaryEnabled: nameField.text.trim().length > 0 && refersField.text.trim().length > 0

    // `entry`: {name, scope, scopes, refersTo, comment} (CalcFormulas::newNameState, or a row of nameEntries).
    function load(entry, scopes, existing) {
        dialog.scopes = scopes
        dialog.oldName = existing ? entry.name : ""
        dialog.oldScope = existing ? entry.scope : -2
        nameField.text = entry.name || ""
        commentField.text = entry.comment || ""
        refersField.text = entry.refersTo || ""
        let index = 0
        for (let i = 0; i < scopes.length; ++i) if (scopes[i].index === entry.scope) index = i
        scopeBox.currentIndex = index
        dialog.error = ""
    }
    function pickDone(field, text) {
        if (text !== null) refersField.text = text.startsWith("=") ? text : "=" + text
    }
    onAccepted: {
        const entry = {
            name: nameField.text, scope: dialog.scopes.length > 0 ? dialog.scopes[scopeBox.currentIndex].index : -1,
            refersTo: refersField.text, comment: commentField.text
        }
        const problem = dialog.host.formulas.saveName(dialog.oldName, dialog.oldScope, entry)
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
            return
        }
        dialog.saved()
    }
    onOpened: nameField.forceActiveFocus(Qt.TabFocusReason)

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { objectName: "nameEditError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.PropertyRow {
            label: qsTr("Name")
            Tk.TextField { id: nameField; objectName: "nameEditName"; mono: true }
        }
        Tk.PropertyRow {
            label: qsTr("Scope")
            Tk.ComboBox {
                id: scopeBox
                objectName: "nameEditScope"
                enabled: !dialog.editing
                model: dialog.scopes.map(function(s) { return s.label })
            }
        }
        Tk.PropertyRow {
            label: qsTr("Comment")
            Tk.TextField { id: commentField; objectName: "nameEditComment" }
        }
        Tk.PropertyRow {
            label: qsTr("Refers to")
            ReferenceField {
                id: refersField
                fieldName: "nameEditRefersTo"
                onPickRequested: dialog.pickRequested()
            }
        }
    }
}
