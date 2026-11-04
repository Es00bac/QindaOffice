// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// The notice bar of a workbook whose text queries refresh by themselves (when
// it opens, or every N minutes): M108 (D-125). It reads none of their files
// until the user says Enable, like the links to other workbooks above it
// (calc_queries.h, AGENT-CONTRACT consent); Not Now keeps working with the
// data saved in the file.
Tk.Notice {
    id: notice

    required property CalcHost host

    objectName: "queriesNotice"
    visible: notice.host.queries.refreshPrompt
    variant: "warning"
    title: qsTr("Data connections")
    text: qsTr("This workbook is set to refresh data from text files by itself. Enable that to read them now and as set, or keep working with the data saved in this file.")
    actions: [
        Tk.Button {
            objectName: "queriesNoticeEnable"
            small: true
            variant: "accent"
            text: qsTr("Enable")
            onClicked: notice.host.queries.answerPrompt(true)
        },
        Tk.Button {
            objectName: "queriesNoticeKeep"
            small: true
            text: qsTr("Not Now")
            onClicked: notice.host.queries.answerPrompt(false)
        }
    ]
}
