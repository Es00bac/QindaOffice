// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc
Tk.Dialog {
    id: dialog
    required property CalcHost host
    property var entries: []
    property string problem: ""
    property bool reopen: false
    objectName: "templateGalleryDialog"
    title: qsTr("New from Template")
    primaryText: qsTr("Create")
    primaryEnabled: choice.currentIndex >= 0
    function load() {
        entries = host.templates.entries()
        choice.currentIndex = entries.length ? 0 : -1
        problem = ""
    }
    onClosed: if (reopen) { reopen = false; open() }
    onAccepted: {
        problem = host.templates.open(choice.currentValue)
        if (problem.length) reopen = true
    }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Label { text: qsTr("Create an independent workbook in a new window."); wrapMode: Text.Wrap }
        Tk.ComboBox {
            id: choice
            objectName: "templateChoice"
            model: dialog.entries
            textRole: "name"
            valueRole: "url"
            enabled: dialog.entries.length > 0
        }
        Tk.Label {
            objectName: "templateSourcePath"
            text: choice.currentIndex >= 0 ? dialog.entries[choice.currentIndex].path : qsTr("No saved templates are available yet.")
            textFormat: Text.PlainText
            wrapMode: Text.WrapAnywhere
            muted: true
        }
        Tk.Label {
            text: qsTr("Save a template in the default template folder to list it here, or browse for a local template, workbook or text starter.")
            wrapMode: Text.Wrap
        }
        Tk.Button {
            objectName: "templateBrowse"
            text: qsTr("Browse…")
            iconName: "folder-open"
            onClicked: {
                dialog.close()
                dialog.host.actions.trigger("calcBrowseTemplateAction")
            }
        }
        Tk.Notice { objectName: "templateGalleryProblem"; visible: dialog.problem.length > 0; text: dialog.problem; variant: "danger" }
    }
}
