// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Chart Design ▸ Select Data (M105, D-122), Excel's Select Data Source: the
// chart data range (typing one makes the series again), Switch Row/Column,
// the series — added, removed and moved here, each with its name, values and
// category (X and Y values, and a bubble's sizes) as references into the
// workbook — and Hidden and Empty Cell Settings. OK waits for
// CalcCharts::selectDataProblem; one undo step.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    readonly property var tools: host.chartTools
    property var series: []
    property int selected: 0
    property bool xy: false
    property bool classicCellOptions: true
    property bool inColumns: true
    readonly property var entry: series.length > 0 ? series[Math.min(selected, series.length - 1)] : ({})
    readonly property var state: ({ series: series, visibleOnly: !showHidden.checked, blanks: blanks.chosen })
    readonly property string problem: series.length === 0 ? "" : tools.selectDataProblem(state)

    objectName: "chartSelectDataDialog"
    title: qsTr("Select Data Source")
    dialogWidth: 640
    primaryText: qsTr("OK")
    primaryEnabled: series.length > 0 && problem.length === 0
    onAccepted: {
        const answer = dialog.tools.applySelectData(dialog.state)
        if (answer.length > 0) dialog.host.showStatusMessage(answer, 8000)
    }

    function load() {
        const data = tools.selectDataState()
        series = data.series || []
        xy = data.xy === true
        classicCellOptions = data.classicCellOptions !== false
        selected = 0
        range.text = data.range || ""
        showHidden.checked = data.visibleOnly === false
        blanks.currentIndex = ["gap", "zero", "span"].indexOf(data.blanks || "gap")
    }
    // One field of the series on show; the list is replaced so bindings follow.
    function setField(key, value) {
        const next = series.slice()
        const copy = Object.assign({}, next[selected])
        copy[key] = value
        if (key === "name") copy.shownName = value
        next[selected] = copy
        series = next
    }
    function move(by) {
        const to = selected + by
        if (to < 0 || to >= series.length) return
        const next = series.slice()
        const item = next.splice(selected, 1)[0]
        next.splice(to, 0, item)
        series = next
        selected = to
    }
    function remove() {
        if (series.length < 2) return
        const next = series.slice()
        next.splice(selected, 1)
        series = next
        selected = Math.min(selected, next.length - 1)
    }
    function add() {
        const last = series[series.length - 1] || {}
        series = series.concat([{ index: -1, name: qsTr("Series%1").arg(series.length + 1), shownName: "",
                                  categoryFormula: last.categoryFormula || "", valueFormula: "", xFormula: "", sizeFormula: "" }])
        selected = series.length - 1
    }
    // A data range makes the series again (Excel); the look of the first ones stays.
    function useRange(seriesInColumns) {
        const made = tools.seriesForRange(range.text, seriesInColumns)
        if (made.length === 0) return
        series = made
        selected = 0
        inColumns = seriesInColumns
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.PropertyRow {
            label: qsTr("Chart data range")
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.xs
                Tk.TextField {
                    id: range
                    objectName: "chartDataRange"
                    mono: true
                    Tk.Flex.grow: 1
                    onAccepted: dialog.useRange(dialog.inColumns)
                }
                Tk.Button {
                    objectName: "chartSwitchRowColumn"
                    text: qsTr("Switch Row/Column")
                    iconName: "arrow-left-right"
                    enabled: range.text.length > 0
                    onClicked: dialog.useRange(!dialog.inColumns)
                }
            }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.md
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.xs
                Tk.Flex.basis: 200
                Tk.Flex.shrink: 0
                Tk.SectionHeader { title: qsTr("Legend Entries (Series)") }
                Tk.Flex {
                    direction: Tk.Flex.Row
                    gap: Tk.Theme.space.xs
                    Tk.IconButton { objectName: "chartSeriesAdd"; iconName: "plus"; tooltip: qsTr("Add"); onClicked: dialog.add() }
                    Tk.IconButton { objectName: "chartSeriesRemove"; iconName: "trash-2"; tooltip: qsTr("Remove"); enabled: dialog.series.length > 1; onClicked: dialog.remove() }
                    Tk.IconButton { objectName: "chartSeriesUp"; iconName: "arrow-up-down"; tooltip: qsTr("Move Up"); enabled: dialog.selected > 0; onClicked: dialog.move(-1) }
                    Tk.IconButton { objectName: "chartSeriesDown"; iconName: "arrow-down-to-line"; tooltip: qsTr("Move Down"); enabled: dialog.selected < dialog.series.length - 1; onClicked: dialog.move(1) }
                }
                Repeater {
                    model: dialog.series
                    Tk.ListRow {
                        required property var modelData
                        required property int index
                        objectName: "chartSeriesRow_" + index
                        text: modelData.shownName && modelData.shownName.length > 0 ? modelData.shownName : modelData.name
                        selected: dialog.selected === index
                        onClicked: dialog.selected = index
                    }
                }
            }
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.xs
                Tk.Flex.grow: 1
                Tk.SectionHeader { title: qsTr("Edit Series") }
                Tk.PropertyRow {
                    label: qsTr("Series name")
                    Tk.TextField {
                        objectName: "chartSeriesName"
                        text: dialog.entry.name || ""
                        onTextEdited: dialog.setField("name", text)
                    }
                }
                Tk.PropertyRow {
                    visible: dialog.xy
                    label: qsTr("X values")
                    Tk.TextField {
                        objectName: "chartSeriesX"
                        mono: true
                        text: dialog.entry.xFormula || ""
                        onTextEdited: dialog.setField("xFormula", text)
                    }
                }
                Tk.PropertyRow {
                    label: dialog.xy ? qsTr("Y values") : qsTr("Series values")
                    Tk.TextField {
                        objectName: "chartSeriesValues"
                        mono: true
                        text: dialog.entry.valueFormula || ""
                        placeholderText: dialog.entry.storedValues === true ? qsTr("Stored values") : ""
                        onTextEdited: dialog.setField("valueFormula", text)
                    }
                }
                Tk.PropertyRow {
                    visible: !dialog.xy
                    label: qsTr("Category labels")
                    Tk.TextField {
                        objectName: "chartSeriesCategories"
                        mono: true
                        text: dialog.entry.categoryFormula || ""
                        onTextEdited: dialog.setField("categoryFormula", text)
                    }
                }
                Tk.PropertyRow {
                    visible: dialog.xy && dialog.entry.sizeFormula !== undefined && dialog.entry.sizeFormula.length > 0
                    label: qsTr("Bubble sizes")
                    Tk.TextField {
                        objectName: "chartSeriesSizes"
                        mono: true
                        text: dialog.entry.sizeFormula || ""
                        onTextEdited: dialog.setField("sizeFormula", text)
                    }
                }
            }
        }
        Tk.SectionHeader { visible: dialog.classicCellOptions; title: qsTr("Hidden and Empty Cells") }
        Tk.CheckBox { visible: dialog.classicCellOptions; id: showHidden; objectName: "chartShowHidden"; text: qsTr("Show data in hidden rows and columns") }
        Tk.PropertyRow {
            visible: dialog.classicCellOptions
            label: qsTr("Show empty cells as")
            Tk.ComboBox {
                id: blanks
                objectName: "chartBlanks"
                model: [{ text: qsTr("Gaps"), value: "gap" }, { text: qsTr("Zero"), value: "zero" },
                        { text: qsTr("Connect data points with line"), value: "span" }]
                textRole: "text"
                readonly property string chosen: currentIndex >= 0 ? ["gap", "zero", "span"][currentIndex] : "gap"
            }
        }
        Tk.Label {
            objectName: "chartSelectDataProblem"
            visible: dialog.problem.length > 0
            text: dialog.problem
            color: Tk.Theme.color.danger
            wrapMode: Text.WordWrap
        }
    }
}
