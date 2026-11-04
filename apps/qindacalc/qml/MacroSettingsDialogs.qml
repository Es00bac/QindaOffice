// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Macro Options and Macro Security (M114, D-131). Options: a macro's
// shortcut key (Ctrl+letter; an upper-case letter is Ctrl+Shift) and its
// description, kept in the module as Excel keeps them (Attribute
// VB_ProcData.VB_Invoke_Func and VB_Description). Security: whether a
// workbook with disabled macros says so (the message bar), and the
// trusted documents whose macros run when they open (at most 32).
// AGENT-GUARD: a QtObject — the window seats one content child.
QtObject {
    id: root

    required property CalcHost host
    property Item hostItem: null

    property Tk.Dialog options: Tk.Dialog {
        id: optionsDialog
        property string macroName: ""
        objectName: "macroOptionsDialog"
        hostItem: root.hostItem
        title: qsTr("Macro Options")
        primaryText: qsTr("OK")
        secondaryText: qsTr("Cancel")
        function load(name) {
            const state = root.host.macros.macroOptions(name)
            optionsDialog.macroName = name
            shortcutField.text = state.shortcut || ""
            descriptionField.text = state.description || ""
            optionsProblem.text = ""
        }
        onAccepted: {
            const why = root.host.macros.setMacroOptions(optionsDialog.macroName, shortcutField.text, descriptionField.text)
            if (why.length > 0) {
                optionsProblem.text = why
                Qt.callLater(optionsDialog.open)
            }
        }
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.Label { text: qsTr("Macro name: %1").arg(optionsDialog.macroName) }
            Tk.Overline { title: qsTr("Shortcut key") }
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.xs
                align: Tk.Flex.Center
                Tk.Label { text: qsTr("Ctrl+") }
                Tk.TextField {
                    id: shortcutField
                    objectName: "macroShortcutField"
                    small: true
                    implicitWidth: 40
                    maximumLength: 1
                    tooltip: qsTr("A letter; type an upper-case letter for Ctrl+Shift")
                }
            }
            Tk.Overline { title: qsTr("Description") }
            Tk.TextArea {
                id: descriptionField
                objectName: "macroDescriptionField"
                rows: 3
                Tk.Flex.alignSelf: Tk.Flex.Stretch
            }
            Tk.Label {
                id: optionsProblem
                objectName: "macroOptionsProblem"
                visible: text.length > 0
                color: Tk.Theme.color.danger
            }
        }
    }

    property Tk.Dialog security: Tk.Dialog {
        id: securityDialog
        objectName: "macroSecurityDialog"
        hostItem: root.hostItem
        title: qsTr("Macro Security")
        dialogWidth: Tk.Theme.size.dialogWidth * 1.2
        primaryText: qsTr("Close")
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.Overline { title: qsTr("Macro settings") }
            Tk.RadioButton {
                objectName: "macroNotify"
                text: qsTr("Disable macros with notification")
                checked: root.host.macros.notifyWhenDisabled
                onToggled: if (checked) root.host.macros.notifyWhenDisabled = true
            }
            Tk.RadioButton {
                objectName: "macroSilent"
                text: qsTr("Disable macros without notification")
                checked: !root.host.macros.notifyWhenDisabled
                onToggled: if (checked) root.host.macros.notifyWhenDisabled = false
            }
            Tk.Label {
                muted: true
                wrapMode: Text.Wrap
                Tk.Flex.alignSelf: Tk.Flex.Stretch
                text: qsTr("A workbook's macros, the functions it uses in cells and its event code run only after you enable them: "
                           + "with Enable Content for this session, or by trusting the file. Macros never reach your files, "
                           + "other programs or Windows components.")
            }
            Tk.Overline { title: qsTr("Trusted documents (%1 of 32)").arg(root.host.macros.trustedDocuments.length) }
            Repeater {
                model: root.host.macros.trustedDocuments
                Tk.ListRow {
                    required property string modelData
                    required property int index
                    objectName: "trustedDocument_" + index
                    small: true
                    iconName: "file-check"
                    text: modelData
                    trailing: Tk.IconButton {
                        objectName: "removeTrusted_" + index
                        iconName: "x"
                        small: true
                        tooltip: qsTr("Remove from trusted documents")
                        onClicked: root.host.macros.removeTrusted(modelData)
                    }
                }
            }
            Tk.Label {
                visible: root.host.macros.trustedDocuments.length === 0
                muted: true
                text: qsTr("No trusted documents")
            }
            Tk.Button {
                objectName: "clearTrusted"
                text: qsTr("Clear All")
                enabled: root.host.macros.trustedDocuments.length > 0
                onClicked: root.host.macros.clearTrusted()
            }
        }
    }
}
