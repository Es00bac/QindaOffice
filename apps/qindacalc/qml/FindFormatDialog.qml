// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Find Format / Replace Format (M106, D-123): the look cells must have to be
// found (or the look Replace All gives the cells it found): number format,
// bold, italic, underline, strikethrough, wrap, font and fill colour,
// alignment. What is left unset does not matter. "Choose Format From Cell"
// takes the cursor cell's look. The answer is a map for the Find dialog.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property bool forReplace: false
    property var format: ({})
    signal formatChosen(var format)

    readonly property var alignments: [qsTr("Any"), qsTr("General"), qsTr("Center"), qsTr("Right"), qsTr("Fill"), qsTr("Left"), qsTr("Justify")]
    // kAlign… (cell_style.h): General 0, Center 1, Right 2, Fill 3, Left 4, Justify 5.
    readonly property var alignmentValues: [-1, 0, 1, 2, 3, 4, 5]

    objectName: "findFormatDialog"
    title: dialog.forReplace ? qsTr("Replace Format") : qsTr("Find Format")
    dialogWidth: Tk.Theme.size.dialogWidth + 40
    primaryText: qsTr("OK")

    function load(current, replace) {
        dialog.forReplace = replace
        dialog.format = Object.assign({}, current || {})
        numberField.text = dialog.format.numberFormat || ""
        bold.checked = dialog.format.bold === true
        italic.checked = dialog.format.italic === true
        underline.checked = dialog.format.underline === true
        strike.checked = dialog.format.strikeout === true
        wrap.checked = dialog.format.wrap === true
        const a = dialog.format.alignment === undefined ? -1 : dialog.format.alignment
        alignment.currentIndex = Math.max(0, dialog.alignmentValues.indexOf(a))
    }
    function chosenFormat() {
        const out = {}
        if (numberField.text.length > 0) out.numberFormat = numberField.text
        if (bold.checked) out.bold = true
        if (italic.checked) out.italic = true
        if (underline.checked) out.underline = true
        if (strike.checked) out.strikeout = true
        if (wrap.checked) out.wrap = true
        if (dialog.format.fontColor) out.fontColor = dialog.format.fontColor
        if (dialog.format.fillColor) out.fillColor = dialog.format.fillColor
        const a = dialog.alignmentValues[alignment.currentIndex]
        if (a >= 0) out.alignment = a
        return out
    }
    onAccepted: dialog.formatChosen(dialog.chosenFormat())

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.PropertyRow {
            label: qsTr("Number format")
            Tk.TextField { id: numberField; objectName: "findFormatNumber"; width: Tk.Theme.size.fieldWidth * 1.5 }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.md
            Tk.CheckBox { id: bold; objectName: "findFormatBold"; text: qsTr("Bold") }
            Tk.CheckBox { id: italic; objectName: "findFormatItalic"; text: qsTr("Italic") }
            Tk.CheckBox { id: underline; objectName: "findFormatUnderline"; text: qsTr("Underline") }
            Tk.CheckBox { id: strike; objectName: "findFormatStrike"; text: qsTr("Strikethrough") }
            Tk.CheckBox { id: wrap; objectName: "findFormatWrap"; text: qsTr("Wrap text") }
        }
        Tk.PropertyRow {
            label: qsTr("Alignment")
            Tk.ComboBox { id: alignment; objectName: "findFormatAlignment"; small: true; implicitWidth: 140; model: dialog.alignments }
        }
        Tk.PropertyRow {
            label: qsTr("Font colour")
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.xs
                Tk.ColorButton {
                    objectName: "findFormatFontColor"
                    small: true
                    color: dialog.format.fontColor || Tk.Theme.color.text
                    colors: ["#000000", "#7f7f7f", "#1c62d4", "#d21c1c", "#1f9d3a", "#f28c19", "#7d3ac1", "#ffffff"]
                    onColorSelected: function(c) { const f = Object.assign({}, dialog.format); f.fontColor = String(c); dialog.format = f }
                }
                Tk.Button { objectName: "findFormatFontColorClear"; small: true; text: qsTr("Any"); visible: !!dialog.format.fontColor
                            onClicked: { const f = Object.assign({}, dialog.format); delete f.fontColor; dialog.format = f } }
            }
        }
        Tk.PropertyRow {
            label: qsTr("Fill colour")
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.xs
                Tk.ColorButton {
                    objectName: "findFormatFillColor"
                    small: true
                    color: dialog.format.fillColor || "#fff3b0"
                    colors: ["#ffffff", "#fff3b0", "#d9f2d0", "#d6e6ff", "#ffd9d9", "#ece0ff", "#e8e8ec", "#c8c8cc"]
                    onColorSelected: function(c) { const f = Object.assign({}, dialog.format); f.fillColor = String(c); dialog.format = f }
                }
                Tk.Button { objectName: "findFormatFillColorClear"; small: true; text: qsTr("Any"); visible: !!dialog.format.fillColor
                            onClicked: { const f = Object.assign({}, dialog.format); delete f.fillColor; dialog.format = f } }
            }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            Tk.Button {
                objectName: "findFormatFromCell"
                text: qsTr("Choose Format From Cell")
                onClicked: dialog.load(dialog.host.editing.formatOfCursor(), dialog.forReplace)
            }
            Tk.Button {
                objectName: "findFormatClear"
                text: qsTr("Clear")
                onClicked: dialog.load({}, dialog.forReplace)
            }
        }
    }
}
