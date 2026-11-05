// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaOffice.Calc
QtObject {
    id: root
    required property CalcHost host
    property Item hostItem: null
    property SelectorInsertDialog insert: SelectorInsertDialog { host: root.host; hostItem: root.hostItem }
    property SelectorSettingsDialog settings: SelectorSettingsDialog { host: root.host; hostItem: root.hostItem }
    property SelectorConnectionsDialog connections: SelectorConnectionsDialog { host: root.host; hostItem: root.hostItem }
    property Connections requests: Connections {
        target: root.host.selectorTools
        function onInsertRequested(timeline) { root.insert.load(timeline); root.insert.open() }
        function onSettingsRequested() { root.settings.load(); root.settings.open() }
        function onConnectionsRequested() { root.connections.load(); root.connections.open() }
    }
}
