// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// New Cell Style and Modify Cell Style (M107, D-124): the style's name, Format…
// (Format Cells over the style's own format) and "Style includes (By Example)" —
// Number, Alignment, Font, Border, Fill, Protection, each a check box with what
// the style says. A style that includes only Font and Fill leaves a cell's
// number format, borders, alignment and protection alone when it is applied.
// OK on a new style adds it and applies it to the selection; on Modify, every
// cell that follows the style follows the change. A built-in keeps its name.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var info: ({ "name": "", "original": "", "includes": [true, true, true, true, true, true], "groups": [], "builtin": false })
    property var includes: [true, true, true, true, true, true]
    property string name: ""
    property string error: ""
    property bool reopen: false
    // Format… : the window opens Format Cells over this style's own format (CalcFormatDialogs).
    signal formatRequested()
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    objectName: "cellStyleDialog"
    title: dialog.info.original.length > 0 ? qsTr("Modify Cell Style") : qsTr("Style")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.3
    primaryText: qsTr("OK")

    function load(styleName) {
        dialog.info = dialog.host.formatCells.cellStyles.begin(styleName)
        dialog.name = dialog.info.name
        dialog.includes = dialog.info.includes
        dialog.error = ""
    }
    function refresh() {
        dialog.info = dialog.host.formatCells.cellStyles.refresh()
    }
    onAccepted: {
        const problem = dialog.host.formatCells.cellStyles.save(dialog.name, dialog.includes)
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.PropertyRow {
            label: qsTr("Style name")
            Tk.TextField {
                objectName: "cellStyleName"
                text: dialog.name
                enabled: !dialog.info.builtin
                onTextEdited: dialog.name = text
            }
        }
        Tk.Button {
            objectName: "cellStyleFormat"
            text: qsTr("Format…")
            onClicked: dialog.formatRequested()
        }
        Tk.SectionHeader { title: qsTr("Style includes (By Example)") }
        Repeater {
            model: dialog.info.groups
            Tk.CheckBox {
                required property var modelData
                required property int index
                objectName: "cellStyleIncludes_" + modelData.label
                text: modelData.label + ": " + modelData.text
                checked: dialog.includes[index] === true
                onToggled: {
                    const next = dialog.includes.slice()
                    next[index] = checked
                    dialog.includes = next
                }
            }
        }
        Tk.Notice {
            objectName: "cellStyleError"
            visible: dialog.error.length > 0
            variant: "danger"
            text: dialog.error
        }
    }
}
