// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc
Tk.Dialog {
    id: dialog
    required property CalcHost host
    readonly property var manager: host.review.editRanges
    readonly property var state: manager.permissionState
    objectName: "editRangePermissionsDialog"
    title: qsTr("Range User Permissions")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.6
    primaryText: ""
    secondaryText: ""
    primaryEnabled: host.actions.entry("calcEditRangePermissionsAcceptAction").enabled
    onAccepted: { if (state.pending) manager.runCommand("calcEditRangePermissionsAcceptAction") }
    onRejected: { if (state.pending) manager.runCommand("calcEditRangePermissionsCancelAction") }
    onClosed: { if (state.pending) manager.runCommand("calcEditRangePermissionsCancelAction") }
    function load() { principal.text = "" }
    function resolve(name, sid) { if (principal.text.trim() === name) principal.text = sid }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Label {
            text: qsTr("Allow a Windows user or group to edit without the range password. Require Password removes that exemption. Without a range password, everyone can edit the range.")
            wrapMode: Text.Wrap
        }
        Tk.ComboBox {
            objectName: "editRangePermissionList"
            model: dialog.state.entries || []
            textRole: "label"
            currentIndex: dialog.state.selected
            onActivated: function(index) { dialog.manager.selectPermission(index); principal.text = model[index].sid }
        }
        Tk.Label {
            objectName: "editRangePermissionCount"
            visible: (dialog.state.entries || []).length > 0
            text: (dialog.state.entries || []).length === 1 ? qsTr("1 user/group permission") : qsTr("%1 user/group permissions").arg((dialog.state.entries || []).length)
            wrapMode: Text.Wrap
            color: Tk.Theme.color.textMuted
        }
        Tk.Label { visible: (dialog.state.entries || []).length === 0 && !dialog.state.problem; text: qsTr("No users or groups have a password exemption."); wrapMode: Text.Wrap }
        Tk.PropertyRow {
            visible: !dialog.state.readOnly
            label: qsTr("Account or SID")
            Tk.TextField { id: principal; objectName: "editRangePermissionPrincipal"; maximumLength: 1024; placeholderText: qsTr("DOMAIN\\account or S-1-5-21-…"); enabled: !dialog.state.checking }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            wrap: Tk.Flex.Wrap
            gap: Tk.Theme.space.sm
            visible: !dialog.state.readOnly
            Repeater {
                model: [{ id: "calcEditRangePermissionResolveAction", name: "editRangePermissionResolve" },
                    { id: "calcEditRangePermissionAllowAction", name: "editRangePermissionAllow" },
                    { id: "calcEditRangePermissionDenyAction", name: "editRangePermissionDeny" },
                    { id: "calcEditRangePermissionRemoveAction", name: "editRangePermissionRemove" }]
                Tk.Button {
                    required property var modelData
                    readonly property var command: dialog.host.actions.entry(modelData.id)
                    objectName: modelData.name
                    text: command ? command.plainText : ""
                    iconName: command ? command.iconName : ""
                    enabled: command && command.enabled
                    onClicked: dialog.manager.runCommand(modelData.id, { principal: principal.text })
                }
            }
        }
        Tk.Notice { objectName: "editRangePermissionProblem"; visible: text.length > 0; text: dialog.state.problem || "" }
        Tk.Notice { objectName: "editRangePermissionRefusal"; visible: text.length > 0; text: dialog.state.refusal || "" }
        Tk.Notice { objectName: "editRangePermissionError"; visible: text.length > 0; variant: "warning"; text: dialog.state.error || "" }
        Tk.Label { objectName: "editRangePermissionIdentity"; text: dialog.state.identity || ""; wrapMode: Text.Wrap }
        Tk.Button {
            readonly property var command: dialog.host.actions.entry("calcEditRangesIdentityAction")
            objectName: "editRangePermissionIdentityRefresh"
            text: command ? command.plainText : ""
            iconName: command ? command.iconName : ""
            enabled: command && command.enabled
            onClicked: dialog.manager.runCommand("calcEditRangesIdentityAction")
        }
        Tk.Label { visible: !dialog.state.readOnly; text: qsTr("Choose Done, then Save Range to keep permission changes."); wrapMode: Text.Wrap; color: Tk.Theme.color.textMuted }
        Tk.Flex {
            direction: Tk.Flex.Row
            wrap: Tk.Flex.Wrap
            gap: Tk.Theme.space.sm
            Repeater {
                model: [{ id: "calcEditRangePermissionsAcceptAction", name: "editRangePermissionsDone" },
                    { id: "calcEditRangePermissionsCancelAction", name: "editRangePermissionsCancel" }]
                Tk.Button {
                    required property var modelData
                    readonly property var command: dialog.host.actions.entry(modelData.id)
                    objectName: modelData.name
                    text: command ? command.plainText : ""
                    iconName: command ? command.iconName : ""
                    enabled: command && command.enabled
                    onClicked: dialog.manager.runCommand(modelData.id)
                }
            }
        }
    }
}
