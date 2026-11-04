// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Home ▸ Format as Table and Table Design ▸ Table Styles (M107, D-124): the
// workbook's own table styles (Custom) and Excel's sixty — Light 1–21, Medium
// 1–28, Dark 1–11 — each tile the table the style makes: a header and four
// rows of four columns drawn from the style's own element formats. A click
// restyles the table under the cursor, or turns the selected range into a
// table in that style; right click selects a custom style for Modify…,
// Duplicate and Delete; New Table Style… opens the element editor and Clear
// removes the style from the table.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    readonly property var styles: dialog.host.formatCells.tableStyles
    property var sections: []
    property string selectedName: ""
    property string current: ""
    property string note: ""
    readonly property bool customSelected: dialog.selectedName.length > 0
        && dialog.sections.length > 0 && dialog.sections[0].id === "Custom"
        && dialog.sections[0].items.some(function(item) { return item.id === dialog.selectedName })
    signal newRequested()
    signal modifyRequested(string name)

    objectName: "tableStylesGallery"
    title: qsTr("Table Styles")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.7
    primaryText: qsTr("Close")
    secondaryText: ""

    function load() {
        dialog.sections = dialog.styles.gallery()
        dialog.selectedName = ""
        dialog.note = ""
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Scroll {
            implicitHeight: 360
            Tk.SectionedGallery {
                objectName: "tableStylesGalleryTiles"
                width: parent.width
                sections: dialog.sections
                currentId: dialog.selectedName
                tileWidth: 104
                onActivated: function(id) {
                    const problem = dialog.styles.apply(id)
                    if (problem.length > 0) dialog.note = problem
                    else dialog.close()
                }
                preview: Component {
                    Item {
                        id: tile
                        property var entry: ({})
                        property bool selected: false
                        readonly property var cells: tile.entry.cells || []
                        Rectangle {
                            x: 4
                            y: 3
                            width: parent.width - 8
                            height: parent.height - 6
                            color: "#ffffff"
                            border.width: 1
                            border.color: "#d8d8dc"
                            Repeater {
                                model: tile.cells
                                Rectangle {
                                    required property var modelData
                                    required property int index
                                    readonly property real cw: (parent.width - 2) / 4
                                    readonly property real ch: (parent.height - 2) / 5
                                    x: 1 + (index % 4) * cw
                                    y: 1 + Math.floor(index / 4) * ch
                                    width: cw
                                    height: ch
                                    color: modelData.fill && modelData.fill.length > 0 ? modelData.fill : "transparent"
                                    Rectangle { // the cell's text, as a bar in its ink
                                        x: 3
                                        y: Math.round(parent.height / 2) - 1
                                        width: parent.width - 6
                                        height: modelData.bold ? 2 : 1
                                        color: modelData.ink && modelData.ink.length > 0 ? modelData.ink : "#404048"
                                        opacity: 0.8
                                    }
                                    Rectangle { visible: modelData.top.style > 0; width: parent.width; height: 1; color: modelData.top.color }
                                    Rectangle { visible: modelData.bottom.style > 0; y: parent.height - 1; width: parent.width; height: 1; color: modelData.bottom.color }
                                    Rectangle { visible: modelData.left.style > 0; width: 1; height: parent.height; color: modelData.left.color }
                                    Rectangle { visible: modelData.right.style > 0; x: parent.width - 1; width: 1; height: parent.height; color: modelData.right.color }
                                }
                            }
                            TapHandler {
                                acceptedButtons: Qt.RightButton
                                onTapped: dialog.selectedName = tile.entry.id
                            }
                        }
                    }
                }
            }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.sm
            align: Tk.Flex.Center
            wrap: Tk.Flex.Wrap
            Tk.Caption {
                text: dialog.selectedName.length > 0 ? qsTr("Selected: %1").arg(dialog.selectedName)
                                                     : qsTr("Click a style to apply it; right click a custom style to select it.")
            }
            Tk.Button {
                objectName: "tableStyleModify"
                text: qsTr("Modify…")
                enabled: dialog.customSelected
                onClicked: dialog.modifyRequested(dialog.selectedName)
            }
            Tk.Button {
                objectName: "tableStyleDuplicate"
                text: qsTr("Duplicate")
                enabled: dialog.customSelected
                onClicked: {
                    const copy = dialog.styles.duplicate(dialog.selectedName)
                    dialog.load()
                    if (copy.length > 0) dialog.selectedName = copy
                }
            }
            Tk.Button {
                objectName: "tableStyleDelete"
                text: qsTr("Delete")
                enabled: dialog.customSelected
                onClicked: {
                    dialog.styles.remove(dialog.selectedName)
                    dialog.load()
                }
            }
            Tk.Button { objectName: "tableStyleNew"; text: qsTr("New Table Style…"); onClicked: dialog.newRequested() }
            Tk.Button {
                objectName: "tableStyleClear"
                text: qsTr("Clear")
                onClicked: {
                    const problem = dialog.styles.clear()
                    if (problem.length > 0) dialog.note = problem
                    else dialog.close()
                }
            }
        }
        Tk.Notice {
            objectName: "tableStylesNote"
            visible: dialog.note.length > 0
            variant: "danger"
            text: dialog.note
        }
    }
}
