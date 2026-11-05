// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Insert ▸ PivotTable (M74, D-083), and the same dialog cut down for
// PivotTable Analyze ▸ Change Data Source (the source only) and Move
// PivotTable (the place only): Excel's "Select a table or range" — a range
// such as Data!$A$1:$E$7 or a table's name, prefilled from the cursor —
// and "Choose where you want the PivotTable report to be placed".
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property string mode: "create" // "create", "source", "move"
    property var recommendations: []
    readonly property bool creating: mode === "create" || mode === "recommended"

    objectName: "pivotCreateDialog"
    title: mode === "source" ? qsTr("Change PivotTable Data Source")
         : mode === "move" ? qsTr("Move PivotTable")
         : mode === "recommended" ? qsTr("Recommended PivotTables") : qsTr("Create PivotTable")
    dialogWidth: Tk.Theme.size.dialogWidth
    primaryText: qsTr("OK")
    primaryEnabled: (mode === "move" || source.text.trim().length > 0)
                    && (mode === "source" || newSheet.checked || location.text.trim().length > 0)
                    && (mode !== "recommended" || recommendations.length > 0)

    function load(kind) {
        dialog.mode = kind
        const state = dialog.host.pivotCreateState()
        source.text = state.source
        location.text = state.location
        newSheet.checked = dialog.creating && state.newSheet
        existing.checked = !newSheet.checked
        recommendations = kind === "recommended" ? host.recommendedPivots(source.text) : []
        recommendation.currentIndex = recommendations.length > 0 ? 0 : -1
    }
    onOpened: (dialog.mode === "move" ? location : source).forceActiveFocus(Qt.TabFocusReason)
    onAccepted: {
        if (dialog.mode === "source") dialog.host.changePivotSourceTo(source.text)
        else if (dialog.mode === "move") dialog.host.movePivotTo(location.text)
        else dialog.host.insertPivotTableFrom({ source: source.text, newSheet: newSheet.checked, location: location.text,
            recommendation: dialog.mode === "recommended" ? recommendation.currentIndex : -1 })
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Caption {
            visible: dialog.mode !== "move"
            text: qsTr("Choose the data that you want to analyze")
        }
        Tk.PropertyRow {
            visible: dialog.mode !== "move"
            label: qsTr("Table/Range")
            Tk.TextField {
                id: source
                objectName: "pivotCreateSource"
                width: Tk.Theme.size.fieldWidth * 2
                placeholderText: qsTr("Data!$A$1:$E$20, or a table's name")
                tooltip: qsTr("The cells to summarize, their first row the field names")
                onEditingFinished: if (dialog.mode === "recommended") {
                    dialog.recommendations = dialog.host.recommendedPivots(text)
                    recommendation.currentIndex = dialog.recommendations.length > 0 ? 0 : -1
                }
            }
        }
        Tk.PropertyRow {
            visible: dialog.mode === "recommended"
            label: qsTr("Recommendation")
            Tk.ComboBox {
                id: recommendation
                objectName: "pivotRecommendation"
                model: dialog.recommendations.map(function(r) { return r.title })
            }
        }
        Tk.Caption {
            objectName: "pivotRecommendationPreview"
            visible: dialog.mode === "recommended"
            text: recommendation.currentIndex >= 0 && recommendation.currentIndex < dialog.recommendations.length
                ? dialog.recommendations[recommendation.currentIndex].preview : qsTr("Choose a source with headers and data.")
            wrapMode: Text.WordWrap
        }
        Tk.Caption {
            visible: dialog.mode !== "source"
            text: qsTr("Choose where you want the PivotTable report to be placed")
        }
        Tk.RadioButton {
            id: newSheet
            objectName: "pivotCreateNewSheet"
            visible: dialog.creating
            text: qsTr("New Worksheet")
            onToggled: if (checked) existing.checked = false
        }
        Tk.RadioButton {
            id: existing
            objectName: "pivotCreateExisting"
            visible: dialog.creating
            text: qsTr("Existing Worksheet")
            onToggled: if (checked) newSheet.checked = false
        }
        Tk.PropertyRow {
            visible: dialog.mode !== "source" && !newSheet.checked
            label: qsTr("Location")
            Tk.TextField {
                id: location
                objectName: "pivotCreateLocation"
                width: Tk.Theme.size.fieldWidth * 2
                placeholderText: qsTr("Sheet1!$H$3")
                tooltip: qsTr("The top-left cell of the PivotTable")
            }
        }
    }
}
