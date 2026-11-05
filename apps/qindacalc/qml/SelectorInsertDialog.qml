// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

Tk.Dialog {
    id: dialog
    required property CalcHost host
    property var source: ({})
    property var fields: []
    property string error: ""
    property bool reopen: false
    objectName: "selectorInsertDialog"
    title: source.timeline === true ? qsTr("Insert Timeline") : qsTr("Insert Slicer")
    dialogWidth: Tk.Theme.size.dialogWidth
    primaryText: qsTr("Insert")
    primaryEnabled: fields.some(function(field) { return field.checked }) && !(source.problem || "").length
    function load(timeline) {
        source = host.selectorTools.insertState(timeline)
        fields = (source.fields || []).map(function(field) { return { name: field.name, checked: false } })
        error = source.problem || ""
        search.text = ""
    }
    onAccepted: {
        error = host.selectorTools.insert(source, fields.filter(function(field) { return field.checked }).map(function(field) { return field.name }))
        reopen = error.length > 0
    }
    onClosed: if (reopen) { reopen = false; open() }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { objectName: "selectorInsertError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.Caption { text: dialog.source.source || ""; wrapMode: Text.WordWrap }
        Tk.SearchField { id: search; objectName: "selectorInsertSearch"; placeholderText: qsTr("Search fields") }
        Tk.Scroll {
            implicitHeight: Math.min(Tk.Theme.size.row * 8, choices.implicitHeight)
            Tk.Flex {
                id: choices
                direction: Tk.Flex.Column
                Repeater {
                    model: dialog.fields
                    Tk.CheckBox {
                        required property var modelData
                        required property int index
                        objectName: "selectorInsertField_" + index
                        text: modelData.name
                        checked: modelData.checked
                        visible: search.text.length === 0 || modelData.name.toLowerCase().indexOf(search.text.toLowerCase()) >= 0
                        onToggled: {
                            const next = dialog.fields.slice()
                            next[index] = Object.assign({}, next[index], { checked: checked })
                            dialog.fields = next
                        }
                    }
                }
            }
        }
    }
}
