// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

Tk.Dialog {
    id: dialog
    required property CalcHost host
    property var kinds: []
    property string error: ""
    property bool reopen: false
    objectName: "pivotChartDialog"
    title: qsTr("Insert PivotChart")
    dialogWidth: Tk.Theme.size.dialogWidth
    primaryText: qsTr("OK")
    primaryEnabled: kind.currentIndex >= 0
    function load() { kinds = host.pivotChartKinds(); kind.currentIndex = 0; error = "" }
    onAccepted: { error = host.insertPivotChart(kinds[kind.currentIndex].id); reopen = error.length > 0 }
    onClosed: if (reopen) { reopen = false; open() }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.PropertyRow {
            label: qsTr("Chart type")
            Tk.ComboBox { id: kind; objectName: "pivotChartKind"; model: dialog.kinds.map(function(k) { return k.name }) }
        }
        Tk.Caption { text: qsTr("The chart follows the PivotTable's fields, filters and refreshed data."); wrapMode: Text.WordWrap }
    }
}
