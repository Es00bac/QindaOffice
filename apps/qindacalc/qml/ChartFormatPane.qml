// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// The Format pane (M105, D-122), Excel's Format Chart Area / Axis / Data Series
// pane in the window's dock: Current Selection names the element (chart area,
// plot area, title, legend, an axis, gridlines, a series, its data labels,
// trendline or error bars) and the page under it edits it through
// CalcCharts::applyFormat — every change one undo step. Format Selection and
// every "More … Options" command open it on their element.
Tk.Flex {
    id: pane

    required property CalcHost host
    readonly property var tools: host.chartTools
    property var form: ({})
    readonly property string kind: form.kind || ""
    readonly property var areaKinds: ["chartArea", "plotArea", "title", "axisTitle", "legend", "dataTable", "grid"]

    objectName: "chartFormatPane"
    direction: Tk.Flex.Column
    gap: Tk.Theme.space.sm

    function reload() { form = tools.current >= 0 ? tools.formatState(tools.element) : ({}) }
    function apply(change) {
        const problem = tools.applyFormat(tools.element, change)
        if (problem.length > 0) host.showStatusMessage(problem, 6000)
    }
    function elementIndex() {
        const list = tools.elements
        for (let i = 0; i < list.length; ++i) if (list[i].id === tools.element) return i
        return 0
    }
    Component.onCompleted: reload()
    Connections {
        target: pane.tools
        function onElementChanged() { pane.reload() }
        function onFormatChanged() { pane.reload() }
        function onCurrentChanged() { pane.reload() }
    }

    Tk.ComboBox {
        objectName: "chartElementCombo"
        enabled: pane.tools.current >= 0
        model: pane.tools.elements
        textRole: "label"
        currentIndex: pane.elementIndex()
        onActivated: function(i) { pane.tools.selectElement(pane.tools.elements[i].id) }
    }
    Tk.Label {
        objectName: "chartFormatHint"
        visible: pane.tools.current < 0
        text: qsTr("Select a chart to format it.")
        color: Tk.Theme.color.textMuted
        wrapMode: Text.WordWrap
    }
    Tk.Scroll {
        visible: pane.tools.current >= 0
        Tk.Flex.grow: 1
        Tk.Flex.basis: 0
        Tk.Flex.minHeight: 0
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            // AGENT-NOTE: each page is made when its kind of element is on show, not
            // with the window — the pane lives in every Calc window's dock, hidden,
            // and its pages are a few hundred items.
            Loader {
                active: pane.kind === "chartArea" && pane.tools.geometry.chartSheet !== true
                visible: active
                sourceComponent: ChartPlacementEditor {
                    geometry: pane.tools.geometry
                    onEdited: function(change) { pane.tools.setPlacement(change) }
                }
            }
            Loader {
                active: pane.areaKinds.indexOf(pane.kind) >= 0
                visible: active
                sourceComponent: ChartFormatArea {
                    form: pane.form
                    onEdited: function(change) { pane.apply(change) }
                }
            }
            Loader {
                active: pane.kind === "axis"
                visible: active
                sourceComponent: ChartFormatAxis {
                    form: pane.form
                    onEdited: function(change) { pane.apply(change) }
                }
            }
            Loader {
                active: pane.kind === "series" || pane.kind === "labels"
                visible: active
                sourceComponent: ChartFormatSeries {
                    form: pane.form
                    onEdited: function(change) { pane.apply(change) }
                }
            }
            Loader {
                active: pane.kind === "trend" || pane.kind === "errbars"
                visible: active
                sourceComponent: ChartFormatLines {
                    form: pane.form
                    onEdited: function(change) { pane.apply(change) }
                }
            }
        }
    }
}
