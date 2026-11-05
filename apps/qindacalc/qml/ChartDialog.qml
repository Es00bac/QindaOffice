// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Insert ▸ Chart (M105, D-122): Excel's "All Charts" — every family and kind
// of chart_catalog.h (column, bar, line, pie and doughnut, area, scatter,
// bubble, radar, stock, surface; the 3-D kinds read, stay as written and draw
// flat), the data range, the title, whether the first row and column hold
// names, and a live preview of the user's own data in the chosen kind. OK
// waits for CalcCharts::insertProblem, which says why a kind cannot be made
// from the cells (stock needs three or four series).
Tk.Dialog {
    id: dialog

    required property CalcHost host
    readonly property var tools: host.chartTools
    property var families: []
    property string family: "column"
    property string kindId: "column.clustered"
    // Whether the user changed a header box: the guess then stops following the data.
    property bool headersChosen: false
    property alias rangeText: range.text
    readonly property var request: ({
        kindId: dialog.kindId, range: range.text, title: chartTitle.text,
        headerRow: headerRow.checked, headerColumn: headerColumn.checked, seriesInColumns: seriesIn.currentIndex === 0
    })
    readonly property string problem: range.text.trim().length === 0 ? "" : tools.insertProblem(request)
    readonly property var familyKinds: {
        for (let i = 0; i < families.length; ++i) if (families[i].id === family) return families[i].kinds
        return []
    }

    objectName: "chartDialog"
    title: qsTr("Insert Chart")
    dialogWidth: 760
    primaryText: qsTr("OK")
    primaryEnabled: range.text.trim().length > 0 && problem.length === 0
    onAccepted: {
        const answer = dialog.tools.insertChart(dialog.request)
        if (answer.length > 0) dialog.host.showStatusMessage(answer, 8000)
    }

    function load(initialRange) {
        range.text = initialRange.length > 0 ? initialRange : tools.insertState().range
        const suggested = tools.recommended(range.text)
        families = [{id: "recommended", label: qsTr("Recommended"), kinds: suggested}].concat(tools.families())
        if (suggested.length > 0) kindId = suggested[0].id
        chartTitle.text = ""
        headersChosen = false
        selectKind(kindId)
        family = "recommended"
    }
    function guess() {
        if (dialog.headersChosen) return
        const layout = tools.guessLayout(range.text, kindId)
        if (layout.headerRow === undefined) return
        headerRow.checked = layout.headerRow
        headerColumn.checked = layout.headerColumn
        seriesIn.currentIndex = layout.seriesInColumns ? 0 : 1
    }
    function selectKind(id) {
        kindId = id
        for (let i = 0; i < families.length; ++i)
            for (let k = 0; k < families[i].kinds.length; ++k)
                if (families[i].kinds[k].id === id) family = families[i].id
        guess()
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.md
            Tk.Scroll {
                implicitHeight: Tk.Theme.size.row * 8
                Tk.Flex.basis: Tk.Theme.size.row * 5
                Tk.Flex.shrink: 0
                Tk.Flex {
                    direction: Tk.Flex.Column
                    gap: 0
                    Repeater {
                        model: dialog.families
                        Tk.ListRow {
                            required property var modelData
                            objectName: "chartFamily_" + modelData.id
                            text: modelData.label
                            selected: dialog.family === modelData.id
                            onClicked: {
                                dialog.family = modelData.id
                                if (modelData.kinds.length > 0) dialog.selectKind(modelData.kinds[0].id)
                                dialog.family = modelData.id
                            }
                        }
                    }
                }
            }
            Tk.Grid {
                columns: "1fr 1fr"
                gap: Tk.Theme.space.xs
                Tk.Flex.grow: 1
                Repeater {
                    model: dialog.familyKinds
                    Tk.Card {
                        required property var modelData
                        objectName: "chartKind_" + modelData.id
                        interactive: true
                        selected: dialog.kindId === modelData.id
                        padding: Tk.Theme.space.xs
                        tooltip: modelData.reason || modelData.label
                        onClicked: { const oldFamily = dialog.family; dialog.selectKind(modelData.id); if (oldFamily === "recommended") dialog.family = oldFamily }
                        Tk.Flex {
                            direction: Tk.Flex.Row
                            gap: Tk.Theme.space.xs
                            align: Tk.Flex.Center
                            Tk.Icon { name: modelData.icon; size: 16 }
                            Tk.Label { text: modelData.label; Tk.Flex.grow: 1; Tk.Flex.shrink: 1 }
                        }
                    }
                }
            }
        }
        // AGENT-NOTE: a Tk.Flex sizes its children by their implicit size, so the
        // preview says how tall it wants to be; its text scales with it (not fixedScale).
        ChartItem {
            objectName: "chartPreview"
            host: dialog.host
            implicitWidth: 360
            implicitHeight: 210
            preview: dialog.request
        }
        Tk.PropertyRow {
            label: qsTr("Data range")
            Tk.TextField {
                id: range
                objectName: "chartRange"
                mono: true
                onTextEdited: dialog.guess()
            }
        }
        Tk.PropertyRow { label: qsTr("Title"); Tk.TextField { id: chartTitle; objectName: "chartTitle" } }
        Tk.PropertyRow {
            label: qsTr("Series in")
            Tk.Segmented { id: seriesIn; objectName: "chartSeriesIn"; model: [qsTr("Columns"), qsTr("Rows")] }
        }
        Tk.PropertyRow {
            label: qsTr("Headers")
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.xs
                Tk.CheckBox {
                    id: headerRow; objectName: "chartHeaderRow"; text: qsTr("The first row holds names")
                    onToggled: dialog.headersChosen = true
                }
                Tk.CheckBox {
                    id: headerColumn; objectName: "chartHeaderColumn"; text: qsTr("The first column holds labels")
                    onToggled: dialog.headersChosen = true
                }
            }
        }
        Tk.Label {
            objectName: "chartProblem"
            visible: dialog.problem.length > 0
            text: dialog.problem
            color: Tk.Theme.color.danger
            wrapMode: Text.WordWrap
        }
    }
}
