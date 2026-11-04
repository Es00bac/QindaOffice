// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Data ▸ Forecast Sheet (M108, D-125): Excel's "Create Forecast Worksheet".
// A preview of the history and the forecast (line or columns) from the real
// FORECAST.ETS numbers, the Forecast End and — under Options — Forecast
// Start, Confidence Interval, Seasonality (detected or set), forecast
// statistics, the Timeline and Values ranges, how missing points are filled
// and how duplicate stamps are aggregated. Create makes the new sheet with
// the table, the formulas and the chart: one undo step.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var state: ({})
    property var preview: ({})
    property string error: ""
    property bool reopen: false
    property bool columnChart: false
    property bool optionsOpen: false
    readonly property bool ready: dialog.state.ok === true && (dialog.preview.error || "").length === 0

    objectName: "forecastDialog"
    title: qsTr("Create Forecast Worksheet")
    subtitle: dialog.state.ok === true
              ? qsTr("%n point(s), forecasting every %1", "", dialog.state.points || 0).arg(dialog.state.monthly ? qsTr("month") : String(dialog.state.step))
              : ""
    dialogWidth: Tk.Theme.size.dialogWidth * 1.45
    primaryText: qsTr("Create")
    primaryEnabled: dialog.ready
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    function answers() {
        return {
            timeline: timeline.text, values: values.text, end: endField.text, start: startField.text,
            interval: intervalBox.checked, confidence: parseFloat(confidence.text) || 95,
            seasonalityAuto: autoSeason.checked, seasonality: parseInt(season.text) || 0,
            statistics: statsBox.checked, completion: completion.currentIndex === 0 ? 1 : 0,
            aggregation: aggregation.currentIndex + 1, columnChart: dialog.columnChart
        }
    }
    function refresh() {
        dialog.preview = dialog.state.ok === true ? dialog.host.analysis.forecastPreview(dialog.answers()) : ({})
    }
    function adopt(state) {
        dialog.state = state
        timeline.text = state.timeline || ""
        values.text = state.values || ""
        if (state.ok === true) {
            endField.text = state.endText
            startField.text = ""
            season.text = String(state.seasonality > 1 ? state.seasonality : 2)
        }
        dialog.refresh()
    }
    function load() {
        dialog.error = ""
        dialog.columnChart = false
        dialog.optionsOpen = false
        intervalBox.checked = true
        confidence.text = "95"
        autoSeason.checked = true
        statsBox.checked = false
        completion.currentIndex = 0
        aggregation.currentIndex = 0
        dialog.adopt(dialog.host.analysis.forecastState())
    }
    onAccepted: {
        const problem = dialog.host.analysis.createForecast(dialog.answers())
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }

    Tk.Scroll {
        implicitHeight: Tk.Theme.size.row * 15
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.Notice { objectName: "forecastError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
            Tk.Notice {
                objectName: "forecastNotice"
                visible: dialog.error.length === 0 && (dialog.state.ok !== true || (dialog.preview.error || "").length > 0)
                variant: "warning"
                text: dialog.state.ok !== true ? (dialog.state.error || "") : (dialog.preview.error || "")
            }
            ForecastPreview { objectName: "forecastPreview"; series: dialog.preview; columns: dialog.columnChart; Tk.Flex.grow: 0 }
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.md
                Tk.RadioButton {
                    objectName: "forecastLine"; text: qsTr("Line chart"); checked: !dialog.columnChart
                    onToggled: { dialog.columnChart = !checked; dialog.refresh() }
                }
                Tk.RadioButton {
                    objectName: "forecastColumns"; text: qsTr("Column chart"); checked: dialog.columnChart
                    onToggled: { dialog.columnChart = checked; dialog.refresh() }
                }
            }
            Tk.PropertyRow {
                label: dialog.state.dates ? qsTr("Forecast End (date)") : qsTr("Forecast End")
                Tk.TextField { id: endField; objectName: "forecastEnd"; mono: true; onTextEdited: dialog.refresh() }
            }
            Tk.Button {
                objectName: "forecastOptionsToggle"
                text: dialog.optionsOpen ? qsTr("Options ▾") : qsTr("Options ▸")
                onClicked: dialog.optionsOpen = !dialog.optionsOpen
            }
            Tk.Flex {
                visible: dialog.optionsOpen
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.sm
                Tk.PropertyRow {
                    label: qsTr("Forecast Start")
                    Tk.TextField { id: startField; objectName: "forecastStart"; mono: true; placeholderText: dialog.state.lastText || ""; onTextEdited: dialog.refresh() }
                }
                Tk.Flex {
                    direction: Tk.Flex.Row
                    gap: Tk.Theme.space.xs
                    Tk.CheckBox { id: intervalBox; objectName: "forecastInterval"; text: qsTr("Confidence Interval"); checked: true; onToggled: dialog.refresh() }
                    Tk.TextField { id: confidence; objectName: "forecastConfidence"; mono: true; small: true; enabled: intervalBox.checked; text: "95"; Tk.Flex.grow: 1; onTextEdited: dialog.refresh() }
                }
                Tk.Flex {
                    direction: Tk.Flex.Row
                    gap: Tk.Theme.space.xs
                    Tk.RadioButton { id: autoSeason; objectName: "forecastSeasonAuto"; text: qsTr("Detect automatically"); checked: true; onToggled: { manualSeason.checked = !checked; dialog.refresh() } }
                    Tk.RadioButton { id: manualSeason; objectName: "forecastSeasonManual"; text: qsTr("Set manually"); onToggled: { autoSeason.checked = !checked; dialog.refresh() } }
                    Tk.TextField { id: season; objectName: "forecastSeason"; mono: true; small: true; enabled: manualSeason.checked; Tk.Flex.grow: 1; onTextEdited: dialog.refresh() }
                }
                Tk.CheckBox { id: statsBox; objectName: "forecastStatistics"; text: qsTr("Include forecast statistics") }
                Tk.PropertyRow {
                    label: qsTr("Timeline Range")
                    Tk.TextField { id: timeline; objectName: "forecastTimeline"; mono: true; onEditingFinished: dialog.adopt(dialog.host.analysis.forecastDefaults(timeline.text, values.text)) }
                }
                Tk.PropertyRow {
                    label: qsTr("Values Range")
                    Tk.TextField { id: values; objectName: "forecastValues"; mono: true; onEditingFinished: dialog.adopt(dialog.host.analysis.forecastDefaults(timeline.text, values.text)) }
                }
                Tk.PropertyRow {
                    label: qsTr("Fill Missing Points Using")
                    Tk.ComboBox { id: completion; objectName: "forecastCompletion"; small: true; model: [qsTr("Interpolation"), qsTr("Zeros")]; onActivated: dialog.refresh() }
                }
                Tk.PropertyRow {
                    label: qsTr("Aggregate Duplicates Using")
                    Tk.ComboBox {
                        id: aggregation; objectName: "forecastAggregation"; small: true
                        model: [qsTr("Average"), qsTr("Count"), qsTr("CountA"), qsTr("Max"), qsTr("Median"), qsTr("Min"), qsTr("Sum")]
                        onActivated: dialog.refresh()
                    }
                }
            }
        }
    }
}
