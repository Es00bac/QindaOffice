// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// The Format pane for the chart's areas and text elements (M105, D-122): Chart
// Area and Plot Area (fill and border), Chart Title and Axis Title (the text,
// the title overlaid), Legend (where it sits), Data Table (legend keys) and
// Gridlines (shown or not). Every row writes through `edited`.
Tk.Flex {
    id: page

    property var form: ({})
    signal edited(var change)
    readonly property string kind: form.kind || ""

    direction: Tk.Flex.Column
    gap: Tk.Theme.space.sm

    ChartFillEditor {
        visible: page.kind === "chartArea" || page.kind === "plotArea"
        form: page.form
        withLine: page.kind === "chartArea"
        onEdited: function(change) { page.edited(change) }
    }
    Tk.PropertyRow {
        visible: page.kind === "title" || page.kind === "axisTitle"
        label: qsTr("Text")
        Tk.TextField {
            objectName: "chartTitleText"
            text: page.form.text || ""
            onAccepted: page.edited({ text: text })
            onEditingFinished: if (text !== (page.form.text || "")) page.edited({ text: text })
        }
    }
    Tk.CheckBox {
        objectName: "chartTitleOverlay"
        visible: page.kind === "title"
        text: qsTr("Show the title without resizing the plot area")
        checked: page.form.overlay === true
        onToggled: page.edited({ overlay: checked })
    }
    Tk.PropertyRow {
        visible: page.kind === "legend"
        label: qsTr("Position")
        Tk.ComboBox {
            objectName: "chartLegendPosition"
            readonly property var values: ["none", "r", "t", "l", "b", "tr"]
            model: [qsTr("None"), qsTr("Right"), qsTr("Top"), qsTr("Left"), qsTr("Bottom"), qsTr("Top Right")]
            currentIndex: values.indexOf(page.form.position)
            onActivated: function(i) { page.edited({ position: values[i] }) }
        }
    }
    Tk.CheckBox {
        objectName: "chartLegendOverlay"
        visible: page.kind === "legend"
        text: qsTr("Show the legend without overlapping the chart")
        checked: page.form.overlay !== true
        onToggled: page.edited({ overlay: !checked })
    }
    Tk.CheckBox {
        objectName: "chartTableKeys"
        visible: page.kind === "dataTable"
        text: qsTr("Show legend keys")
        checked: page.form.legendKeys === true
        onToggled: page.edited({ legendKeys: checked })
    }
    Tk.CheckBox {
        objectName: "chartGridVisible"
        visible: page.kind === "grid"
        text: qsTr("Show these gridlines")
        checked: page.form.visible === true
        onToggled: page.edited({ visible: checked })
    }
}
