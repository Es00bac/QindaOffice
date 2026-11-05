// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc
Tk.Dialog {
    id: dialog
    required property CalcHost host
    property var current: ({})
    property var styleNames: []
    property string error: ""
    property bool reopen: false
    objectName: "selectorSettingsDialog"
    title: current.timeline === true ? qsTr("Timeline Settings") : qsTr("Slicer Settings")
    dialogWidth: Tk.Theme.size.dialogWidth
    primaryText: qsTr("Apply")
    primaryEnabled: name.text.trim().length > 0 && (current.id || "").length > 0
    function load() {
        current = host.selectorTools.state
        styleNames = host.selectorTools.styles()
        error = current.problem || ""
        name.text = current.name || ""; caption.text = current.caption || ""
        style.currentIndex = styleNames.indexOf(current.style || "")
        header.checked = current.showHeader !== false
        columns.value = current.columns || 1; buttonHeight.text = String(current.itemHeight || 24)
        multiple.checked = current.multiSelect === true
        descending.checked = current.descending === true; customSort.checked = current.customListSort !== false
        crossFilter.currentIndex = current.crossFilter || 0
        hideEmpty.checked = current.hideItemsWithNoData === true; showMissing.checked = current.showMissing !== false
        includeNew.checked = current.includeNewItems !== false
        level.currentIndex = current.level || 0; selectionLabel.checked = current.showSelectionLabel !== false
        timeLevel.checked = current.showTimeLevel !== false; scrollbar.checked = current.showScrollbar !== false
        startDate.text = current.startDate || ""; endDate.text = current.endDate || ""
        widthValue.text = String(current.width || 0); heightValue.text = String(current.height || 0)
        placement.currentIndex = current.placement || 0; locked.checked = current.locked !== false
        lockedPosition.checked = current.lockedPosition === true; printable.checked = current.printable !== false
    }
    onAccepted: {
        error = host.selectorTools.applySettings({
            id: current.id, name: name.text, caption: caption.text,
            style: style.currentIndex >= 0 ? styleNames[style.currentIndex] : current.style,
            showHeader: header.checked, columns: columns.value, itemHeight: Number(buttonHeight.text), multiSelect: multiple.checked,
            descending: descending.checked, customListSort: customSort.checked, crossFilter: crossFilter.currentIndex,
            hideItemsWithNoData: hideEmpty.checked, showMissing: showMissing.checked, includeNewItems: includeNew.checked,
            level: level.currentIndex, showSelectionLabel: selectionLabel.checked, showTimeLevel: timeLevel.checked,
            showScrollbar: scrollbar.checked, width: Number(widthValue.text), height: Number(heightValue.text),
            placement: placement.currentIndex, locked: locked.checked, lockedPosition: lockedPosition.checked, printable: printable.checked
        })
        reopen = error.length > 0
    }
    onClosed: if (reopen) { reopen = false; open() }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { objectName: "selectorSettingsError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.Scroll {
            objectName: "selectorSettingsScroll"
            implicitHeight: Math.min(Tk.Theme.size.row * 11, form.implicitHeight)
            Tk.Flex {
                id: form
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.sm
                Tk.PropertyRow { label: qsTr("Name"); Tk.TextField { id: name; objectName: "selectorName" } }
                Tk.PropertyRow { label: qsTr("Caption"); Tk.TextField { id: caption; objectName: "selectorCaption" } }
                Tk.PropertyRow { label: qsTr("Style"); Tk.ComboBox { id: style; objectName: "selectorStyle"; model: dialog.styleNames } }
                Tk.CheckBox { id: header; objectName: "selectorShowHeader"; text: qsTr("Show header") }
                Tk.SectionHeader { title: qsTr("Buttons"); visible: dialog.current.timeline !== true }
                Tk.PropertyRow { visible: dialog.current.timeline !== true; label: qsTr("Columns"); Tk.NumberField { id: columns; objectName: "selectorColumns"; from: 1; to: 20000 } }
                Tk.PropertyRow { visible: dialog.current.timeline !== true; label: qsTr("Button height (px)"); Tk.TextField { id: buttonHeight; objectName: "selectorButtonHeight"; inputMethodHints: Qt.ImhFormattedNumbersOnly } }
                Tk.CheckBox { id: multiple; objectName: "selectorMultiSelect"; visible: dialog.current.timeline !== true; text: qsTr("Multi-select") }
                Tk.SectionHeader { title: qsTr("Sorting and filtering"); visible: dialog.current.timeline !== true }
                Tk.CheckBox { id: descending; objectName: "selectorDescending"; visible: dialog.current.timeline !== true; text: qsTr("Sort descending") }
                Tk.CheckBox { id: customSort; objectName: "selectorCustomSort"; visible: dialog.current.timeline !== true; text: qsTr("Use custom lists when sorting") }
                Tk.PropertyRow {
                    visible: dialog.current.timeline !== true
                    label: qsTr("Items without data")
                    Tk.ComboBox { id: crossFilter; objectName: "selectorCrossFilter"; model: [qsTr("No cross-filter display"), qsTr("Show items with data first"), qsTr("Keep sort order")] }
                }
                Tk.CheckBox { id: hideEmpty; objectName: "selectorHideEmpty"; visible: dialog.current.timeline !== true; text: qsTr("Hide items with no data") }
                Tk.CheckBox { id: showMissing; objectName: "selectorShowMissing"; visible: dialog.current.timeline !== true && dialog.current.connections === true; text: qsTr("Show retained items removed from the source") }
                Tk.CheckBox { id: includeNew; objectName: "selectorIncludeNew"; visible: dialog.current.timeline !== true && dialog.current.connections === true; text: qsTr("Include new items in a filtered selection") }
                Tk.SectionHeader { title: qsTr("Timeline"); visible: dialog.current.timeline === true }
                Tk.PropertyRow { visible: dialog.current.timeline === true; label: qsTr("Time level"); Tk.ComboBox { id: level; objectName: "selectorTimeLevel"; model: [qsTr("Years"), qsTr("Quarters"), qsTr("Months"), qsTr("Days")] } }
                Tk.CheckBox { id: selectionLabel; objectName: "selectorSelectionLabel"; visible: dialog.current.timeline === true; text: qsTr("Show selection label") }
                Tk.CheckBox { id: timeLevel; objectName: "selectorShowTimeLevel"; visible: dialog.current.timeline === true; text: qsTr("Show time level") }
                Tk.CheckBox { id: scrollbar; objectName: "selectorShowScrollbar"; visible: dialog.current.timeline === true; text: qsTr("Show scrollbar") }
                Tk.PropertyRow { visible: dialog.current.timeline === true; label: qsTr("Start date"); Tk.TextField { id: startDate; objectName: "selectorStartDate"; placeholderText: qsTr("YYYY-MM-DD") } }
                Tk.PropertyRow { visible: dialog.current.timeline === true; label: qsTr("End date"); Tk.TextField { id: endDate; objectName: "selectorEndDate"; placeholderText: qsTr("YYYY-MM-DD") } }
                Tk.Button {
                    objectName: "selectorApplyDates"
                    visible: dialog.current.timeline === true
                    text: qsTr("Filter Dates")
                    onClicked: dialog.error = dialog.host.selectorTools.state.id !== dialog.current.id ? qsTr("Select the original timeline again.") : dialog.host.selectorTools.setDates(startDate.text, endDate.text)
                }
                Tk.SectionHeader { title: qsTr("Size and placement") }
                Tk.PropertyRow { label: qsTr("Width (px)"); Tk.TextField { id: widthValue; objectName: "selectorWidth"; inputMethodHints: Qt.ImhFormattedNumbersOnly } }
                Tk.PropertyRow { label: qsTr("Height (px)"); Tk.TextField { id: heightValue; objectName: "selectorHeight"; inputMethodHints: Qt.ImhFormattedNumbersOnly } }
                Tk.PropertyRow { label: qsTr("Placement"); Tk.ComboBox { id: placement; objectName: "selectorPlacement"; model: [qsTr("Move with cells"), qsTr("Move and size with cells"), qsTr("Keep absolute position")] } }
                Tk.CheckBox { id: lockedPosition; objectName: "selectorLockedPosition"; text: qsTr("Locked position") }
                Tk.CheckBox { id: locked; objectName: "selectorLocked"; text: qsTr("Locked on protected sheets") }
                Tk.CheckBox { id: printable; objectName: "selectorPrintable"; text: qsTr("Print object") }
            }
        }
    }
}
