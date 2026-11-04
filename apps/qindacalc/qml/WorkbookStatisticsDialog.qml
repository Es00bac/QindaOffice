// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

Tk.Dialog {
    id: dialog
    required property CalcHost host
    property var state: ({})
    objectName: "workbookStatisticsDialog"
    title: qsTr("Workbook Statistics")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.5
    primaryText: qsTr("Close")
    secondaryText: ""
    function load() { state = host.review.statisticsState(-1) }
    function refresh() { if (visible) state = host.review.statisticsState(state.sheet) }
    Connections {
        target: dialog.host.review
        function onStatisticsChanged() { dialog.refresh() }
    }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.PropertyRow {
            label: qsTr("Worksheet")
            Tk.ComboBox {
                objectName: "statisticsSheet"
                model: dialog.state.sheets || []
                textRole: "label"
                currentIndex: dialog.state.sheet === undefined ? -1 : dialog.state.sheet
                onActivated: function(index) { dialog.state = dialog.host.review.statisticsState(index) }
            }
        }
        Tk.Scroll {
            objectName: "statisticsScroll"
            implicitHeight: Math.min(Tk.Theme.size.row * 14, contents.implicitHeight)
            Tk.Flex {
                id: contents
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.sm
                Tk.Grid {
                    columns: "2fr 1fr 1fr"
                    gap: Tk.Theme.space.sm
                    Tk.Label { text: qsTr("Statistic"); font.bold: true }
                    Tk.Label { text: qsTr("Sheet"); font.bold: true }
                    Tk.Label { text: qsTr("Workbook"); font.bold: true }
                }
                Repeater {
                    model: dialog.state.rows || []
                    Tk.Grid {
                        id: statistic
                        required property var modelData
                        objectName: "statistic_" + modelData.key
                        columns: "2fr 1fr 1fr"
                        gap: Tk.Theme.space.sm
                        Tk.Label { text: statistic.modelData.label; textFormat: Text.PlainText; wrapMode: Text.Wrap }
                        Tk.Label { objectName: "statisticSheet_" + statistic.modelData.key; text: statistic.modelData.sheet; textFormat: Text.PlainText; wrapMode: Text.Wrap }
                        Tk.Label { objectName: "statisticWorkbook_" + statistic.modelData.key; text: statistic.modelData.workbook; textFormat: Text.PlainText; wrapMode: Text.Wrap }
                    }
                }
                Tk.Label {
                    objectName: "statisticsDefinition"
                    text: qsTr("Last cell includes data, explicit formatting, merged cells, tables and PivotTable extents. Comments count conversations; replies are excluded. Objects count groups once; image and chart counts include group members. All sheets, including hidden and chart sheets, contribute to workbook totals.")
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: Tk.Theme.color.textMuted
                }
                Tk.Label {
                    text: qsTr("Data connections exclude external workbook links. Macros count public Subs without required arguments, as in the Macros dialog. No code is run.")
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: Tk.Theme.color.textMuted
                }
                Repeater {
                    model: dialog.state.warnings || []
                    Tk.Notice {
                        required property string modelData
                        text: modelData
                        variant: "warning"
                    }
                }
            }
        }
    }
}
