// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// The Format pane for a series and its data labels (M105, D-122). Series
// Options: fill and line (a line chart's line is the series), the marker, a
// smooth line, bar gap width and overlap, varying colours by point, a pie's
// first slice angle, a doughnut's hole and a slice's explosion. Data Labels:
// what they show (value, category, series name, percentage, bubble size,
// legend key), where (only the positions Excel allows for the kind), the
// separator, the number format and leader lines.
Tk.Flex {
    id: page

    property var form: ({})
    signal edited(var change)
    readonly property string kind: form.kind || ""
    readonly property var symbols: ["auto", "none", "circle", "square", "diamond", "triangle", "x", "star", "dot", "dash", "plus"]
    readonly property var positionNames: ({ ctr: qsTr("Center"), inEnd: qsTr("Inside End"), inBase: qsTr("Inside Base"),
                                           outEnd: qsTr("Outside End"), bestFit: qsTr("Best Fit"), l: qsTr("Left"),
                                           r: qsTr("Right"), t: qsTr("Above"), b: qsTr("Below") })
    readonly property var positions: form.positions || []

    direction: Tk.Flex.Column
    gap: Tk.Theme.space.sm

    ChartFormatModern {
        visible: page.kind === "series" && (page.form.modernKind || "").length > 0
        form: page.form
        onEdited: function(change) { page.edited(change) }
    }
    // ---- series ----
    ChartFillEditor {
        visible: page.kind === "series"
        form: page.form
        fillLabel: page.form.hasFill === false ? qsTr("Line") : qsTr("Fill")
        withLine: true
        onEdited: function(change) { page.edited(change) }
    }
    Tk.PropertyRow {
        visible: page.kind === "series" && page.form.hasMarker === true
        label: qsTr("Marker")
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            align: Tk.Flex.Center
            Tk.ComboBox {
                objectName: "chartMarkerSymbol"
                model: [qsTr("Automatic"), qsTr("None"), qsTr("Circle"), qsTr("Square"), qsTr("Diamond"), qsTr("Triangle"),
                        qsTr("X"), qsTr("Star"), qsTr("Dot"), qsTr("Dash"), qsTr("Plus")]
                currentIndex: Math.max(0, page.symbols.indexOf(page.form.markerSymbol))
                onActivated: function(i) { page.edited({ markerSymbol: page.symbols[i] }) }
            }
            Tk.NumberField {
                objectName: "chartMarkerSize"
                from: 2; to: 72; stepSize: 1; decimals: 0
                value: page.form.markerSize > 0 ? page.form.markerSize : 5
                onValueModified: function(v) { page.edited({ markerSize: v }) }
            }
        }
    }
    Tk.CheckBox {
        objectName: "chartSeriesSmooth"
        visible: page.kind === "series" && page.form.hasSmooth === true
        text: qsTr("Smoothed line")
        checked: page.form.smooth === true
        onToggled: page.edited({ smooth: checked })
    }
    Tk.PropertyRow {
        visible: page.kind === "series" && page.form.isBar === true
        label: qsTr("Gap width")
        Tk.NumberField {
            objectName: "chartGapWidth"
            from: 0; to: 500; stepSize: 5; decimals: 0; suffix: " %"
            value: page.form.gapWidth === undefined ? 150 : page.form.gapWidth
            onValueModified: function(v) { page.edited({ gapWidth: v }) }
        }
    }
    Tk.PropertyRow {
        visible: page.kind === "series" && page.form.isBar === true
        label: qsTr("Series overlap")
        Tk.NumberField {
            objectName: "chartOverlap"
            from: -100; to: 100; stepSize: 5; decimals: 0; suffix: " %"
            value: page.form.overlap || 0
            onValueModified: function(v) { page.edited({ overlap: v }) }
        }
    }
    Tk.CheckBox {
        objectName: "chartVaryColors"
        visible: page.kind === "series" && page.form.hasVary === true
        text: qsTr("Vary colors by point")
        checked: page.form.varyColors === true
        onToggled: page.edited({ varyColors: checked })
    }
    Tk.PropertyRow {
        visible: page.kind === "series" && page.form.isPie === true
        label: qsTr("Angle of first slice")
        Tk.NumberField {
            objectName: "chartFirstSlice"
            from: 0; to: 360; stepSize: 5; decimals: 0; suffix: "°"
            value: page.form.firstSliceAngle || 0
            onValueModified: function(v) { page.edited({ firstSliceAngle: v }) }
        }
    }
    Tk.PropertyRow {
        visible: page.kind === "series" && page.form.isDoughnut === true
        label: qsTr("Doughnut hole size")
        Tk.NumberField {
            objectName: "chartHoleSize"
            from: 10; to: 90; stepSize: 5; decimals: 0; suffix: " %"
            value: page.form.holeSize || 50
            onValueModified: function(v) { page.edited({ holeSize: v }) }
        }
    }
    Tk.PropertyRow {
        visible: page.kind === "series" && page.form.isPie === true
        label: qsTr("Pie explosion")
        Tk.NumberField {
            objectName: "chartExplosion"
            from: 0; to: 400; stepSize: 5; decimals: 0; suffix: " %"
            value: page.form.explosion || 0
            onValueModified: function(v) { page.edited({ explosion: v }) }
        }
    }

    // ---- data labels ----
    Tk.CheckBox {
        objectName: "chartLabelsShow"
        visible: page.kind === "labels"
        text: qsTr("Show data labels")
        checked: page.form.show === true
        onToggled: page.edited({ show: checked })
    }
    Tk.Flex {
        visible: page.kind === "labels" && page.form.show === true
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.xs
        Tk.SectionHeader { title: qsTr("Label Contains") }
        Tk.CheckBox { objectName: "chartLabelSeries"; text: qsTr("Series name"); checked: page.form.series === true; onToggled: page.edited({ series: checked }) }
        Tk.CheckBox { objectName: "chartLabelCategory"; text: qsTr("Category name"); checked: page.form.category === true; onToggled: page.edited({ category: checked }) }
        Tk.CheckBox { objectName: "chartLabelValue"; text: qsTr("Value"); checked: page.form.value === true; onToggled: page.edited({ value: checked }) }
        Tk.CheckBox {
            objectName: "chartLabelPercent"; visible: page.form.hasPercent === true
            text: qsTr("Percentage"); checked: page.form.percent === true; onToggled: page.edited({ percent: checked })
        }
        Tk.CheckBox {
            objectName: "chartLabelBubble"; visible: page.form.hasBubble === true
            text: qsTr("Bubble size"); checked: page.form.bubbleSize === true; onToggled: page.edited({ bubbleSize: checked })
        }
        Tk.CheckBox { objectName: "chartLabelKey"; visible: page.form.modern !== true; text: qsTr("Legend key"); checked: page.form.legendKey === true; onToggled: page.edited({ legendKey: checked }) }
        Tk.CheckBox {
            objectName: "chartLabelLeader"; visible: page.form.hasPercent === true
            text: qsTr("Show leader lines"); checked: page.form.leaderLines === true; onToggled: page.edited({ leaderLines: checked })
        }
        Tk.PropertyRow {
            visible: page.positions.length > 0
            label: qsTr("Position")
            Tk.ComboBox {
                objectName: "chartLabelPosition"
                model: page.positions.map(function(p) { return page.positionNames[p] })
                currentIndex: page.positions.indexOf(page.form.position)
                onActivated: function(i) { page.edited({ position: page.positions[i] }) }
            }
        }
        Tk.PropertyRow {
            label: qsTr("Separator")
            Tk.TextField {
                objectName: "chartLabelSeparator"
                text: page.form.separator || ""
                placeholderText: qsTr("Default")
                onAccepted: page.edited({ separator: text })
            }
        }
        Tk.PropertyRow {
            label: qsTr("Number format")
            Tk.TextField {
                objectName: "chartLabelNumberFormat"
                mono: true
                text: page.form.numberFormat || ""
                placeholderText: qsTr("General")
                onAccepted: page.edited({ numberFormat: text })
            }
        }
    }
}
