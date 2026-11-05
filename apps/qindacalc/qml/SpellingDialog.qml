// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

Tk.Dialog {
    id: dialog
    required property CalcHost host
    readonly property var state: host.spelling.state
    property string issueKey: ""
    objectName: "spellingDialog"
    title: qsTr("Spelling")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.4
    primaryText: qsTr("Close")
    secondaryText: ""
    onOpened: if (state.hasIssue) { replacement.forceActiveFocus(Qt.TabFocusReason); replacement.selectAll() }
    onClosed: host.spelling.finish()
    function run(id) { host.spelling.runCommand(id, replacement.text) }
    function refresh() {
        const key = (state.location || "") + ":" + state.from + ":" + (state.word || "")
        if (state.hasIssue && key !== issueKey) {
            issueKey = key
            replacement.text = state.repeated ? "" : (state.suggestions || [])[0] || state.word
            Qt.callLater(function() {
                context.select(state.from, state.to)
                if (dialog.opened && state.hasIssue) { replacement.forceActiveFocus(Qt.TabFocusReason); replacement.selectAll() }
            })
        }
    }
    onStateChanged: refresh()
    function load() { issueKey = ""; refresh() }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.PropertyRow {
            label: qsTr("Dictionary")
            Tk.ComboBox {
                objectName: "spellingLanguage"
                model: dialog.host.spelling.languages
                textRole: "label"
                currentIndex: {
                    for (let i = 0; i < model.length; ++i) if (model[i].id === dialog.state.language) return i
                    return -1
                }
                onActivated: function(index) { dialog.host.spelling.setLanguage(model[index].id) }
            }
        }
        Tk.PropertyRow {
            label: qsTr("Check")
            visible: !dialog.state.draft
            Tk.ComboBox {
                objectName: "spellingScope"
                model: [
                    { id: "selection", label: qsTr("Selected cells") },
                    { id: "sheet", label: qsTr("Current worksheet") },
                    { id: "group", label: qsTr("Selected worksheets") },
                    { id: "workbook", label: qsTr("Entire workbook") }
                ]
                textRole: "label"
                currentIndex: { for (let i = 0; i < model.length; ++i) if (model[i].id === dialog.state.scope) return i; return -1 }
                onActivated: function(index) { dialog.host.spelling.begin(model[index].id) }
            }
        }
        Tk.Flex {
            gap: Tk.Theme.space.sm
            wrap: Tk.Flex.Wrap
            Tk.CheckBox {
                objectName: "spellIgnoreUppercase"
                text: qsTr("Ignore UPPERCASE words")
                checked: dialog.state.ignoreUppercase
                onToggled: dialog.host.spelling.setOptions(checked, dialog.state.ignoreNumbers)
            }
            Tk.CheckBox {
                objectName: "spellIgnoreNumbers"
                text: qsTr("Ignore words with numbers")
                checked: dialog.state.ignoreNumbers
                onToggled: dialog.host.spelling.setOptions(dialog.state.ignoreUppercase, checked)
            }
        }
        Tk.Notice { objectName: "spellingError"; visible: text.length > 0; variant: "danger"; text: dialog.state.error || "" }
        Tk.Notice { objectName: "spellingComplete"; visible: dialog.state.finished === true; text: qsTr("Spell check complete.") }
        Tk.Label { objectName: "spellingLocation"; text: dialog.state.location || ""; visible: dialog.state.hasIssue; textFormat: Text.PlainText; wrapMode: Text.Wrap }
        Tk.PropertyRow {
            label: dialog.state.repeated ? qsTr("Repeated word") : qsTr("Not in dictionary")
            visible: dialog.state.hasIssue
            Tk.Label { objectName: "spellingWord"; text: dialog.state.word || ""; textFormat: Text.PlainText; wrapMode: Text.Wrap }
        }
        Tk.TextArea {
            id: context
            objectName: "spellingContext"
            visible: dialog.state.hasIssue
            rows: 3
            readOnly: true
            persistentSelection: true
            textFormat: TextEdit.PlainText
            text: dialog.state.context || ""
        }
        Tk.PropertyRow {
            label: qsTr("Suggestions")
            visible: dialog.state.hasIssue
            Tk.ComboBox {
                objectName: "spellingSuggestions"
                model: dialog.state.suggestions || []
                currentIndex: model.length ? 0 : -1
                onActivated: function(index) { replacement.text = model[index] }
            }
        }
        Tk.PropertyRow {
            label: qsTr("Replace with")
            visible: dialog.state.hasIssue
            Tk.TextField {
                id: replacement
                objectName: "spellingReplacement"
                onAccepted: if (dialog.state.repeated || text.trim().length) dialog.run("calcSpellChangeAction")
            }
        }
        Tk.Flex {
            gap: Tk.Theme.space.sm
            wrap: Tk.Flex.Wrap
            visible: dialog.state.hasIssue
            Tk.Button { objectName: "spellChange"; text: dialog.state.repeated && !replacement.text.length ? qsTr("Delete") : qsTr("Change"); enabled: dialog.state.repeated || replacement.text.trim().length > 0; onClicked: dialog.run("calcSpellChangeAction") }
            Tk.Button { objectName: "spellChangeAll"; text: dialog.state.repeated && !replacement.text.length ? qsTr("Delete All Repeats") : qsTr("Change All"); enabled: dialog.state.repeated || replacement.text.trim().length > 0; onClicked: dialog.run("calcSpellChangeAllAction") }
            Tk.Button { objectName: "spellIgnoreOnce"; text: qsTr("Ignore Once"); onClicked: dialog.run("calcSpellIgnoreOnceAction") }
            Tk.Button { objectName: "spellIgnoreAll"; text: qsTr("Ignore All"); onClicked: dialog.run("calcSpellIgnoreAllAction") }
            Tk.Button { objectName: "spellAutoCorrect"; text: qsTr("AutoCorrect"); enabled: !dialog.state.repeated && replacement.text.trim().length > 0; onClicked: dialog.run("calcSpellAutoCorrectAction") }
            Tk.Button { objectName: "spellAddWord"; text: qsTr("Add to Dictionary"); enabled: !dialog.state.repeated; onClicked: dialog.run("calcSpellAddWordAction") }
        }
        Tk.Flex {
            gap: Tk.Theme.space.sm
            wrap: Tk.Flex.Wrap
            Tk.Button { objectName: "spellUndo"; text: qsTr("Undo Last"); enabled: dialog.state.canUndo; onClicked: dialog.run("calcSpellUndoAction") }
            Tk.Button { objectName: "spellRestart"; text: qsTr("Restart Spelling"); visible: !dialog.state.draft; onClicked: dialog.run("calcSpellRestartAction") }
        }
    }
}
