// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc
Tk.Dialog {
    id: dialog
    required property CalcHost host
    readonly property var manager: host.review.editRanges
    readonly property var state: manager.unlockState
    objectName: "editRangeUnlockDialog"
    title: qsTr("Unlock Editable Range")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.4
    primaryText: ""
    secondaryText: qsTr("Cancel")
    onOpened: { password.text = ""; password.forceActiveFocus(Qt.TabFocusReason) }
    onClosed: { password.text = ""; if (state.pending) manager.runCommand("calcEditRangeCancelUnlockAction") }
    function submit() {
        manager.runCommand("calcEditRangeSubmitPasswordAction", { password: password.text })
        password.text = ""
        password.forceActiveFocus(Qt.TabFocusReason)
    }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Label { objectName: "editRangeUnlockLocation"; text: dialog.state.location || ""; textFormat: Text.PlainText; wrapMode: Text.Wrap }
        Tk.Label {
            text: qsTr("Enter a range password to continue editing these protected cells. The rest of the sheet stays protected.")
            wrapMode: Text.Wrap
        }
        Tk.ComboBox {
            objectName: "editRangeUnlockChoice"
            model: dialog.state.ranges || []
            textRole: "label"
            enabled: !dialog.state.checking && !dialog.state.stale
            currentIndex: dialog.state.index || 0
            onActivated: function(index) { password.text = ""; dialog.manager.selectUnlock(index) }
        }
        Tk.PropertyRow {
            label: qsTr("Range password")
            Tk.TextField { id: password; objectName: "editRangeUnlockPassword"; maximumLength: 255; echoMode: TextInput.Password; onAccepted: dialog.submit() }
        }
        Tk.Label { objectName: "editRangeUnlockIdentity"; text: dialog.state.identity || ""; visible: text.length > 0; wrapMode: Text.Wrap }
        Tk.Button { objectName: "editRangeUnlockSubmit"; text: dialog.state.checking ? qsTr("Checking password…") : qsTr("Unlock and Continue"); enabled: !dialog.state.stale && !dialog.state.checking; onClicked: dialog.submit() }
        Tk.Notice { objectName: "editRangeUnlockError"; variant: "warning"; text: dialog.state.error || ""; visible: text.length > 0 }
    }
}
