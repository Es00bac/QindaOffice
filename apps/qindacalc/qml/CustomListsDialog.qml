// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Settings ▸ Edit Custom Lists… (M106, D-123): the lists AutoFill continues —
// the four built-in day and month lists, then the owner's, kept per user.
// Add a list typed (entries separated by commas or lines), Import list from
// cells (a range: a row across, else its first column), Delete one of the
// owner's. A message says why a list was refused.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var lists: []
    property int current: -1
    property string message: ""

    objectName: "customListsDialog"
    title: qsTr("Custom Lists")
    dialogWidth: Tk.Theme.size.dialogWidth + 120
    primaryText: qsTr("Close")

    function load() {
        dialog.reload()
        dialog.current = -1
        dialog.message = ""
        entries.text = ""
        importRange.text = dialog.host.selectionRangeText()
    }
    function reload() { dialog.lists = dialog.host.editing.customLists() }
    function report(why) { dialog.message = why; dialog.reload() }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.md
            Tk.Flex {
                Tk.Flex.grow: 1
                Tk.Flex.basis: 0
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.xs
                Tk.SectionHeader { title: qsTr("Custom lists") }
                Tk.Scroll {
                    implicitHeight: Tk.Theme.size.row * 8
                    Tk.Flex {
                        direction: Tk.Flex.Column
                        gap: 0
                        Repeater {
                            model: dialog.lists
                            Tk.ListRow {
                                required property var modelData
                                required property int index
                                objectName: "customList_" + index
                                text: modelData.entries.join(", ")
                                secondaryText: modelData.builtin ? qsTr("Built in") : ""
                                selected: dialog.current === index
                                onClicked: { dialog.current = index; entries.text = modelData.entries.join("\n") }
                            }
                        }
                    }
                }
            }
            Tk.Flex {
                Tk.Flex.grow: 1
                Tk.Flex.basis: 0
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.xs
                Tk.SectionHeader { title: qsTr("List entries") }
                Tk.TextArea { id: entries; objectName: "customListEntries"; rows: 6; placeholderText: qsTr("One entry per line") }
                Tk.Flex {
                    direction: Tk.Flex.Row
                    gap: Tk.Theme.space.xs
                    Tk.Button {
                        objectName: "customListAdd"; text: qsTr("Add"); iconName: "plus"
                        onClicked: dialog.report(dialog.host.editing.addCustomList(entries.text))
                    }
                    Tk.Button {
                        objectName: "customListDelete"; text: qsTr("Delete"); iconName: "trash-2"
                        enabled: dialog.current >= 0 && dialog.lists[dialog.current] !== undefined && dialog.lists[dialog.current].builtin !== true
                        onClicked: { dialog.report(dialog.host.editing.removeCustomList(dialog.current)); dialog.current = -1 }
                    }
                }
            }
        }
        Tk.PropertyRow {
            label: qsTr("Import list from cells")
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.xs
                Tk.TextField { id: importRange; objectName: "customListImportRange"; width: Tk.Theme.size.fieldWidth }
                Tk.Button {
                    objectName: "customListImport"; text: qsTr("Import")
                    onClicked: dialog.report(dialog.host.editing.importCustomList(importRange.text))
                }
            }
        }
        Tk.Caption { objectName: "customListMessage"; visible: dialog.message.length > 0; text: dialog.message }
    }
}
