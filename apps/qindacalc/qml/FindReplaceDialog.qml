// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Find and Replace (Ctrl+F, Ctrl+H; M106, D-123), with Excel's options: Within
// Sheet or Workbook, Search By Rows or By Columns, Look in Formulas / Values /
// Notes, Match case, Match entire cell contents, the wildcards ? * ~, and
// Format… for what to find and what to replace with. Find All lists what it
// found (Book, Sheet, Name, Cell, Value, Formula); picking a result goes to
// its cell. Replace All is one undo step and says how many it made. The
// dialog stays beside the grid (it is not modal) so the cells it finds show.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property bool replaceMode: false
    property var findFormat: ({})
    property var replaceFormat: ({})
    property var results: []
    property int selected: -1
    property string message: ""
    signal formatRequested(bool forReplace, var current)

    readonly property bool hasFormat: Object.keys(dialog.findFormat).length > 0
    readonly property var columns: [
        { title: qsTr("Book"), key: "book", width: 90 }, { title: qsTr("Sheet"), key: "sheetName", width: 70 },
        { title: qsTr("Name"), key: "name", width: 60 }, { title: qsTr("Cell"), key: "cell", width: 56 },
        { title: qsTr("Value"), key: "value", width: 90 }, { title: qsTr("Formula"), key: "formula", width: 120 }]

    function options() {
        const o = {
            what: findWhat.text, matchCase: matchCase.checked, entireCell: entireCell.checked,
            lookIn: lookIn.currentIndex, byRows: search.currentIndex === 0, workbook: within.currentIndex === 1,
            format: dialog.findFormat }
        if (dialog.replaceMode && Object.keys(dialog.replaceFormat).length > 0) o.replaceFormat = dialog.replaceFormat
        return o
    }
    function open_(replace) {
        dialog.replaceMode = replace
        const last = dialog.host.editing.findState()
        if (last.what !== undefined && findWhat.text.length === 0) findWhat.text = last.what
        dialog.message = ""
        dialog.open()
        findWhat.forceActiveFocus(Qt.TabFocusReason)
    }
    function findAll() {
        dialog.results = dialog.host.editing.findAllWith(dialog.options())
        dialog.selected = -1
        dialog.message = dialog.results.length === 1 ? qsTr("1 cell found") : qsTr("%1 cells found").arg(dialog.results.length)
    }
    function replaceAll() {
        const n = dialog.host.editing.replaceAllWith(dialog.options(), replaceWith.text)
        dialog.message = qsTr("%1 replacement(s) made").arg(n)
        dialog.results = []
    }

    objectName: "findReplaceDialog"
    title: dialog.replaceMode ? qsTr("Find and Replace") : qsTr("Find")
    modal: false
    dim: false
    anchors.centerIn: null
    x: parent ? Math.max(0, parent.width - width - 24) : 0
    y: parent ? Math.round(parent.height * 0.17) : 0
    dialogWidth: 560
    primaryText: qsTr("Close")
    secondaryText: ""

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Segmented {
            objectName: "findMode"
            small: true
            model: [qsTr("Find"), qsTr("Replace")]
            currentIndex: dialog.replaceMode ? 1 : 0
            onActivated: function(index) { dialog.replaceMode = index === 1 }
        }
        Tk.PropertyRow {
            label: qsTr("Find what")
            Tk.TextField {
                id: findWhat
                objectName: "findWhat"
                width: Tk.Theme.size.fieldWidth * 2
                onAccepted: dialog.host.editing.findNextWith(dialog.options(), true)
            }
        }
        Tk.PropertyRow {
            visible: dialog.replaceMode
            label: qsTr("Replace with")
            Tk.TextField { id: replaceWith; objectName: "findReplaceWith"; width: Tk.Theme.size.fieldWidth * 2 }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.sm
            Tk.ComboBox { id: within; objectName: "findWithin"; small: true; implicitWidth: 120; model: [qsTr("Within: Sheet"), qsTr("Within: Workbook")] }
            Tk.ComboBox { id: search; objectName: "findSearch"; small: true; implicitWidth: 130; model: [qsTr("Search: By Rows"), qsTr("Search: By Columns")] }
            Tk.ComboBox { id: lookIn; objectName: "findLookIn"; small: true; implicitWidth: 140; model: [qsTr("Look in: Formulas"), qsTr("Look in: Values"), qsTr("Look in: Notes")] }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.md
            Tk.CheckBox { id: matchCase; objectName: "findMatchCase"; text: qsTr("Match case") }
            Tk.CheckBox { id: entireCell; objectName: "findEntireCell"; text: qsTr("Match entire cell contents") }
            Tk.Button {
                objectName: "findFormatButton"
                small: true
                text: dialog.hasFormat ? qsTr("Format… (set)") : qsTr("Format…")
                onClicked: dialog.formatRequested(false, dialog.findFormat)
            }
            Tk.Button {
                objectName: "findReplaceFormatButton"
                small: true
                visible: dialog.replaceMode
                text: Object.keys(dialog.replaceFormat).length > 0 ? qsTr("Replace Format… (set)") : qsTr("Replace Format…")
                onClicked: dialog.formatRequested(true, dialog.replaceFormat)
            }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            Tk.Button { objectName: "findAllButton"; small: true; text: qsTr("Find All"); onClicked: dialog.findAll() }
            Tk.Button { objectName: "findNextButton"; small: true; text: qsTr("Find Next"); onClicked: dialog.host.editing.findNextWith(dialog.options(), true) }
            Tk.Button { objectName: "findPreviousButton"; small: true; text: qsTr("Find Previous"); onClicked: dialog.host.editing.findNextWith(dialog.options(), false) }
            Tk.Button {
                objectName: "findReplaceButton"; small: true; visible: dialog.replaceMode; text: qsTr("Replace")
                onClicked: dialog.host.editing.replaceNext(dialog.options(), replaceWith.text)
            }
            Tk.Button { objectName: "findReplaceAllButton"; small: true; visible: dialog.replaceMode; text: qsTr("Replace All"); onClicked: dialog.replaceAll() }
            Tk.Button {
                objectName: "findSelectAllButton"; small: true; visible: dialog.results.length > 0; text: qsTr("Select All Results")
                onClicked: dialog.host.editing.selectHits(dialog.results)
            }
        }
        Tk.Caption { objectName: "findMessage"; visible: dialog.message.length > 0; text: dialog.message }
        // The results of Find All: Book, Sheet, Name, Cell, Value, Formula. A column's width is its
        // flex basis, the same in the heading and in every row.
        Tk.Flex {
            visible: dialog.results.length > 0
            direction: Tk.Flex.Column
            gap: 0
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.xs
                Repeater {
                    model: dialog.columns
                    Tk.Caption {
                        required property var modelData
                        Tk.Flex.basis: modelData.width
                        Tk.Flex.grow: 0
                        text: modelData.title
                        font.bold: true
                        elide: Text.ElideRight
                    }
                }
            }
            Tk.Scroll {
                objectName: "findResults"
                implicitHeight: Math.min(dialog.results.length, 7) * Tk.Theme.size.controlSm
                Tk.Flex {
                    direction: Tk.Flex.Column
                    gap: 0
                    Repeater {
                        model: dialog.results
                        Rectangle {
                            id: row
                            required property var modelData
                            required property int index
                            objectName: "findResult_" + index
                            implicitWidth: 470
                            implicitHeight: Tk.Theme.size.controlSm
                            color: dialog.selected === index ? Tk.Theme.color.selection
                                                              : (hover.hovered ? Tk.Theme.color.hover : "transparent")
                            Tk.Flex {
                                anchors.fill: parent
                                direction: Tk.Flex.Row
                                align: Tk.Flex.Center
                                gap: Tk.Theme.space.xs
                                Repeater {
                                    model: dialog.columns
                                    Tk.Caption {
                                        required property var modelData
                                        Tk.Flex.basis: modelData.width
                                        Tk.Flex.grow: 0
                                        text: String(row.modelData[modelData.key])
                                        elide: Text.ElideRight
                                    }
                                }
                            }
                            HoverHandler { id: hover }
                            TapHandler {
                                onTapped: {
                                    dialog.selected = row.index
                                    dialog.host.editing.showHit(row.modelData.sheet, row.modelData.row, row.modelData.col)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
