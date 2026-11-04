// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Home ▸ Fill ▸ Series… (M106, D-123): Series in Rows or Columns, the Type
// (Linear, Growth, Date, AutoFill), the Date unit (Day, Weekday, Month, Year),
// Trend, the Step value and the Stop value. A single cell needs a Stop value.
// One undo step; what cannot be done is said in the status bar.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var state: ({})
    property bool byRows: false
    property int type: 0
    property int unit: 0
    property bool trend: false

    readonly property var typeLabels: [qsTr("Linear"), qsTr("Growth"), qsTr("Date"), qsTr("AutoFill")]
    readonly property var unitLabels: [qsTr("Day"), qsTr("Weekday"), qsTr("Month"), qsTr("Year")]
    // The trend needs starting values; AutoFill and the date units do not use a trend.
    readonly property bool trendApplies: dialog.type === 0 || dialog.type === 1

    objectName: "fillSeriesDialog"
    title: qsTr("Series")
    subtitle: dialog.state.single === true ? qsTr("One cell: give a Stop value") : ""
    dialogWidth: Tk.Theme.size.dialogWidth + 60
    primaryText: qsTr("OK")

    function load() {
        dialog.state = dialog.host.editing.seriesState()
        dialog.byRows = dialog.state.byRows === true
        dialog.type = 0
        dialog.unit = 0
        dialog.trend = false
        stepField.text = "1"
        stopField.text = ""
    }
    onAccepted: dialog.host.editing.applySeries({
        byRows: dialog.byRows, type: dialog.type, unit: dialog.unit,
        trend: dialog.trend && dialog.trendApplies, step: stepField.text, stop: stopField.text })

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.lg
            Tk.Flex {
                Tk.Flex.grow: 1
                direction: Tk.Flex.Column
                gap: 0
                Tk.SectionHeader { title: qsTr("Series in") }
                // AGENT-NOTE: radio buttons are exclusive among the children of one parent, so
                // each of Excel's two groups sits in a Flex of its own.
                Tk.Flex {
                    direction: Tk.Flex.Column
                    gap: 0
                    Tk.RadioButton {
                        objectName: "fillSeriesRows"; text: qsTr("Rows"); small: true
                        checked: dialog.byRows
                        onToggled: if (checked) dialog.byRows = true
                    }
                    Tk.RadioButton {
                        objectName: "fillSeriesColumns"; text: qsTr("Columns"); small: true
                        checked: !dialog.byRows
                        onToggled: if (checked) dialog.byRows = false
                    }
                }
                Tk.SectionHeader { title: qsTr("Type") }
                Tk.Flex {
                    direction: Tk.Flex.Column
                    gap: 0
                    Repeater {
                        model: dialog.typeLabels
                        Tk.RadioButton {
                            required property string modelData
                            required property int index
                            objectName: "fillSeriesType_" + index
                            text: modelData
                            small: true
                            checked: dialog.type === index
                            onToggled: if (checked) dialog.type = index
                        }
                    }
                }
            }
            Tk.Flex {
                Tk.Flex.grow: 1
                direction: Tk.Flex.Column
                gap: 0
                Tk.SectionHeader { title: qsTr("Date unit") }
                Repeater {
                    model: dialog.unitLabels
                    Tk.RadioButton {
                        required property string modelData
                        required property int index
                        objectName: "fillSeriesUnit_" + index
                        text: modelData
                        small: true
                        enabled: dialog.type === 2
                        checked: dialog.unit === index
                        onToggled: if (checked) dialog.unit = index
                    }
                }
                Tk.Spacer { }
                Tk.CheckBox {
                    objectName: "fillSeriesTrend"
                    text: qsTr("Trend")
                    enabled: dialog.trendApplies
                    checked: dialog.trend
                    onToggled: dialog.trend = checked
                }
            }
        }
        Tk.PropertyRow {
            label: qsTr("Step value")
            Tk.TextField { id: stepField; objectName: "fillSeriesStep"; enabled: !(dialog.trend && dialog.trendApplies); width: Tk.Theme.size.fieldWidth }
        }
        Tk.PropertyRow {
            label: qsTr("Stop value")
            Tk.TextField { id: stopField; objectName: "fillSeriesStop"; enabled: !(dialog.trend && dialog.trendApplies); width: Tk.Theme.size.fieldWidth }
        }
    }
}
