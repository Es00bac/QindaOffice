// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Formulas ▸ Name Manager (Ctrl+F3; M104, D-121): every name of the workbook
// and its tables — Name, Value, Refers To, Scope, Comment — with New…, Edit…
// and Delete (each its own undo step), Excel's Filter (names scoped to the
// worksheet or the workbook, with or without errors, defined names, table
// names) and the Refers-to box under the list, which changes the selected
// name's reference in place. Names that hold a LAMBDA are listed like the rest.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var entries: []
    property int selected: -1
    property int filter: 0
    property string note: ""
    readonly property var filters: [qsTr("All"), qsTr("Names Scoped to Worksheet"), qsTr("Names Scoped to Workbook"),
                                    qsTr("Names with Errors"), qsTr("Names without Errors"), qsTr("Defined Names"), qsTr("Table Names")]
    readonly property var shown: dialog.entries.filter(function(e) {
        switch (dialog.filter) {
        case 1: return !e.isTable && e.scope >= 0
        case 2: return !e.isTable && e.scope < 0
        case 3: return e.hasError
        case 4: return !e.hasError
        case 5: return !e.isTable
        case 6: return e.isTable
        default: return true
        }
    })
    readonly property var current: dialog.selected >= 0 && dialog.selected < dialog.shown.length ? dialog.shown[dialog.selected] : null

    signal newRequested()
    signal editRequested(var entry)
    signal pickRequested()

    objectName: "nameManagerDialog"
    title: qsTr("Name Manager")
    dialogWidth: Tk.Theme.size.dialogWidth * 2.1
    primaryText: qsTr("Close")
    secondaryText: ""

    function load() {
        dialog.entries = dialog.host.formulas.nameEntries()
        dialog.selected = dialog.shown.length > 0 ? Math.min(Math.max(0, dialog.selected), dialog.shown.length - 1) : -1
        refersField.text = dialog.current !== null ? dialog.current.refersTo : ""
        dialog.note = ""
    }
    function pickDone(field, text) {
        if (text !== null) refersField.text = text.startsWith("=") ? text : "=" + text
    }
    onSelectedChanged: refersField.text = dialog.current !== null ? dialog.current.refersTo : ""

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            wrap: Tk.Flex.Wrap
            align: Tk.Flex.Center
            Tk.Button { objectName: "nameNew"; small: true; iconName: "plus"; text: qsTr("New…"); onClicked: dialog.newRequested() }
            Tk.Button {
                objectName: "nameEdit"; small: true; iconName: "pencil"; text: qsTr("Edit…")
                available: dialog.current !== null && !dialog.current.isTable
                onClicked: dialog.editRequested(dialog.current)
            }
            Tk.Button {
                objectName: "nameDelete"; small: true; iconName: "trash-2"; text: qsTr("Delete")
                available: dialog.current !== null && !dialog.current.isTable
                onClicked: {
                    dialog.host.formulas.deleteNameEntry(dialog.current.name, dialog.current.scope)
                    dialog.load()
                }
            }
            Tk.Spacer { }
            Tk.Caption { text: qsTr("Filter") }
            Tk.ComboBox {
                objectName: "nameFilter"
                small: true
                model: dialog.filters
                currentIndex: dialog.filter
                onActivated: function(index) { dialog.filter = index; dialog.selected = dialog.shown.length > 0 ? 0 : -1 }
            }
        }
        Tk.DataTable {
            id: table
            objectName: "nameTable"
            implicitHeight: Tk.Theme.size.row * 9
            model: dialog.shown
            currentIndex: dialog.selected
            alternatingRows: true
            emptyText: qsTr("No names.")
            onActivated: function(index) { dialog.selected = index }
            columns: [
                Tk.TableColumn { key: "name"; title: qsTr("Name"); width: Tk.Theme.size.tableColumn * 1.2 },
                Tk.TableColumn { key: "value"; title: qsTr("Value"); width: Tk.Theme.size.tableColumn * 1.3; mono: true },
                Tk.TableColumn { key: "refersTo"; title: qsTr("Refers To"); flex: 1; mono: true },
                Tk.TableColumn { key: "scopeName"; title: qsTr("Scope"); width: Tk.Theme.size.tableColumn },
                Tk.TableColumn { key: "comment"; title: qsTr("Comment"); width: Tk.Theme.size.tableColumn * 1.2; muted: true }
            ]
        }
        Tk.Notice { objectName: "nameManagerNote"; visible: dialog.note.length > 0; variant: "danger"; text: dialog.note }
        Tk.PropertyRow {
            label: qsTr("Refers to")
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.xs
                align: Tk.Flex.Center
                ReferenceField {
                    id: refersField
                    fieldName: "nameRefersTo"
                    Tk.Flex.grow: 1
                    enabled: dialog.current !== null && !dialog.current.isTable
                    onPickRequested: dialog.pickRequested()
                }
                Tk.IconButton {
                    objectName: "nameRefersApply"
                    small: true
                    iconName: "check"
                    tooltip: qsTr("Commit the change")
                    enabled: dialog.current !== null && !dialog.current.isTable && refersField.text !== dialog.current.refersTo
                    onClicked: {
                        const entry = Object.assign({}, dialog.current, { refersTo: refersField.text })
                        const problem = dialog.host.formulas.saveName(dialog.current.name, dialog.current.scope, entry)
                        dialog.note = problem
                        dialog.load()
                    }
                }
            }
        }
    }
}
