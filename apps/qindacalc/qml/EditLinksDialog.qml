// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs as Dialogs
import QindaTK as Tk
import QindaOffice.Calc

// Data ▸ Queries & Connections ▸ Edit Links (M103, D-119), Excel's dialog:
// the workbook's links to other workbooks — source file, type, update mode,
// status — with Update Values (the source is re-read and the cached values
// refreshed), Change Source (a workbook chosen in the file dialog), Open
// Source (a new QindaCalc window) and Break Link (the formulas that use the
// source become their values). Each change is one undo step (CalcLinks).
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var sources: []
    property int selected: -1
    property string note: ""
    property string noteVariant: "info"
    readonly property var current: dialog.selected >= 0 && dialog.selected < dialog.sources.length
                                    ? dialog.sources[dialog.selected] : null
    readonly property bool usable: dialog.current !== null && dialog.current.updatable === true

    objectName: "editLinksDialog"
    title: qsTr("Edit Links")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.4
    primaryText: qsTr("Close")
    secondaryText: ""

    function load() {
        dialog.sources = dialog.host.links.sources()
        dialog.selected = dialog.sources.length > 0 ? Math.min(Math.max(0, dialog.selected), dialog.sources.length - 1) : -1
        dialog.note = ""
    }
    // The list follows undo and every other change while the dialog is up.
    function refresh() {
        if (!dialog.visible) return
        dialog.sources = dialog.host.links.sources()
        if (dialog.selected >= dialog.sources.length) dialog.selected = dialog.sources.length - 1
    }
    function say(message, variant) {
        dialog.note = message
        dialog.noteVariant = variant
    }
    function report(problem, done) {
        dialog.refresh()
        if (problem.length > 0) dialog.say(problem, "warning")
        else dialog.say(done, "success")
    }

    Connections { target: dialog.host.links; function onLinksChanged() { dialog.refresh() } }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.SectionHeader { title: qsTr("Source files"); count: String(dialog.sources.length) }
        Tk.Scroll {
            objectName: "editLinksList"
            implicitHeight: Tk.Theme.size.row * 5
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: 0
                Repeater {
                    model: dialog.sources
                    Tk.ListRow {
                        required property var modelData
                        required property int index
                        objectName: "editLink_" + index
                        text: modelData.source
                        secondaryText: modelData.type + " · " + modelData.status
                        selected: dialog.selected === index
                        onClicked: dialog.selected = index
                    }
                }
                Tk.Caption {
                    visible: dialog.sources.length === 0
                    muted: true
                    text: qsTr("This workbook contains no links to other workbooks.")
                }
            }
        }
        Tk.KeyValue { objectName: "editLinkType"; key: qsTr("Type"); mono: false; value: dialog.current ? dialog.current.type : "" }
        Tk.KeyValue { objectName: "editLinkUpdate"; key: qsTr("Update"); mono: false; value: dialog.current ? dialog.current.update : "" }
        Tk.KeyValue { objectName: "editLinkStatus"; key: qsTr("Status"); mono: false; value: dialog.current ? dialog.current.status : "" }
        Tk.KeyValue {
            objectName: "editLinkSheets"
            visible: dialog.current !== null && dialog.current.sheets.length > 0
            key: qsTr("Values saved for")
            mono: false
            value: dialog.current ? dialog.current.sheets : ""
        }
        Tk.Notice {
            objectName: "editLinksNote"
            visible: dialog.note.length > 0
            variant: dialog.noteVariant
            text: dialog.note
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            wrap: Tk.Flex.Wrap
            Tk.Button {
                objectName: "editLinkUpdateValues"; small: true; iconName: "refresh-cw"; text: qsTr("Update Values")
                available: dialog.usable
                onClicked: dialog.report(dialog.host.links.updateValues([dialog.current.index]), qsTr("The values were updated."))
            }
            Tk.Button {
                objectName: "editLinkChangeSource"; small: true; iconName: "folder-open"; text: qsTr("Change Source…")
                available: dialog.usable
                onClicked: { sourceFile.currentFolder = dialog.host.links.sourceFolder(dialog.current.index); sourceFile.open() }
            }
            Tk.Button {
                objectName: "editLinkOpenSource"; small: true; iconName: "external-link"; text: qsTr("Open Source")
                available: dialog.usable
                onClicked: {
                    const problem = dialog.host.links.openSource(dialog.current.index)
                    if (problem.length > 0) dialog.say(problem, "warning")
                }
            }
            Tk.Button {
                objectName: "editLinkBreak"; small: true; iconName: "unlink"; text: qsTr("Break Link")
                available: dialog.usable
                onClicked: { breakConfirm.index = dialog.current.index; breakConfirm.source = dialog.current.source; breakConfirm.open() }
            }
        }
    }

    Dialogs.FileDialog {
        id: sourceFile
        objectName: "changeSourceDialog"
        title: qsTr("Change Source")
        nameFilters: [qsTr("Excel workbooks (*.xlsx *.xlsm)"), qsTr("All files (*)")]
        onAccepted: dialog.report(dialog.host.links.changeSource(dialog.current.index, selectedFile), qsTr("The source was changed and its values updated."))
    }
    Tk.MessageDialog {
        id: breakConfirm
        objectName: "breakLinkDialog"
        property int index: -1
        property string source: ""
        hostItem: dialog.hostItem
        title: qsTr("Break Link")
        variant: "warning"
        destructive: true
        text: qsTr("Break the link to “%1”? Every formula that uses it becomes the value it shows now. Undo brings them back.").arg(source)
        primaryText: qsTr("Break Link")
        onAccepted: {
            const problem = dialog.host.links.breakLink(index)
            dialog.report(problem, qsTr("The link was broken."))
            if (problem.length === 0 && dialog.sources.length === 0) dialog.selected = -1
        }
    }
}
