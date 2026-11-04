// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// What a running macro shows (M114, D-131): MsgBox with VBA's buttons and
// icons (the button pressed goes back as vbOK … vbNo), InputBox, the
// running dialog with Stop once a run lasts 400 ms (modal; CalcMacros
// keeps every other input from the windows while code runs), the
// run-time error report with Debug (the editor at the line), and Excel's
// question before a workbook with macros is saved as .xlsx.
// AGENT-GUARD: a QtObject — the window seats one content child.
QtObject {
    id: root

    required property CalcHost host
    property Item hostItem: null
    signal debugRequested(string module, int line)

    // VBA's button sets → [primary, secondary, tertiary] answers.
    function buttonsOf(buttons) {
        switch (buttons & 7) {
        case 1: return [[qsTr("OK"), 1], [qsTr("Cancel"), 2], null]
        case 2: return [[qsTr("Retry"), 4], [qsTr("Ignore"), 5], [qsTr("Abort"), 3]]
        case 3: return [[qsTr("Yes"), 6], [qsTr("Cancel"), 2], [qsTr("No"), 7]]
        case 4: return [[qsTr("Yes"), 6], [qsTr("No"), 7], null]
        case 5: return [[qsTr("Retry"), 4], [qsTr("Cancel"), 2], null]
        default: return [[qsTr("OK"), 1], null, null]
        }
    }

    property Tk.MessageDialog message: Tk.MessageDialog {
        id: messageDialog
        property var answers: [[qsTr("OK"), 1], null, null]
        property bool answered: false
        objectName: "macroMessageDialog"
        hostItem: root.hostItem
        primaryText: messageDialog.answers[0][0]
        secondaryText: messageDialog.answers[1] ? messageDialog.answers[1][0] : ""
        tertiaryText: messageDialog.answers[2] ? messageDialog.answers[2][0] : ""
        function answer(value) {
            if (messageDialog.answered) return
            messageDialog.answered = true
            root.host.macros.answerMessage(value)
        }
        onAccepted: messageDialog.answer(messageDialog.answers[0][1])
        onRejected: messageDialog.answer(messageDialog.answers[1] ? messageDialog.answers[1][1] : messageDialog.answers[0][1])
        onTertiary: messageDialog.answer(messageDialog.answers[2][1])
    }

    property Tk.PromptDialog input: Tk.PromptDialog {
        id: inputDialog
        property bool answered: false
        objectName: "macroInputDialog"
        hostItem: root.hostItem
        acceptEmpty: true
        primaryText: qsTr("OK")
        secondaryText: qsTr("Cancel")
        onAccepted: if (!inputDialog.answered) { inputDialog.answered = true; root.host.macros.answerInput(true, inputDialog.text) }
        onRejected: if (!inputDialog.answered) { inputDialog.answered = true; root.host.macros.answerInput(false, "") }
    }

    property Tk.Dialog password: Tk.Dialog {
        id: passwordDialog
        property bool answered: false
        property string prompt: ""
        objectName: "macroPasswordDialog"
        hostItem: root.hostItem
        dialogWidth: Tk.Theme.size.dialogWidth
        primaryText: qsTr("Unprotect")
        secondaryText: qsTr("Cancel")
        onOpened: { passwordField.text = ""; passwordField.forceActiveFocus(Qt.TabFocusReason) }
        onAccepted: if (!answered) { answered = true; root.host.macros.answerInput(true, passwordField.text) }
        onRejected: if (!answered) { answered = true; root.host.macros.answerInput(false, "") }
        onClosed: passwordField.text = ""
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.Label { objectName: "macroPasswordPrompt"; text: passwordDialog.prompt; wrapMode: Text.Wrap; textFormat: Text.PlainText }
            Tk.TextField { id: passwordField; objectName: "macroPasswordField"; echoMode: TextInput.Password }
        }
    }

    property Tk.Dialog running: Tk.Dialog {
        id: runningDialog
        objectName: "macroRunningDialog"
        hostItem: root.hostItem
        title: qsTr("Running macro")
        primaryText: ""
        secondaryText: qsTr("Stop")
        onRejected: root.host.macros.stop()
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.Label {
                objectName: "macroProgressText"
                text: root.host.macros.progressText.length > 0 ? root.host.macros.progressText : qsTr("Running…")
            }
            Tk.ProgressBar { indeterminate: true }
        }
    }

    property Tk.MessageDialog failure: Tk.MessageDialog {
        id: failureDialog
        property string module: ""
        property int line: 0
        objectName: "macroErrorDialog"
        hostItem: root.hostItem
        variant: "danger"
        primaryText: qsTr("End")
        secondaryText: ""
        tertiaryText: failureDialog.module.length > 0 ? qsTr("Debug") : ""
        onTertiary: root.debugRequested(failureDialog.module, failureDialog.line)
    }

    property Tk.MessageDialog saveFormat: Tk.MessageDialog {
        id: saveFormatDialog
        objectName: "macroSaveFormatDialog"
        hostItem: root.hostItem
        title: qsTr("Save as a macro-free workbook?")
        variant: "question"
        primaryText: qsTr("Yes")
        secondaryText: qsTr("No")
        onAccepted: root.host.resolveSaveFormat(true)
        onRejected: root.host.resolveSaveFormat(false)
    }

    property Connections requests: Connections {
        target: root.host.macros
        function onMessageRequested(prompt, buttons, title) {
            messageDialog.answers = root.buttonsOf(buttons)
            messageDialog.answered = false
            messageDialog.title = title.length > 0 ? title : qsTr("QindaCalc")
            messageDialog.text = prompt
            messageDialog.variant = (buttons & 0x70) === 16 ? "danger" : (buttons & 0x70) === 32 ? "question"
                                  : (buttons & 0x70) === 48 ? "warning" : "info"
            messageDialog.open()
        }
        function onInputRequested(prompt, title, initial) {
            inputDialog.answered = false
            inputDialog.title = title.length > 0 ? title : qsTr("QindaCalc")
            inputDialog.label = prompt
            inputDialog.text = initial
            inputDialog.open()
        }
        function onPasswordRequested(prompt, title) {
            passwordDialog.answered = false; passwordDialog.prompt = prompt
            passwordDialog.title = title; passwordDialog.open()
        }
        // Shown once a run has lasted 400 ms (CalcMacros::progressVisible).
        function onProgressChanged() {
            if (root.host.macros.progressVisible && !runningDialog.visible) runningDialog.open()
        }
        function onRunningChanged() {
            if (!root.host.macros.running && passwordDialog.visible) passwordDialog.close()
            if (!root.host.macros.running && runningDialog.visible) runningDialog.close()
        }
        function onRunFailed(title, message, module, line) {
            failureDialog.title = title
            failureDialog.text = module.length > 0 ? qsTr("%1\n\n(%2, line %3)").arg(message).arg(module).arg(line) : message
            failureDialog.module = module
            failureDialog.line = line
            Qt.callLater(failureDialog.open)
        }
    }
    property Connections saveQuestion: Connections {
        target: root.host
        function onSaveFormatConsentRequested(path, question) {
            saveFormatDialog.text = question
            saveFormatDialog.open()
        }
    }
}
