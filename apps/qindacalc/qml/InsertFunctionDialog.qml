// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Formulas ▸ Insert Function (Shift+F3; M104, D-121): Excel's dialog — search
// for a function, or choose a category (Most Recently Used, All, Financial,
// Date & Time, Math & Trig, Statistical, Lookup & Reference, Database, Text,
// Logical, Information, Engineering, Compatibility, Web), select one in the
// list, read its syntax and its one-line description, and OK opens Function
// Arguments for it (`chosen`). A double click on a function does the same.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var categories: []
    property string category: ""
    property var functions: []
    property string selected: ""
    readonly property var current: {
        for (let i = 0; i < dialog.functions.length; ++i)
            if (dialog.functions[i].name === dialog.selected) return dialog.functions[i]
        return null
    }

    signal chosen(string name)

    objectName: "insertFunctionDialog"
    title: qsTr("Insert Function")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.4
    primaryText: qsTr("OK")
    primaryEnabled: dialog.current !== null

    function load() {
        dialog.categories = dialog.host.formulas.functionCategories()
        search.text = ""
        // Excel opens on Most Recently Used when there is one, else All.
        const recent = dialog.host.formulas.recentFunctions
        dialog.category = recent.length > 0 ? dialog.categories[0] : dialog.categories[1]
        categoryBox.currentIndex = Math.max(0, dialog.categories.indexOf(dialog.category))
        dialog.refresh()
    }
    // Formulas ▸ Function Library ▸ <category>: the dialog on that category's list.
    function showCategory(name) {
        search.text = ""
        dialog.categories = dialog.host.formulas.functionCategories()
        dialog.category = name
        categoryBox.currentIndex = Math.max(0, dialog.categories.indexOf(name))
        dialog.refresh()
    }
    function refresh() {
        dialog.functions = dialog.host.formulas.functionList(dialog.category, search.text)
        dialog.selected = dialog.functions.length > 0 ? dialog.functions[0].name : ""
    }
    onAccepted: if (dialog.selected.length > 0) dialog.chosen(dialog.selected)
    onOpened: search.forceActiveFocus(Qt.TabFocusReason)

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.PropertyRow {
            labelWidth: Tk.Theme.size.labelWidth * 1.5
            label: qsTr("Search for a function")
            Tk.SearchField {
                id: search
                objectName: "functionSearch"
                placeholderText: qsTr("Type what you want to do, then Enter")
                debounce: 120
                onSearched: dialog.refresh()
            }
        }
        Tk.PropertyRow {
            labelWidth: Tk.Theme.size.labelWidth * 1.5
            label: qsTr("Or select a category")
            Tk.ComboBox {
                id: categoryBox
                objectName: "functionCategory"
                model: dialog.categories
                onActivated: function(index) { search.text = ""; dialog.category = dialog.categories[index]; dialog.refresh() }
            }
        }
        Tk.SectionHeader { title: qsTr("Select a function"); count: String(dialog.functions.length) }
        Tk.Scroll {
            objectName: "functionList"
            implicitHeight: Tk.Theme.size.row * 8
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: 0
                Repeater {
                    model: dialog.functions
                    Tk.ListRow {
                        required property var modelData
                        objectName: "function_" + modelData.name
                        small: true
                        text: modelData.name
                        selected: dialog.selected === modelData.name
                        onClicked: dialog.selected = modelData.name
                        onDoubleClicked: { dialog.selected = modelData.name; dialog.accept() }
                    }
                }
                Tk.Caption {
                    visible: dialog.functions.length === 0
                    muted: true
                    text: qsTr("No function matches.")
                }
            }
        }
        Tk.Mono { objectName: "functionSyntax"; text: dialog.current !== null ? dialog.current.signature : ""; wrapMode: Text.Wrap; elide: Text.ElideNone }
        Tk.Notice {
            objectName: "functionDescription"
            visible: dialog.current !== null
            variant: "info"
            text: dialog.current !== null ? dialog.current.description : ""
        }
    }
}
