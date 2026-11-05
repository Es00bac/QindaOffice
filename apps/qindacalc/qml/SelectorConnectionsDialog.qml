// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc
Tk.Dialog {
    id: dialog
    required property CalcHost host
    property string selectorId: ""
    property var reports: []
    property string error: ""
    property bool reopen: false
    objectName: "selectorConnectionsDialog"
    title: qsTr("Report Connections")
    dialogWidth: Tk.Theme.size.dialogWidth
    primaryText: qsTr("Apply")
    function load() { selectorId = host.selectorTools.state.id || ""; reports = host.selectorTools.connections(); error = "" }
    onAccepted: {
        error = host.selectorTools.state.id !== selectorId ? qsTr("The selected selector changed. Open Report Connections again.")
            : host.selectorTools.applyConnections(reports.filter(function(report) { return report.checked }).map(function(report) { return report.id }))
        reopen = error.length > 0
    }
    onClosed: if (reopen) { reopen = false; open() }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { objectName: "selectorConnectionsError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.Caption { text: qsTr("Choose the PivotTable reports this selector filters."); wrapMode: Text.WordWrap }
        Tk.Scroll {
            implicitHeight: Math.min(Tk.Theme.size.row * 8, choices.implicitHeight)
            Tk.Flex {
                id: choices
                direction: Tk.Flex.Column
                Repeater {
                    model: dialog.reports
                    Tk.CheckBox {
                        required property var modelData
                        required property int index
                        objectName: "selectorConnection_" + index
                        text: modelData.name
                        checked: modelData.checked
                        onToggled: {
                            const next = dialog.reports.slice()
                            next[index] = Object.assign({}, next[index], { checked: checked })
                            dialog.reports = next
                        }
                    }
                }
            }
        }
    }
}
