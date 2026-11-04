// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Data ▸ Queries & Connections ▸ Connections (M108, D-125), Excel's Workbook
// Connections: the text queries behind this workbook's tables — name, file,
// the table they fill and how the last refresh went — with Refresh, Refresh
// All, Properties… (refresh on open, every N minutes) and Remove (the
// connection goes; the table and its data stay). A refresh reads the file
// again, as the owner's action, in one undo step.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var rows: []
    property int selected: -1
    property string note: ""
    property string noteVariant: "info"
    readonly property var current: dialog.selected >= 0 && dialog.selected < dialog.rows.length ? dialog.rows[dialog.selected] : null

    // Properties… is a dialog of its own (CalcDataDialogs.qml).
    signal propertiesRequested(int id)

    objectName: "connectionsDialog"
    title: qsTr("Workbook Connections")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.5
    primaryText: qsTr("Close")
    secondaryText: ""

    function load() {
        dialog.rows = dialog.host.queries.connections()
        dialog.selected = dialog.rows.length > 0 ? Math.min(Math.max(0, dialog.selected), dialog.rows.length - 1) : -1
        dialog.note = ""
    }
    function refreshList() {
        if (!dialog.visible) return
        dialog.rows = dialog.host.queries.connections()
        if (dialog.selected >= dialog.rows.length) dialog.selected = dialog.rows.length - 1
    }
    function report(problem, done) {
        dialog.refreshList()
        dialog.note = problem.length > 0 ? problem : done
        dialog.noteVariant = problem.length > 0 ? "warning" : "success"
    }

    Connections { target: dialog.host.queries; function onQueriesChanged() { dialog.refreshList() } }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.SectionHeader { title: qsTr("Connections in this workbook"); count: String(dialog.rows.length) }
        Tk.Scroll {
            objectName: "connectionsList"
            implicitHeight: Tk.Theme.size.row * 5
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: 0
                Repeater {
                    model: dialog.rows
                    Tk.ListRow {
                        required property var modelData
                        required property int index
                        objectName: "connection_" + index
                        text: modelData.name
                        secondaryText: modelData.table.length > 0 ? modelData.table + " · " + modelData.status : modelData.status
                        selected: dialog.selected === index
                        onClicked: dialog.selected = index
                    }
                }
                Tk.Caption {
                    visible: dialog.rows.length === 0
                    muted: true
                    text: qsTr("This workbook has no connections. Data ▸ From Text/CSV makes one.")
                }
            }
        }
        Tk.KeyValue { objectName: "connectionFile"; key: qsTr("File"); mono: false; value: dialog.current ? dialog.current.file : "" }
        Tk.KeyValue {
            objectName: "connectionTable"; key: qsTr("Table"); mono: false
            value: dialog.current ? (dialog.current.table.length > 0 ? qsTr("%1 on %2, %n row(s)", "", dialog.current.rows).arg(dialog.current.table).arg(dialog.current.sheet) : qsTr("none")) : ""
        }
        Tk.KeyValue { objectName: "connectionStatus"; key: qsTr("Last refresh"); mono: false; value: dialog.current ? dialog.current.status : "" }
        Tk.KeyValue {
            objectName: "connectionAuto"; key: qsTr("Refreshes"); mono: false
            visible: dialog.current !== null
            value: dialog.current ? (dialog.current.refreshOnOpen || dialog.current.minutes > 0
                                     ? [dialog.current.refreshOnOpen ? qsTr("when the file opens") : "",
                                        dialog.current.minutes > 0 ? qsTr("every %n minute(s)", "", dialog.current.minutes) : ""].filter(function(s) { return s.length > 0 }).join(qsTr(", "))
                                     : qsTr("only when you ask")) : ""
        }
        Tk.Notice { objectName: "connectionsNote"; visible: dialog.note.length > 0; variant: dialog.noteVariant; text: dialog.note }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            wrap: Tk.Flex.Wrap
            Tk.Button {
                objectName: "connectionRefresh"; small: true; iconName: "refresh-ccw"; text: qsTr("Refresh")
                available: dialog.current !== null
                onClicked: dialog.report(dialog.host.queries.refresh(dialog.current.id), qsTr("The data was refreshed."))
            }
            Tk.Button {
                objectName: "connectionRefreshAll"; small: true; iconName: "refresh-cw"; text: qsTr("Refresh All")
                available: dialog.rows.length > 0
                onClicked: dialog.report(dialog.host.queries.refreshAll(), qsTr("All the data was refreshed."))
            }
            Tk.Button {
                objectName: "connectionProperties"; small: true; iconName: "settings-2"; text: qsTr("Properties…")
                available: dialog.current !== null
                onClicked: dialog.propertiesRequested(dialog.current.id)
            }
            Tk.Button {
                objectName: "connectionRemove"; small: true; iconName: "trash-2"; text: qsTr("Remove")
                available: dialog.current !== null
                onClicked: { dialog.host.queries.remove(dialog.current.id); dialog.report("", qsTr("The connection was removed; the table keeps its data.")) }
            }
        }
    }
}
