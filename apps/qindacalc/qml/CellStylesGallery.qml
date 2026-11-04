// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Home ▸ Styles ▸ Cell Styles (M107, D-124): Excel's gallery — Custom, Good,
// Bad and Neutral, Data and Model, Titles and Headings, Themed Cell Styles,
// Number Format — each tile a live preview of the style's own font, fill and
// lines. A click applies the style to the selection; a right click selects it
// for Modify…, Duplicate and Delete (the row under the gallery); New Cell
// Style… and Merge Styles… are the buttons below.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    readonly property var styles: dialog.host.formatCells.cellStyles
    property var sections: []
    property string selectedName: ""
    property string note: ""
    signal modifyRequested(string name)
    signal newRequested()
    signal mergeRequested()

    objectName: "cellStylesGallery"
    title: qsTr("Cell Styles")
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
                id: gallery
                objectName: "cellStylesGalleryTiles"
                width: parent.width
                sections: dialog.sections
                currentId: dialog.selectedName
                tileWidth: 112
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
                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: 2
                            color: tile.entry.fill && tile.entry.fill.length > 0 ? tile.entry.fill : "#ffffff"
                            border.width: 1
                            border.color: "#d8d8dc"
                            Rectangle { // the style's own lines
                                visible: tile.entry.top && tile.entry.top.style > 0
                                height: tile.entry.top && tile.entry.top.style > 2 ? 2 : 1
                                width: parent.width
                                color: tile.entry.top ? tile.entry.top.color : "transparent"
                            }
                            Rectangle {
                                visible: tile.entry.bottom && tile.entry.bottom.style > 0
                                height: tile.entry.bottom && (tile.entry.bottom.style === 5 || tile.entry.bottom.style === 6 || tile.entry.bottom.style === 2) ? 3 : 1
                                width: parent.width
                                anchors.bottom: parent.bottom
                                color: tile.entry.bottom ? tile.entry.bottom.color : "transparent"
                            }
                            Rectangle {
                                visible: tile.entry.left && tile.entry.left.style > 0
                                width: 1
                                height: parent.height
                                color: tile.entry.left ? tile.entry.left.color : "transparent"
                            }
                            Rectangle {
                                visible: tile.entry.right && tile.entry.right.style > 0
                                width: 1
                                height: parent.height
                                anchors.right: parent.right
                                color: tile.entry.right ? tile.entry.right.color : "transparent"
                            }
                            Text {
                                anchors.centerIn: parent
                                width: parent.width - 6
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                                text: tile.entry.label || ""
                                color: tile.entry.ink && tile.entry.ink.length > 0 ? tile.entry.ink : "#202028"
                                font.bold: tile.entry.bold === true
                                font.italic: tile.entry.italic === true
                                font.underline: tile.entry.underline === true
                                font.pixelSize: Math.max(8, Math.min(15, tile.entry.size > 0 ? tile.entry.size : 11))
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
            Tk.Caption { text: dialog.selectedName.length > 0 ? qsTr("Selected: %1").arg(dialog.selectedName) : qsTr("Click a style to apply it; right click to select one.") }
            Tk.Button {
                objectName: "cellStyleModify"
                text: qsTr("Modify…")
                enabled: dialog.selectedName.length > 0
                onClicked: dialog.modifyRequested(dialog.selectedName)
            }
            Tk.Button {
                objectName: "cellStyleDuplicate"
                text: qsTr("Duplicate")
                enabled: dialog.selectedName.length > 0
                onClicked: {
                    const copy = dialog.styles.duplicate(dialog.selectedName)
                    dialog.load()
                    if (copy.length > 0) dialog.selectedName = copy
                }
            }
            Tk.Button {
                objectName: "cellStyleDelete"
                text: qsTr("Delete")
                enabled: dialog.selectedName.length > 0 && dialog.selectedName !== "Normal"
                onClicked: {
                    dialog.styles.remove(dialog.selectedName)
                    dialog.load()
                }
            }
            Tk.Button { objectName: "cellStyleNew"; text: qsTr("New Cell Style…"); onClicked: dialog.newRequested() }
            Tk.Button { objectName: "cellStyleMerge"; text: qsTr("Merge Styles…"); onClicked: dialog.mergeRequested() }
        }
        Tk.Notice {
            objectName: "cellStylesNote"
            visible: dialog.note.length > 0
            variant: "danger"
            text: dialog.note
        }
    }
}
