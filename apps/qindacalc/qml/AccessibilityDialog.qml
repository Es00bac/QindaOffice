// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

Tk.Dialog {
    id: dialog
    required property CalcHost host
    readonly property var checker: host.review.accessibility
    readonly property var state: checker.state
    readonly property var current: state.current || ({})
    property string loadedKey: ""
    objectName: "accessibilityDialog"
    title: qsTr("Check Accessibility")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.7
    primaryText: qsTr("Close")
    secondaryText: ""
    onClosed: checker.finish()
    function fields() {
        // Read the new map directly: the derived current binding may not
        // have propagated yet when the stateChanged handler runs.
        const selected = state.current || ({})
        const key = (selected.key || "") + ":" + state.epoch
        if (key === loadedKey) return
        loadedKey = key
        altTitle.text = selected.title || ""
        altDescription.text = selected.description || ""
        decorative.checked = selected.decorative === true
        sheetName.text = selected.sheetName || ""
        numberFormat.text = selected.format || "General"
    }
    onStateChanged: fields()
    function load() { loadedKey = ""; fields() }
    function apply() {
        checker.runCommand("calcAccessibilityApplyAction", {
            title: altTitle.text, description: altDescription.text, decorative: decorative.checked,
            name: sheetName.text, format: numberFormat.text
        })
    }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Label {
            objectName: "accessibilitySummary"
            text: qsTr("Errors: %1 · Warnings: %2 · Cells checked: %3").arg(dialog.state.errors || 0).arg(dialog.state.warnings || 0).arg(dialog.state.checkedCells || 0)
            wrapMode: Text.Wrap
        }
        Tk.Flex {
            wrap: Tk.Flex.Wrap
            gap: Tk.Theme.space.sm
            Tk.Button {
                objectName: "accessibilityRefresh"
                text: qsTr("Refresh")
                iconName: "refresh-cw"
                onClicked: dialog.checker.runCommand("calcAccessibilityRefreshAction")
            }
            Tk.Button {
                objectName: "accessibilityGoTo"
                text: qsTr("Go to")
                iconName: "locate-fixed"
                enabled: dialog.state.canGoTo === true
                onClicked: dialog.checker.runCommand("calcAccessibilityGoToAction")
            }
        }
        Tk.PropertyRow {
            label: qsTr("Inspect")
            Tk.ComboBox {
                objectName: "accessibilityMode"
                model: [qsTr("Findings"), qsTr("All drawing objects")]
                currentIndex: dialog.state.objectMode ? 1 : 0
                onActivated: function(index) {
                    if (index === 1) dialog.checker.selectObject(0)
                    else dialog.checker.selectIssue(0)
                }
            }
        }
        Tk.ComboBox {
            objectName: "accessibilityFinding"
            model: dialog.state.objectMode ? (dialog.state.objects || []) : (dialog.state.issues || [])
            textRole: "label"
            currentIndex: dialog.state.objectMode ? dialog.state.objectIndex : dialog.state.issueIndex
            enabled: model.length > 0
            onActivated: function(index) {
                if (dialog.state.objectMode) dialog.checker.selectObject(index)
                else dialog.checker.selectIssue(index)
            }
        }
        Tk.Notice {
            objectName: "accessibilityEmpty"
            visible: !dialog.state.objectMode && (dialog.state.issues || []).length === 0
            text: qsTr("No findings in the supported checks. Review the scope below before sharing the workbook.")
        }
        Tk.Notice {
            objectName: "accessibilityNoObjects"
            visible: dialog.state.objectMode && (dialog.state.objects || []).length === 0
            text: qsTr("This workbook has no drawing objects.")
        }
        Tk.Notice {
            visible: dialog.state.truncated === true && !dialog.state.objectMode
            text: qsTr("Showing findings %1–%2 of %3. Use Previous and Next to inspect every finding.").arg(dialog.state.firstFinding).arg(dialog.state.lastFinding).arg(dialog.state.totalFindings)
        }
        Tk.Flex {
            visible: dialog.state.truncated === true && !dialog.state.objectMode
            gap: Tk.Theme.space.sm
            wrap: Tk.Flex.Wrap
            Tk.Button {
                objectName: "accessibilityPrevious"
                text: qsTr("Previous findings")
                enabled: dialog.state.hasPrevious === true && !dialog.state.stale
                onClicked: dialog.checker.runCommand("calcAccessibilityPreviousAction")
            }
            Tk.Button {
                objectName: "accessibilityNext"
                text: qsTr("Next findings")
                enabled: dialog.state.hasNext === true && !dialog.state.stale
                onClicked: dialog.checker.runCommand("calcAccessibilityNextAction")
            }
        }
        Tk.Label {
            objectName: "accessibilityLocation"
            text: dialog.current.location || ""
            visible: text.length > 0
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font.bold: true
        }
        Tk.Label {
            objectName: "accessibilityDetails"
            text: dialog.current.details || ""
            visible: text.length > 0
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            visible: dialog.current.mode === "alt"
            Tk.PropertyRow {
                label: qsTr("Title")
                Tk.TextField { id: altTitle; objectName: "accessibilityAltTitle" }
            }
            Tk.Label { text: qsTr("Description") }
            Tk.TextArea {
                id: altDescription
                objectName: "accessibilityAltDescription"
                rows: 3
                textFormat: TextEdit.PlainText
            }
            Tk.CheckBox { id: decorative; objectName: "accessibilityDecorative"; text: qsTr("Mark as decorative") }
        }
        Tk.PropertyRow {
            visible: dialog.current.mode === "rename"
            label: qsTr("Sheet name")
            Tk.TextField { id: sheetName; objectName: "accessibilitySheetName" }
        }
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            visible: dialog.current.mode === "format"
            Tk.PropertyRow {
                label: qsTr("Number format")
                Tk.TextField { id: numberFormat; objectName: "accessibilityNumberFormat" }
            }
            Tk.ComboBox {
                objectName: "accessibilityNumberPreset"
                model: [
                    { label: qsTr("Choose a signed format…"), code: "" },
                    { label: qsTr("Number with minus sign"), code: "#,##0.00;-#,##0.00" },
                    { label: qsTr("Number with parentheses"), code: "#,##0.00;(#,##0.00)" },
                    { label: qsTr("General"), code: "General" }
                ]
                textRole: "label"
                currentIndex: 0
                onActivated: function(index) { if (model[index].code) numberFormat.text = model[index].code }
            }
            Tk.Label {
                objectName: "accessibilityFormatSample"
                readonly property var sample: dialog.checker.formatPreview(numberFormat.text)
                text: sample.error || qsTr("Positive: %1 · Negative: %2").arg(sample.positive).arg(sample.negative)
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
        }
        Tk.Label {
            visible: dialog.current.mode === "contrast"
            text: qsTr("This replaces text and fill colors in the selected cell, including rich-text colors. Conditional formatting in that cell is overridden; other cells keep their rules.")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }
        Tk.Label {
            visible: dialog.current.mode === "headers"
            text: qsTr("Review the resulting column names and replace generic names with meaningful labels.")
            wrapMode: Text.Wrap
        }
        Tk.Notice {
            objectName: "accessibilityError"
            text: dialog.state.error || dialog.current.refusal || ""
            visible: text.length > 0 && dialog.current.key !== ""
            variant: "warning"
        }
        Tk.Label {
            visible: (dialog.state.navigationReason || "").length > 0
            text: dialog.state.navigationReason || ""
            wrapMode: Text.Wrap
        }
        Tk.Button {
            objectName: "accessibilityApply"
            text: dialog.current.actionText || qsTr("Apply")
            visible: (dialog.current.actionText || "").length > 0
            enabled: dialog.state.canApply === true
            onClicked: dialog.apply()
        }
        Tk.Label {
            objectName: "accessibilityScope"
            text: qsTr("Checks object alt text, worksheet text contrast, table headers and structure, sheet names, blank sheets and red-only negative number formats. Includes hidden sheets. Review drawing text, images of text, rights-management permissions and information conveyed only by color manually. A check cannot establish that all content is accessible.")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: Tk.Theme.color.textMuted
        }
        Repeater {
            model: dialog.state.coverage || []
            Tk.Notice {
                required property string modelData
                text: modelData
                variant: "warning"
            }
        }
    }
}
