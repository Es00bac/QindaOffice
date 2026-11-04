// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Data ▸ Outline ▸ Settings (M108, D-125): where the summary of a group sits —
// rows below their detail, columns to the right of theirs — which also says
// where Auto Outline and Subtotal put them. (Excel's "Automatic styles" are
// not part of QindaCalc.)
Tk.Dialog {
    id: dialog

    required property CalcHost host

    objectName: "outlineSettingsDialog"
    title: qsTr("Settings")
    primaryText: qsTr("OK")

    function load() {
        const state = dialog.host.outlineSettingsState()
        below.checked = state.summaryBelow !== false
        right.checked = state.summaryRight !== false
    }
    onAccepted: dialog.host.applyOutlineSettings({ summaryBelow: below.checked, summaryRight: right.checked })

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.SectionHeader { title: qsTr("Direction") }
        Tk.CheckBox { id: below; objectName: "outlineSummaryBelow"; text: qsTr("Summary rows below detail"); checked: true }
        Tk.CheckBox { id: right; objectName: "outlineSummaryRight"; text: qsTr("Summary columns to right of detail"); checked: true }
    }
}
