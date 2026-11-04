// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// New Table Style and Modify Table Style (M107, D-124): a name, the table's
// elements — Whole Table, the stripes, the first and last column, the header
// and total rows and their corner cells — each with a font, a fill and lines
// set through Format… (TableElementDialog), a preview of the table the style
// makes, and "Set as default table style for this document" (what Insert ▸
// Table and Ctrl+T use). A saved style is the workbook's own: it is written
// to the file as Excel writes custom table styles and keeps working when the
// file is opened there.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var info: ({ "name": "", "original": "", "makeDefault": false, "elements": [] })
    property string name: ""
    property bool makeDefault: false
    property string selectedType: ""
    property var preview: []
    property string error: ""
    property bool reopen: false
    // Format…: the window opens the element editor (CalcFormatDialogs).
    signal elementRequested(string type)
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    objectName: "tableStyleDialog"
    title: dialog.info.original.length > 0 ? qsTr("Modify Table Style") : qsTr("New Table Style")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.5
    primaryText: qsTr("OK")

    function load(styleName) {
        dialog.info = dialog.host.formatCells.tableStyles.begin(styleName)
        dialog.name = dialog.info.name
        dialog.makeDefault = dialog.info.makeDefault
        dialog.selectedType = dialog.info.elements.length > 0 ? dialog.info.elements[0].type : ""
        dialog.preview = dialog.host.formatCells.tableStyles.draftPreview()
        dialog.error = ""
    }
    // The element dialog saved `type`: it shows as formatted and the preview follows.
    function elementApplied(type) {
        dialog.info = Object.assign({}, dialog.info, { "elements": dialog.info.elements.map(function(entry) {
            return entry.type === type ? Object.assign({}, entry, { "set": true }) : entry
        }) })
        dialog.preview = dialog.host.formatCells.tableStyles.draftPreview()
    }
    onAccepted: {
        const problem = dialog.host.formatCells.tableStyles.save(dialog.name, dialog.makeDefault)
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.PropertyRow {
            label: qsTr("Name")
            Tk.TextField {
                objectName: "tableStyleName"
                text: dialog.name
                onTextEdited: dialog.name = text
            }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.lg
            Tk.Flex {
                Tk.Flex.grow: 1
                Tk.Flex.basis: 0
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.xs
                Tk.SectionHeader { title: qsTr("Table element") }
                Tk.Scroll {
                    implicitHeight: 200
                    Tk.Flex {
                        direction: Tk.Flex.Column
                        Repeater {
                            model: dialog.info.elements
                            Tk.ListRow {
                                required property var modelData
                                objectName: "tableElement_" + modelData.type
                                text: modelData.label
                                secondaryText: modelData.set ? qsTr("Formatted") : ""
                                selected: dialog.selectedType === modelData.type
                                onClicked: dialog.selectedType = modelData.type
                            }
                        }
                    }
                }
                Tk.Button {
                    objectName: "tableElementFormat"
                    text: qsTr("Format…")
                    enabled: dialog.selectedType.length > 0
                    onClicked: dialog.elementRequested(dialog.selectedType)
                }
            }
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.xs
                Tk.SectionHeader { title: qsTr("Preview") }
                Item {
                    objectName: "tableStylePreview"
                    implicitWidth: 168
                    implicitHeight: 120
                    Rectangle {
                        anchors.fill: parent
                        color: "#ffffff"
                        border.width: 1
                        border.color: "#d8d8dc"
                    }
                    Repeater {
                        model: dialog.preview
                        Rectangle {
                            required property var modelData
                            required property int index
                            x: 1 + (index % 4) * 41.5
                            y: 1 + Math.floor(index / 4) * 23.6
                            width: 41.5
                            height: 23.6
                            color: modelData.fill && modelData.fill.length > 0 ? modelData.fill : "transparent"
                            Rectangle {
                                x: 4
                                y: 11
                                width: parent.width - 8
                                height: modelData.bold ? 3 : 2
                                color: modelData.ink && modelData.ink.length > 0 ? modelData.ink : "#404048"
                                opacity: 0.8
                            }
                            Rectangle { visible: modelData.top.style > 0; width: parent.width; height: 1; color: modelData.top.color }
                            Rectangle { visible: modelData.bottom.style > 0; y: parent.height - 1; width: parent.width; height: 1; color: modelData.bottom.color }
                            Rectangle { visible: modelData.left.style > 0; width: 1; height: parent.height; color: modelData.left.color }
                            Rectangle { visible: modelData.right.style > 0; x: parent.width - 1; width: 1; height: parent.height; color: modelData.right.color }
                        }
                    }
                }
            }
        }
        Tk.CheckBox {
            objectName: "tableStyleDefault"
            text: qsTr("Set as default table style for this document")
            checked: dialog.makeDefault
            onToggled: dialog.makeDefault = checked
        }
        Tk.Notice {
            objectName: "tableStyleError"
            visible: dialog.error.length > 0
            variant: "danger"
            text: dialog.error
        }
    }
}
