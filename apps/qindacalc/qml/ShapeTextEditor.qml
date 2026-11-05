// SPDX-License-Identifier: GPL-3.0-or-later
// Document text surface, like QindaShow's in-place TextEdit. Chrome uses Tk;
// native drawing colors and fonts belong to the document, including on dark themes.
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc
Item {
    id: layer
    required property CalcHost host
    required property SpreadsheetItem grid
    readonly property var tools: host.shapeTools
    readonly property var form: { tools.current; tools.problem; tools.textEditing; return tools.textStyle() }
    property bool loading: false
    readonly property bool editorActiveFocus: editor.activeFocus
    visible: enabled && tools.textEditing
    clip: true
    z: 3
    function spellingDraft() { return { text: tools.textStyle().text, from: editor.selectionStart, to: editor.selectionEnd } }
    function applySpellingDraft(text) {
        tools.editText(text)
        reload(Math.min(editor.selectionStart, text.length), Math.min(editor.selectionEnd, text.length), false)
    }
    function focusSpellingDraft() { editor.forceActiveFocus() }
    function reload(start, end, focus = true) {
        loading = true
        editor.text = tools.editorHtml()
        editor.select(Math.max(0, start), Math.max(0, end))
        loading = false
        if (focus) editor.forceActiveFocus()
    }
    Connections {
        target: layer.tools
        function onTextEditingChanged() {
            if (layer.tools.textEditing) {
                layer.loading = true
                editor.text = layer.tools.editorHtml()
                editor.cursorPosition = editor.length
                layer.loading = false
                editor.forceActiveFocus()
            } else if (layer.enabled) layer.grid.forceActiveFocus()
        }
        function onTextReloadRequested(start, end) { layer.reload(start, end) }
        function onTextTypingFormatRequested(change) {
            if (change.bold !== undefined) editor.cursorSelection.font.bold = change.bold
            if (change.italic !== undefined) editor.cursorSelection.font.italic = change.italic
            if (change.underline !== undefined) editor.cursorSelection.font.underline = change.underline !== "none" && change.underline !== ""
            if (change.strikeout !== undefined) editor.cursorSelection.font.strikeout = change.strikeout
            if (change.fontFamily !== undefined) editor.cursorSelection.font.family = change.fontFamily
            if (change.fontSize !== undefined) editor.cursorSelection.font.pointSize = change.fontSize
            if (change.fontColor !== undefined) editor.cursorSelection.color = change.fontColor
        }
    }
    Item {
        id: box
        readonly property rect frame: (layer.grid.scrollX + layer.grid.scrollY + layer.grid.zoom,
            layer.grid.shapeItemRect(layer.form.id || ""))
        x: frame.x; y: frame.y; width: frame.width; height: frame.height
        rotation: layer.form.rotation || 0
        TextEdit {
            id: editor
            objectName: "calcShapeTextEditor"
            readonly property rect textBox: layer.form.rect || Qt.rect(0, 0, 0, 0)
            x: textBox.x * layer.grid.zoom
            y: textBox.y * layer.grid.zoom
            width: Math.max(1, textBox.width)
            height: Math.max(1, textBox.height)
            scale: layer.grid.zoom
            transformOrigin: Item.TopLeft
            textFormat: TextEdit.RichText
            textMargin: 0
            font.pointSize: 11
            color: "black"
            wrapMode: layer.form.wrap === false ? TextEdit.NoWrap : TextEdit.Wrap
            verticalAlignment: layer.form.verticalAlignment === 1 ? TextEdit.AlignVCenter
                               : layer.form.verticalAlignment === 2 ? TextEdit.AlignBottom : TextEdit.AlignTop
            selectByMouse: true
            selectionColor: Tk.Theme.color.selection
            selectedTextColor: Tk.Theme.color.text
            onTextChanged: if (!layer.loading && layer.tools.textEditing) layer.tools.updateEditor(editor)
            onSelectionStartChanged: if (!layer.loading) layer.tools.textSelection(selectionStart, selectionEnd)
            onSelectionEndChanged: if (!layer.loading) layer.tools.textSelection(selectionStart, selectionEnd)
            onActiveFocusChanged: {
                if (!activeFocus && layer.tools.textEditing && !layer.loading && !layer.host.spelling.draftActive) {
                    layer.tools.updateEditor(editor)
                    if (!layer.tools.finishText(true)) Qt.callLater(function() { editor.forceActiveFocus() })
                }
            }
            Keys.onShortcutOverride: function(event) {
                if ((event.modifiers & Qt.ControlModifier) && [Qt.Key_B, Qt.Key_I, Qt.Key_U, Qt.Key_Z, Qt.Key_Y].indexOf(event.key) >= 0) event.accepted = true
            }
            Keys.onPressed: function(event) {
                if (event.key === Qt.Key_Escape) {
                    layer.tools.finishText(false); layer.grid.forceActiveFocus(); event.accepted = true
                } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && (event.modifiers & Qt.ControlModifier)) {
                    if (layer.tools.finishText(true)) layer.grid.forceActiveFocus()
                    event.accepted = true
                } else if ((event.modifiers & Qt.ControlModifier) && (event.key === Qt.Key_Z || event.key === Qt.Key_Y)) {
                    layer.tools.undoText(event.key === Qt.Key_Y || (event.modifiers & Qt.ShiftModifier))
                    event.accepted = true
                } else if ((event.modifiers & Qt.ControlModifier) && [Qt.Key_B, Qt.Key_I, Qt.Key_U].indexOf(event.key) >= 0) {
                    const change = ({})
                    if (event.key === Qt.Key_B) change.bold = !editor.cursorSelection.font.bold
                    if (event.key === Qt.Key_I) change.italic = !editor.cursorSelection.font.italic
                    if (event.key === Qt.Key_U) change.underline = editor.cursorSelection.font.underline ? "none" : "sng"
                    layer.tools.formatText(change, selectionStart, selectionEnd)
                    event.accepted = true
                }
            }
        }
    }
    Tk.Notice {
        objectName: "shapeTextProblem"
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        visible: layer.tools.problem.length > 0
        text: layer.tools.problem
        variant: "danger"
    }
}
