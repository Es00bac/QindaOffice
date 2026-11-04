// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs as Dialogs
import QindaTK as Tk
import QindaOffice.Calc

// The Data-tab dialogs of M108 (D-125) and the host requests that open them:
// Sort (with its Options and Custom List), the Custom AutoFilter and Top 10
// dialogs the dropdown asks for, and — as the lane's later tools land —
// Advanced Filter, Subtotal, Outline Settings, Forecast Sheet and Data
// Analysis (the tool list, then the tool's own dialog), From Text/CSV (the
// file dialog, then the preview) and Connections (with Properties).
// AGENT-GUARD: a QtObject, not an Item — the window seats ONE content child
// (Tk.AppWindow); the dialogs reach the window's overlay through hostItem.
QtObject {
    id: root

    required property CalcHost host
    property Item hostItem: null

    // The Text / Number / Date Filters menus ask for these.
    function openFilterDialog(kind, column, preset) {
        if (kind === "top10") {
            root.top10.load(column)
            root.top10.open()
        } else {
            root.customFilter.load(column, kind === "between" ? -1 : preset)
            root.customFilter.open()
        }
    }

    property SortDialog sort: SortDialog {
        host: root.host
        hostItem: root.hostItem
        onOptionsRequested: { root.sortOptions.load(); root.sortOptions.open() }
        onCustomListRequested: function(level) { root.sortList.load(level); root.sortList.open() }
    }
    property SortOptionsDialog sortOptions: SortOptionsDialog { sort: root.sort; hostItem: root.hostItem }
    property SortListDialog sortList: SortListDialog { sort: root.sort; hostItem: root.hostItem }
    property CustomFilterDialog customFilter: CustomFilterDialog { host: root.host; hostItem: root.hostItem }
    property Top10FilterDialog top10: Top10FilterDialog { host: root.host; hostItem: root.hostItem }
    property AdvancedFilterDialog advanced: AdvancedFilterDialog { host: root.host; hostItem: root.hostItem }
    property SubtotalDialog subtotal: SubtotalDialog { host: root.host; hostItem: root.hostItem }
    property OutlineSettingsDialog outlineSettings: OutlineSettingsDialog { host: root.host; hostItem: root.hostItem }
    property ForecastDialog forecast: ForecastDialog { host: root.host; hostItem: root.hostItem }
    property DataAnalysisParamsDialog toolParams: DataAnalysisParamsDialog { host: root.host; hostItem: root.hostItem }
    property TextImportDialog textImport: TextImportDialog { host: root.host; hostItem: root.hostItem }
    property ConnectionPropertiesDialog connectionProperties: ConnectionPropertiesDialog { host: root.host; hostItem: root.hostItem }
    property ConnectionsDialog connections: ConnectionsDialog {
        host: root.host
        hostItem: root.hostItem
        onPropertiesRequested: function(id) { root.connectionProperties.load(id); root.connectionProperties.open() }
    }
    // The owner chooses the file; only then is it read (CalcQueries::openFile).
    property Dialogs.FileDialog textFile: Dialogs.FileDialog {
        objectName: "textImportFileDialog"
        title: qsTr("From Text/CSV")
        nameFilters: [qsTr("Text files (*.csv *.tsv *.txt *.tab *.prn)"), qsTr("All files (*)")]
        onAccepted: root.textImport.loadFile(selectedFile)
    }
    property DataAnalysisDialog dataAnalysis: DataAnalysisDialog {
        host: root.host
        hostItem: root.hostItem
        onToolChosen: function(tool) { root.toolParams.load(tool); root.toolParams.open() }
    }

    property Connections requests: Connections {
        target: root.host
        function onSortDialogRequested() { root.sort.load(); root.sort.open() }
        function onAdvancedFilterRequested() { root.advanced.load(); root.advanced.open() }
        function onSubtotalRequested() { root.subtotal.load(); root.subtotal.open() }
        function onOutlineSettingsRequested() { root.outlineSettings.load(); root.outlineSettings.open() }
    }
    property Connections queryRequests: Connections {
        target: root.host.queries
        function onTextImportRequested() { root.textFile.open() }
        function onConnectionsRequested() { root.connections.load(); root.connections.open() }
    }
    property Connections analysisRequests: Connections {
        target: root.host.analysis
        function onForecastRequested() { root.forecast.load(); root.forecast.open() }
        function onDataAnalysisRequested() { root.dataAnalysis.load(); root.dataAnalysis.open() }
    }
}
