// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc
Tk.Dialog {
    id: dialog
    required property CalcHost host
    property var draft: ({})
    property string error: ""
    objectName: "workbookPropertiesDialog"
    title: qsTr("Workbook Properties")
    primaryText: qsTr("Apply")
    secondaryText: qsTr("Cancel")
    property bool reopen: false
    onClosed: if (reopen) { reopen = false; open() }
    function load() { draft = host.workbookTools.properties(); error = "" }
    onAccepted: {
        error = host.workbookTools.applyProperties(draft)
        if (error.length > 0) reopen = true
    }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Repeater {
            model: [{ key: "title", label: qsTr("Title") }, { key: "subject", label: qsTr("Subject") },
                    { key: "creator", label: qsTr("Author") }, { key: "keywords", label: qsTr("Keywords") },
                    { key: "category", label: qsTr("Category") }]
            Tk.PropertyRow {
                required property var modelData
                id: row
                label: modelData.label
                Tk.TextField {
                    objectName: "workbookProperty_" + row.modelData.key
                    text: dialog.draft[row.modelData.key] || ""
                    onTextEdited: dialog.draft[row.modelData.key] = text
                }
            }
        }
        Tk.Label { text: qsTr("Description") }
        Tk.TextArea {
            objectName: "workbookProperty_description"
            text: dialog.draft.description || ""
            onTextChanged: if (activeFocus) dialog.draft.description = text
            implicitHeight: Tk.Theme.font.body * 7
            wrapMode: TextEdit.Wrap
        }
        Tk.Label {
            objectName: "workbookProperty_created"
            visible: (dialog.draft.created || "").length > 0
            text: qsTr("Created: %1").arg(dialog.draft.created || "")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }
        Tk.Label {
            objectName: "workbookProperty_modified"
            visible: (dialog.draft.modified || "").length > 0
            text: qsTr("Modified: %1").arg(dialog.draft.modified || "")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }
        Tk.Label {
            objectName: "workbookProperty_path"
            visible: (dialog.draft.path || "").length > 0
            text: qsTr("Location: %1").arg(dialog.draft.path || "")
            textFormat: Text.PlainText
            wrapMode: Text.WrapAnywhere
        }
        Tk.Notice { objectName: "workbookProperty_error"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
    }
}
