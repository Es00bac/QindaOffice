// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc
Tk.Dialog {
    id: dialog
    required property CalcHost host
    readonly property var manager: host.review.editRanges
    readonly property var state: manager.state
    readonly property var current: state.current || ({})
    readonly property bool editing: state.mode !== "list"
    property string loadedKey: ""
    objectName: "editRangesDialog"
    title: qsTr("Allow Edit Ranges")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.6
    primaryText: qsTr("Close")
    secondaryText: ""
    onClosed: { password.text = ""; confirm.text = ""; manager.finish() }
    function fields() {
        const key = "" + state.epoch
        if (key === loadedKey) return
        loadedKey = key
        const selected = state.current || ({})
        rangeTitle.text = selected.title || ""
        references.text = selected.refs || ""
        passwordOption.currentIndex = state.mode === "new" ? 2 : 0
        password.text = ""
        confirm.text = ""
    }
    function load() { loadedKey = ""; fields() }
    function useReferences(value) { references.text = value }
    function save() {
        manager.runCommand("calcEditRangeSaveAction", {
            title: rangeTitle.text, refs: references.text,
            passwordMode: passwordOption.model[passwordOption.currentIndex].value,
            password: password.text, confirm: confirm.text
        })
    }
    onStateChanged: fields()
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Label {
            objectName: "editRangesSheet"
            text: qsTr("Sheet: %1").arg(dialog.state.sheet || "")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font.bold: true
        }
        Tk.Label {
            text: qsTr("These ranges allow edits to locked cells when sheet protection is on. Unlocking a range lasts for this document session.")
            wrapMode: Text.Wrap
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            wrap: Tk.Flex.Wrap
            gap: Tk.Theme.space.sm
            Tk.Button {
                readonly property var command: dialog.host.actions.entry("calcEditRangesRefreshAction")
                objectName: "editRangesRefresh"
                text: command ? command.plainText : ""
                iconName: command ? command.iconName : ""
                enabled: command && command.enabled
                onClicked: dialog.manager.runCommand("calcEditRangesRefreshAction")
            }
            Tk.Button {
                objectName: "editRangesProtectSheet"
                visible: !dialog.editing && !dialog.state.protectedSheet
                text: qsTr("Protect Sheet…")
                onClicked: { dialog.close(); dialog.host.actions.trigger("calcProtectSheetAction") }
            }
        }
        Tk.ComboBox {
            objectName: "editRangesList"
            model: dialog.state.definitions || []
            textRole: "label"
            currentIndex: dialog.state.selected === undefined ? -1 : dialog.state.selected
            enabled: !dialog.editing && !dialog.state.stale
            onActivated: function(index) { dialog.manager.select(index) }
        }
        Tk.Notice {
            objectName: "editRangesEmpty"
            visible: (dialog.state.definitions || []).length === 0 && !dialog.editing
            text: qsTr("This sheet has no editable-range definitions. Choose New to add one.")
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            wrap: Tk.Flex.Wrap
            gap: Tk.Theme.space.sm
            visible: !dialog.editing
            Tk.Button {
                readonly property var command: dialog.host.actions.entry("calcEditRangeNewAction")
                objectName: "editRangeNew"
                text: command ? command.plainText : ""
                iconName: command ? command.iconName : ""
                enabled: command && command.enabled
                onClicked: dialog.manager.runCommand("calcEditRangeNewAction")
            }
            Tk.Button {
                readonly property var command: dialog.host.actions.entry("calcEditRangeModifyAction")
                objectName: "editRangeModify"
                text: command ? command.plainText : ""
                iconName: command ? command.iconName : ""
                enabled: command && command.enabled
                onClicked: dialog.manager.runCommand("calcEditRangeModifyAction")
            }
            Tk.Button {
                readonly property var command: dialog.host.actions.entry("calcEditRangeDeleteAction")
                objectName: "editRangeDelete"
                text: command ? command.plainText : ""
                iconName: command ? command.iconName : ""
                enabled: command && command.enabled
                onClicked: dialog.manager.runCommand("calcEditRangeDeleteAction")
            }
            Tk.Button {
                readonly property var command: dialog.host.actions.entry("calcEditRangeUnlockAction")
                objectName: "editRangeUnlock"
                text: command ? command.plainText : ""
                iconName: command ? command.iconName : ""
                enabled: command && command.enabled
                onClicked: dialog.manager.runCommand("calcEditRangeUnlockAction")
            }
            Tk.Button {
                readonly property var command: dialog.host.actions.entry("calcEditRangesRelockAction")
                objectName: "editRangesRelock"
                text: command ? command.plainText : ""
                iconName: command ? command.iconName : ""
                enabled: command && command.enabled
                onClicked: dialog.manager.runCommand("calcEditRangesRelockAction")
            }
        }
        Tk.Label {
            objectName: "editRangeStatus"
            visible: !dialog.editing && dialog.state.selected >= 0
            text: !dialog.state.contentProtected ? qsTr("Cell contents are unprotected on this sheet. These ranges take effect when cell protection is on.")
                : !dialog.current.known ? qsTr("The stored cell references cannot be read. Modify the definition on an unprotected sheet to replace them.")
                : !dialog.current.password ? qsTr("No range password: everyone can edit these cells when sheet protection is on.")
                : dialog.current.identityAllowed ? qsTr("Your signed-in Windows account may edit this range without its password.")
                : dialog.current.unlocked ? qsTr("This password range is unlocked for this session.") : qsTr("This range requires its password before editing.")
            wrapMode: Text.Wrap
        }
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            visible: dialog.editing
            Tk.PropertyRow {
                label: qsTr("Title")
                Tk.TextField { id: rangeTitle; objectName: "editRangeTitle"; maximumLength: 255 }
            }
            Tk.PropertyRow {
                label: qsTr("Refers to cells")
                Tk.TextField { id: references; objectName: "editRangeReferences" }
            }
            Tk.Button {
                readonly property var command: dialog.host.actions.entry("calcEditRangeUseSelectionAction")
                objectName: "editRangeUseSelection"
                text: command ? command.plainText : ""
                iconName: command ? command.iconName : ""
                enabled: command && command.enabled
                onClicked: dialog.manager.runCommand("calcEditRangeUseSelectionAction")
            }
            Tk.PropertyRow {
                label: qsTr("Password")
                Tk.ComboBox {
                    id: passwordOption
                    objectName: "editRangePasswordOption"
                    model: [{ label: qsTr("Keep existing password"), value: "keep" },
                        { label: qsTr("Set a new password"), value: "set" }, { label: qsTr("No password"), value: "none" }]
                    textRole: "label"
                }
            }
            Tk.PropertyRow {
                visible: passwordOption.currentIndex === 1
                label: qsTr("New password")
                Tk.TextField { id: password; objectName: "editRangePassword"; maximumLength: 255; echoMode: TextInput.Password }
            }
            Tk.PropertyRow {
                visible: passwordOption.currentIndex === 1
                label: qsTr("Confirm password")
                Tk.TextField { id: confirm; objectName: "editRangeConfirm"; maximumLength: 255; echoMode: TextInput.Password; onAccepted: dialog.save() }
            }
            Tk.Flex {
                direction: Tk.Flex.Row
                wrap: Tk.Flex.Wrap
                gap: Tk.Theme.space.sm
                Tk.Button { objectName: "editRangeSave"; text: qsTr("Save Range"); enabled: !dialog.state.refusal; onClicked: dialog.save() }
                Tk.Button {
                readonly property var command: dialog.host.actions.entry("calcEditRangeCancelEditAction")
                objectName: "editRangeCancelEdit"
                text: command ? command.plainText : ""
                iconName: command ? command.iconName : ""
                enabled: command && command.enabled
                onClicked: dialog.manager.runCommand("calcEditRangeCancelEditAction")
            }
            }
        }
        Tk.Notice {
            objectName: "editRangesRefusal"
            visible: text.length > 0
            text: dialog.state.refusal || ""
        }
        Tk.Notice {
            objectName: "editRangesError"
            variant: "warning"
            visible: text.length > 0
            text: dialog.state.error || ""
        }
        Tk.Button {
            objectName: "editRangePermissions"
            readonly property var command: dialog.host.actions.entry("calcEditRangePermissionsAction")
            text: command ? command.plainText : ""
            iconName: command ? command.iconName : ""
            enabled: command && command.enabled
            onClicked: dialog.manager.runCommand("calcEditRangePermissionsAction")
        }
        Tk.Label {
            text: qsTr("Sheet and range protection prevent accidental edits; they do not encrypt cell data.")
            color: Tk.Theme.color.textMuted
            wrapMode: Text.Wrap
        }
    }
}
