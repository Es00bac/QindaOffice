// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk

// Native ChartEx layout controls, one undoable edit per user change.
Tk.Flex {
    id: pane
    property var form: ({})
    signal edited(var change)
    readonly property string kind: form.modernKind || ""
    readonly property bool bins: kind === "histogram" || kind === "pareto"
    direction: Tk.Flex.Column
    gap: Tk.Theme.space.sm
    Tk.SectionHeader { title: qsTr("Series Options") }
    Tk.PropertyRow {
        visible: pane.bins
        label: qsTr("Bins")
        Tk.ComboBox {
            objectName: "chartBinMode"
            model: [qsTr("Automatic"), qsTr("Bin width"), qsTr("Number of bins"), qsTr("By category")]
            currentIndex: pane.form.binMode || 0
            onActivated: function(i) { pane.edited({binMode: i}) }
        }
    }
    Tk.PropertyRow {
        visible: pane.bins && pane.form.binMode === 1
        label: qsTr("Bin width")
        Tk.NumberField { objectName: "chartBinWidth"; from: 0.000001; to: 1000000000; decimals: 6; value: pane.form.binWidth || 1; onValueModified: function(v) { pane.edited({binWidth: v}) } }
    }
    Tk.PropertyRow {
        visible: pane.bins && pane.form.binMode === 2
        label: qsTr("Number of bins")
        Tk.NumberField { objectName: "chartBinCount"; from: 1; to: 10000; decimals: 0; value: pane.form.binCount || 10; onValueModified: function(v) { pane.edited({binCount: v}) } }
    }
    Repeater {
        model: pane.bins && pane.form.binMode !== 3 ? ["underflow", "overflow"] : []
        Tk.PropertyRow {
            required property string modelData
            label: modelData === "underflow" ? qsTr("Underflow bin") : qsTr("Overflow bin")
            Tk.TextField {
                objectName: "chartBin_" + modelData
                placeholderText: qsTr("Automatic")
                text: pane.form[modelData] === null || pane.form[modelData] === undefined ? "" : String(pane.form[modelData])
                onEditingFinished: {
                    const value = text.trim().length === 0 ? null : Number(text)
                    if (value === null || isFinite(value)) { const change = {}; change[modelData] = value; pane.edited(change) }
                }
            }
        }
    }
    Tk.CheckBox { objectName: "chartBoxInclusive"; visible: pane.kind === "boxWhisker"; text: qsTr("Include median in quartile halves"); checked: pane.form.inclusiveMedian === true; onToggled: pane.edited({inclusiveMedian: checked}) }
    Repeater {
        model: pane.kind === "boxWhisker" ? [
            {key: "showMean", label: qsTr("Show mean markers")}, {key: "showMeanLine", label: qsTr("Show mean line")},
            {key: "showOutliers", label: qsTr("Show outlier points")}, {key: "showInnerPoints", label: qsTr("Show inner points")}] : []
        Tk.CheckBox {
            required property var modelData
            objectName: "chartBox_" + modelData.key
            text: modelData.label
            checked: pane.form[modelData.key] === true
            onToggled: { const change = {}; change[modelData.key] = checked; pane.edited(change) }
        }
    }
    Tk.CheckBox { objectName: "chartWaterfallConnectors"; visible: pane.kind === "waterfall"; text: qsTr("Show connector lines"); checked: pane.form.connectors !== false; onToggled: pane.edited({connectors: checked}) }
    Tk.PropertyRow {
        visible: pane.kind === "waterfall"
        label: qsTr("Total columns")
        Tk.TextField { objectName: "chartWaterfallTotals"; text: pane.form.totals || ""; placeholderText: qsTr("Point numbers, e.g. 1, 5"); onEditingFinished: pane.edited({totals: text}) }
    }
    Tk.PropertyRow {
        visible: pane.kind === "treemap"
        label: qsTr("Parent labels")
        Tk.ComboBox {
            objectName: "chartTreemapLabels"
            readonly property var values: ["banner", "overlapping", "none"]
            model: [qsTr("Banner"), qsTr("Overlapping"), qsTr("None")]
            currentIndex: Math.max(0, values.indexOf(pane.form.parentLabels))
            onActivated: function(i) { pane.edited({parentLabels: values[i]}) }
        }
    }
}
