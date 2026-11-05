// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

Tk.Dialog {
    id: dialog
    required property CalcHost host
    property var fields: []
    objectName: "pivotReportPagesDialog"
    title: qsTr("Show Report Filter Pages")
    dialogWidth: Tk.Theme.size.dialogWidth
    primaryText: qsTr("OK")
    primaryEnabled: field.currentIndex >= 0
    function load() { fields = host.pivotReportFields(); field.currentIndex = fields.length > 0 ? 0 : -1 }
    onAccepted: host.showPivotReportPages(fields[field.currentIndex].field)
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Caption {
            text: qsTr("Create one worksheet for each visible item in this report filter.")
            wrapMode: Text.WordWrap
        }
        Tk.PropertyRow {
            label: qsTr("Report filter")
            Tk.ComboBox {
                id: field
                objectName: "pivotReportPagesField"
                model: dialog.fields.map(function(f) { return f.name })
            }
        }
    }
}
