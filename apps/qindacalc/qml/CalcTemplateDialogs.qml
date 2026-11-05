// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs as Dialogs
import QindaTK as Tk
import QindaOffice.Calc
QtObject {
    id: root
    required property CalcHost host
    property Item hostItem: null
    function report(error) { if (error.length) { problem.text = error; problem.open() } }
    property TemplateGalleryDialog gallery: TemplateGalleryDialog { host: root.host; hostItem: root.hostItem }
    property Tk.MessageDialog problem: Tk.MessageDialog {
        objectName: "templateProblem"
        hostItem: root.hostItem
        title: qsTr("Template")
        primaryText: qsTr("OK")
        secondaryText: ""
    }
    property Dialogs.FileDialog browse: Dialogs.FileDialog {
        objectName: "templateBrowseFileDialog"
        title: qsTr("New from Template")
        nameFilters: [qsTr("Excel templates and workbooks (*.xltx *.xltm *.xlsx *.xlsm)"), qsTr("Text starters (*.csv *.tsv)")]
        onAccepted: root.report(root.host.templates.open(selectedFile))
    }
    property Dialogs.FileDialog save: Dialogs.FileDialog {
        objectName: "templateSaveFileDialog"
        title: qsTr("Save as Template")
        fileMode: Dialogs.FileDialog.SaveFile
        defaultSuffix: "xltx"
        nameFilters: [qsTr("Excel Template (*.xltx)"), qsTr("Excel Macro-Enabled Template (*.xltm)")]
        onAccepted: root.report(root.host.templates.save(selectedFile))
    }
    property Connections requests: Connections {
        target: root.host.templates
        function onGalleryRequested() { root.gallery.load(); root.gallery.open() }
        function onBrowseRequested() { root.browse.open() }
        function onSaveRequested() {
            const macros = root.host.templates.hasMacros()
            root.save.defaultSuffix = macros ? "xltm" : "xltx"
            root.save.nameFilters = macros ? [qsTr("Excel Macro-Enabled Template (*.xltm)")]
                : [qsTr("Excel Template (*.xltx)"), qsTr("Excel Macro-Enabled Template (*.xltm)")]
            root.save.currentFolder = root.host.templates.directory()
            root.save.open()
        }
    }
}
