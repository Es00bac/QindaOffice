// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Data ▸ Advanced (M108, D-125): Excel's Advanced Filter — filter the list in
// place or copy the records that pass to another location, by a criteria
// range (field names above conditions: AND across a row, OR across rows),
// with Unique records only. One undo step; a range that is wrong shows here
// and keeps the dialog open.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property string error: ""
    property bool reopen: false

    objectName: "advancedFilterDialog"
    title: qsTr("Advanced Filter")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.1
    primaryText: qsTr("OK")
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    function load() {
        const state = dialog.host.advancedFilterState()
        list.text = state.list || ""
        criteria.text = state.criteria || ""
        copyTo.text = state.copyTo || ""
        inPlace.checked = true
        elsewhere.checked = false
        unique.checked = false
        dialog.error = ""
    }
    onAccepted: {
        const problem = dialog.host.applyAdvancedFilter({
            list: list.text, criteria: criteria.text, copy: elsewhere.checked, copyTo: copyTo.text, unique: unique.checked
        })
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { objectName: "advancedFilterError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.SectionHeader { title: qsTr("Action") }
        Tk.RadioButton { id: inPlace; objectName: "advancedFilterInPlace"; text: qsTr("Filter the list, in-place"); checked: true
            onToggled: elsewhere.checked = !checked }
        Tk.RadioButton { id: elsewhere; objectName: "advancedFilterCopy"; text: qsTr("Copy to another location")
            onToggled: inPlace.checked = !checked }
        Tk.PropertyRow { label: qsTr("List range"); Tk.TextField { id: list; objectName: "advancedFilterList"; mono: true } }
        Tk.PropertyRow { label: qsTr("Criteria range"); Tk.TextField { id: criteria; objectName: "advancedFilterCriteria"; mono: true } }
        Tk.PropertyRow {
            label: qsTr("Copy to")
            enabled: elsewhere.checked
            Tk.TextField { id: copyTo; objectName: "advancedFilterCopyTo"; mono: true; enabled: elsewhere.checked }
        }
        Tk.CheckBox { id: unique; objectName: "advancedFilterUnique"; text: qsTr("Unique records only") }
    }
}
