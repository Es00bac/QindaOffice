// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Formulas ▸ Watch Window (M104, D-121): a window of its own, as Excel's
// toolbar, listing the cells being watched — Book, Sheet, Name, Cell, Value
// and Formula — whose values follow every recalculation. Add Watch… takes the
// cells (the window's AddWatch dialog, CalcFormulaDialogs.qml), Delete Watch
// removes the selected one, and a double click goes to its cell. The watches
// are the sheets' <cellWatches>: they are saved with the workbook.
//
// AGENT-NOTE: like the chart windows and View ▸ New Window it is sized once,
// before it is shown, and never resized from the app (ADR-0117); it is
// hidden, not destroyed, when it is closed, so its place is kept.
Window {
    id: win

    required property CalcHost host
    property Window parentWindow: null
    property int selected: -1

    signal addRequested()

    objectName: "watchWindow"
    title: qsTr("Watch Window")
    width: 720
    height: 300
    flags: Qt.Tool
    transientParent: win.parentWindow
    color: Tk.Theme.color.surface
    onClosing: function(close) { close.accepted = false; win.hide() }

    Tk.Flex {
        anchors.fill: parent
        direction: Tk.Flex.Column
        gap: 0
        Tk.Box {
            objectName: "watchBar"
            color: Tk.Theme.color.panel
            padding: Tk.Theme.space.xs
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.xs
                align: Tk.Flex.Center
                Tk.Button { objectName: "watchAdd"; small: true; iconName: "plus"; text: qsTr("Add Watch…"); onClicked: win.addRequested() }
                Tk.Button {
                    objectName: "watchDelete"; small: true; iconName: "trash-2"; text: qsTr("Delete Watch")
                    available: win.selected >= 0 && win.selected < win.host.formulas.watches.length
                    onClicked: { win.host.formulas.deleteWatch(win.selected); win.selected = -1 }
                }
            }
        }
        Tk.DataTable {
            objectName: "watchTable"
            Tk.Flex.grow: 1
            Tk.Flex.basis: 0
            Tk.Flex.minHeight: 0
            model: win.host.formulas.watches
            currentIndex: win.selected
            alternatingRows: true
            emptyText: qsTr("Nothing is being watched. Choose Add Watch to watch cells.")
            onActivated: function(index) { win.selected = index; win.host.formulas.goToWatch(index) }
            columns: [
                Tk.TableColumn { key: "book"; title: qsTr("Book"); width: Tk.Theme.size.tableColumn },
                Tk.TableColumn { key: "sheet"; title: qsTr("Sheet"); width: Tk.Theme.size.tableColumn },
                Tk.TableColumn { key: "name"; title: qsTr("Name"); width: Tk.Theme.size.tableColumn },
                Tk.TableColumn { key: "cell"; title: qsTr("Cell"); width: Tk.Theme.size.tableColumn * 0.8; mono: true },
                Tk.TableColumn { key: "value"; title: qsTr("Value"); width: Tk.Theme.size.tableColumn; mono: true; align: Qt.AlignRight },
                Tk.TableColumn { key: "formula"; title: qsTr("Formula"); flex: 1; mono: true }
            ]
        }
    }
}
