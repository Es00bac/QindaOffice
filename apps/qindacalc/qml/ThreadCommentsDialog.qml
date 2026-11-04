// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// A conversation stays addressed by its persistent root ID while the sheet,
// its cells, or the undo stack change. Refreshing never replaces an unsent draft.
Tk.Dialog {
    id: dialog
    required property CalcHost host
    property string rootId: ""
    property string editId: ""
    property var state: ({})
    property string error: ""
    property bool reopen: false
    property bool showLatest: false
    readonly property var choices: [{ id: "", label: qsTr("New comment") }].concat(dialog.host.review.threads)
    objectName: "threadCommentsDialog"
    title: qsTr("Comments")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.25
    primaryText: editId.length > 0 ? qsTr("Save Edit") : rootId.length > 0 ? qsTr("Reply") : qsTr("Post Comment")
    primaryEnabled: replyField.text.trim().length > 0 && !state.done && !state.missing && !(state.error || "").length
    secondaryText: qsTr("Close")

    function refresh() {
        dialog.state = dialog.host.review.threadState(dialog.rootId)
        Qt.callLater(function() {
            let at = 0
            for (let i = 0; i < dialog.choices.length; ++i) if (dialog.choices[i].id === dialog.rootId) at = i
            chooser.currentIndex = at
        })
    }
    function load(id) {
        dialog.rootId = id
        dialog.editId = ""
        replyField.text = ""
        dialog.error = ""
        dialog.refresh()
        authorField.text = dialog.state.author || ""
    }
    onAccepted: {
        let why = ""
        if (dialog.editId.length > 0) why = dialog.host.review.editMessage(dialog.editId, replyField.text)
        else {
            const result = dialog.host.review.post(dialog.rootId, replyField.text, authorField.text)
            why = result.error || ""
            if (why.length === 0) dialog.rootId = result.id
        }
        dialog.error = why
        if (why.length === 0) {
            replyField.text = ""
            dialog.editId = ""
            dialog.refresh()
            dialog.showLatest = true
        }
        dialog.reopen = true
    }
    onClosed: if (dialog.reopen) { dialog.reopen = false; dialog.open() }
    onOpened: {
        replyField.forceActiveFocus(Qt.TabFocusReason)
        if (dialog.showLatest) Qt.callLater(function() {
            messagesView.contentY = Math.max(0, messagesView.contentHeight - messagesView.viewportHeight)
            dialog.showLatest = false
        })
    }

    property Connections changes: Connections {
        target: dialog.host.review
        function onChanged() { if (dialog.opened) dialog.refresh() }
    }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.ComboBox {
            id: chooser
            objectName: "commentThreadChoice"
            model: dialog.choices
            textRole: "label"
            onActivated: function(index) {
                const id = dialog.choices[index].id
                if (id.length > 0) dialog.host.review.showThread(id)
                else dialog.load("")
            }
        }
        Tk.Label { objectName: "commentThreadLocation"; visible: dialog.rootId.length === 0; text: dialog.state.location || ""; textFormat: Text.PlainText }
        Tk.Notice { objectName: "commentThreadError"; visible: text.length > 0; variant: "danger"; text: dialog.error || dialog.state.error || (dialog.state.missing ? qsTr("This thread no longer exists.") : "") }
        Tk.Notice { objectName: "commentThreadResolved"; visible: dialog.state.done === true; text: qsTr("This thread is resolved. Reopen it to continue the conversation.") }
        Tk.Scroll {
            id: messagesView
            objectName: "commentThreadMessages"
            visible: (dialog.state.messages || []).length > 0
            implicitHeight: Math.min(Tk.Theme.size.row * 7, messageList.implicitHeight)
            Tk.Flex {
                id: messageList
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.sm
                Repeater {
                    model: dialog.state.messages || []
                    Tk.Box {
                        id: message
                        required property var modelData
                        objectName: "threadMessage_" + modelData.id
                        padding: Tk.Theme.space.sm
                        color: Tk.Theme.color.panel
                        Tk.Flex {
                            direction: Tk.Flex.Column
                            gap: Tk.Theme.space.xs
                            Tk.Label { text: message.modelData.author; textFormat: Text.PlainText; wrapMode: Text.Wrap }
                            Tk.Label { text: message.modelData.time; textFormat: Text.PlainText; color: Tk.Theme.color.textMuted; wrapMode: Text.Wrap }
                            Tk.Label { text: message.modelData.text; textFormat: Text.PlainText; wrapMode: Text.Wrap }
                            Tk.Flex {
                                gap: Tk.Theme.space.sm
                                wrap: Tk.Flex.Wrap
                                Tk.Button {
                                    objectName: "editThreadMessage_" + message.modelData.id
                                    text: qsTr("Edit")
                                    enabled: !dialog.state.done && !(dialog.state.error || "").length
                                    onClicked: { dialog.editId = message.modelData.id; replyField.text = message.modelData.text; replyField.forceActiveFocus() }
                                }
                                Tk.Button {
                                    objectName: "deleteThreadReply_" + message.modelData.id
                                    text: qsTr("Delete Reply")
                                    visible: message.modelData.reply
                                    enabled: !dialog.state.done && !(dialog.state.error || "").length
                                    onClicked: {
                                        const id = message.modelData.id
                                        // Removing a reply destroys this delegate synchronously.
                                        // Capture root-owned objects before that invalidates id lookup.
                                        const owner = dialog
                                        const editor = replyField
                                        owner.error = owner.host.review.runDeleteReply(id)
                                        if (!owner.error.length && owner.editId === id) { owner.editId = ""; editor.text = "" }
                                        owner.refresh()
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        Tk.PropertyRow {
            label: qsTr("Author")
            Tk.TextField { id: authorField; objectName: "threadCommentAuthor"; enabled: dialog.editId.length === 0 }
        }
        Tk.TextArea {
            id: replyField
            objectName: "threadCommentText"
            textFormat: TextEdit.PlainText
            rows: 3
            Keys.onPressed: function(event) {
                if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && (event.modifiers & Qt.ControlModifier)) {
                    if (dialog.primaryEnabled) dialog.accept()
                    event.accepted = true
                }
            }
            enabled: !dialog.state.done && !dialog.state.missing && !(dialog.state.error || "").length
            placeholderText: dialog.editId.length > 0 ? qsTr("Edit the comment") : dialog.rootId.length > 0 ? qsTr("Reply to the conversation") : qsTr("Start a conversation about this cell")
        }
        Tk.Flex {
            gap: Tk.Theme.space.sm
            wrap: Tk.Flex.Wrap
            visible: dialog.rootId.length > 0 && !dialog.state.missing
            Tk.Button {
                objectName: "resolveThreadButton"
                text: dialog.state.done ? qsTr("Reopen Thread") : qsTr("Resolve Thread")
                enabled: !(dialog.state.error || "").length
                onClicked: { dialog.error = dialog.host.review.runCommentCommand(dialog.state.done ? "calcReopenCommentAction" : "calcResolveCommentAction", dialog.rootId); dialog.refresh() }
            }
            Tk.Button {
                objectName: "deleteThreadButton"
                text: qsTr("Delete Thread")
                enabled: !(dialog.state.error || "").length
                onClicked: { dialog.error = dialog.host.review.runCommentCommand("calcDeleteThreadAction", dialog.rootId); if (dialog.error.length === 0) dialog.close() }
            }
        }
    }
}
