// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Data ▸ Data Analysis (M108, D-125): the Analysis ToolPak's list. Choosing
// a tool and OK opens that tool's dialog (DataAnalysisParamsDialog.qml).
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property int chosen: 0
    readonly property var names: dialog.host.analysis.toolNames()

    // The tool picked; CalcDataDialogs.qml opens its dialog.
    signal toolChosen(int tool)

    objectName: "dataAnalysisDialog"
    title: qsTr("Data Analysis")
    subtitle: qsTr("Analysis Tools")
    primaryText: qsTr("OK")
    onAccepted: dialog.toolChosen(dialog.chosen)

    function load() { dialog.chosen = 0 }

    Tk.Scroll {
        implicitHeight: Tk.Theme.size.row * 9
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: 0
            Repeater {
                model: dialog.names
                Tk.ListRow {
                    required property string modelData
                    required property int index
                    objectName: "dataAnalysisTool_" + index
                    text: modelData
                    selected: dialog.chosen === index
                    onClicked: dialog.chosen = index
                    onDoubleClicked: { dialog.chosen = index; dialog.accept() }
                }
            }
        }
    }
}
