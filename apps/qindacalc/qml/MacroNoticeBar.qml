// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// The message bar under the ribbon (M114, D-131): a workbook with macros
// opens with them disabled, as Excel's "SECURITY WARNING Macros have been
// disabled." Enable Content runs them for this document in this session;
// Trust this file also adds it to the owner's trusted documents (≤ 32,
// Developer ▸ Macro Security). Shown only while it has something to say.
Tk.Notice {
    id: bar

    required property CalcHost host

    objectName: "macroNoticeBar"
    visible: bar.host.macros.noticeVisible
    variant: "warning"
    title: qsTr("SECURITY WARNING")
    text: bar.host.macros.noticeText
    dismissible: true
    onDismissed: bar.host.macros.dismissNotice()

    actions: Tk.Flex {
        direction: Tk.Flex.Row
        gap: Tk.Theme.space.xs
        visible: bar.host.macros.canEnable
        Tk.Button {
            objectName: "enableContentButton"
            small: true
            text: qsTr("Enable Content")
            tooltip: qsTr("Run this workbook's macros until it is closed")
            onClicked: bar.host.macros.enableContent(false)
        }
        Tk.Button {
            objectName: "trustDocumentButton"
            small: true
            text: qsTr("Trust this file")
            tooltip: qsTr("Run this workbook's macros now and whenever it is opened")
            visible: bar.host.macros.canTrust
            onClicked: bar.host.macros.enableContent(true)
        }
    }
}
