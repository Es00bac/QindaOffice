// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// The chart dialogs (M105, D-122) and the requests that open them: Insert ▸
// Chart (the host's chartDialogRequested), and the Chart Design commands'
// Select Data, Change Chart Type and Move Chart (CalcCharts' requests). The
// Format pane is a dock panel of the window (ChartFormatPane.qml).
// AGENT-GUARD: a QtObject, not an Item — the window seats ONE content child
// (Tk.AppWindow); the dialogs reach the window's overlay through hostItem.
QtObject {
    id: root

    required property CalcHost host
    property Item hostItem: null

    property ChartDialog insert: ChartDialog { host: root.host; hostItem: root.hostItem }
    property ChartSelectDataDialog selectData: ChartSelectDataDialog { host: root.host; hostItem: root.hostItem }
    property ChartTypeDialog changeType: ChartTypeDialog { host: root.host; hostItem: root.hostItem }
    property ChartMoveDialog move: ChartMoveDialog { host: root.host; hostItem: root.hostItem }

    property Connections hostRequests: Connections {
        target: root.host
        function onChartDialogRequested(initialRange) { root.insert.load(initialRange); root.insert.open() }
    }
    property Connections chartRequests: Connections {
        target: root.host.chartTools
        function onSelectDataRequested() { root.selectData.load(); root.selectData.open() }
        function onChangeTypeRequested() { root.changeType.load(); root.changeType.open() }
        function onMoveRequested() { root.move.load(); root.move.open() }
    }
}
