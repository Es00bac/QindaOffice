// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Connection Properties (M108, D-125): the name and description, and when
// the connection refreshes by itself — when the file opens, and every N
// minutes while it is open. Both read the file again; the owner's setting
// here is their consent to that, and a workbook opened with the settings
// asks first (the notice bar). One undo step.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property int connection: 0
    property var info: ({})
    property string error: ""
    property bool reopen: false

    objectName: "connectionPropertiesDialog"
    title: qsTr("Connection Properties")
    subtitle: dialog.info.file || ""
    primaryText: qsTr("OK")
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    function load(id) {
        dialog.connection = id
        dialog.info = dialog.host.queries.properties(id)
        nameField.text = dialog.info.name || ""
        descriptionField.text = dialog.info.description || ""
        onOpen.checked = dialog.info.refreshOnOpen === true
        every.checked = (dialog.info.minutes || 0) > 0
        minutesField.text = every.checked ? String(dialog.info.minutes) : "60"
        dialog.error = ""
    }
    onAccepted: {
        const problem = dialog.host.queries.saveProperties(dialog.connection, {
            name: nameField.text, description: descriptionField.text, refreshOnOpen: onOpen.checked,
            minutes: every.checked ? parseInt(minutesField.text) || 0 : 0
        })
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { objectName: "connectionPropertiesError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.PropertyRow { label: qsTr("Connection name"); Tk.TextField { id: nameField; objectName: "connectionName" } }
        Tk.PropertyRow { label: qsTr("Description"); Tk.TextField { id: descriptionField; objectName: "connectionDescription" } }
        Tk.SectionHeader { title: qsTr("Refresh control") }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            Tk.CheckBox { id: every; objectName: "connectionEvery"; text: qsTr("Refresh every") }
            Tk.TextField { id: minutesField; objectName: "connectionMinutes"; mono: true; small: true; enabled: every.checked; Tk.Flex.grow: 1 }
            Tk.Caption { text: qsTr("minutes") }
        }
        Tk.CheckBox { id: onOpen; objectName: "connectionOnOpen"; text: qsTr("Refresh data when opening the file") }
        Tk.KeyValue { key: qsTr("Delimiter"); mono: false; value: dialog.info.delimiters || "" }
        Tk.KeyValue { key: qsTr("File origin"); mono: false; value: String(dialog.info.codePage || "") }
    }
}
