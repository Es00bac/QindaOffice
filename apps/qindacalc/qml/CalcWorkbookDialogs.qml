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
    property WorkbookPropertiesDialog properties: WorkbookPropertiesDialog { host: root.host; hostItem: root.hostItem }
    property DocumentThemeDialog theme: DocumentThemeDialog { host: root.host; hostItem: root.hostItem }
    property Tk.MessageDialog problem: Tk.MessageDialog {
        objectName: "workbookToolsProblem"
        hostItem: root.hostItem
        title: qsTr("Workbook")
        primaryText: qsTr("OK")
        secondaryText: ""
    }
    property Dialogs.FileDialog backgroundFile: Dialogs.FileDialog {
        objectName: "sheetBackgroundFileDialog"
        title: qsTr("Sheet Background — Display Only")
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.gif *.bmp *.webp *.tif *.tiff *.svg)"), qsTr("All files (*)")]
        onAccepted: root.report(root.host.workbookTools.chooseBackground(selectedFile))
    }
    property Dialogs.FileDialog themeFile: Dialogs.FileDialog {
        objectName: "documentThemeFileDialog"
        title: qsTr("Browse for Themes")
        nameFilters: [qsTr("Document themes (*.thmx *.xml *.xlsx *.xltx *.docx *.pptx)"), qsTr("All files (*)")]
        onAccepted: root.report(root.host.workbookTools.importTheme(selectedFile))
    }
    property Dialogs.FileDialog effectsFile: Dialogs.FileDialog {
        objectName: "documentThemeEffectsFileDialog"
        title: qsTr("Choose Theme Effects")
        nameFilters: [qsTr("Document themes (*.thmx *.xml *.xlsx *.xltx *.docx *.pptx)"), qsTr("All files (*)")]
        onAccepted: root.report(root.host.workbookTools.importThemeEffects(selectedFile))
    }
    property Dialogs.FileDialog themeSave: Dialogs.FileDialog {
        objectName: "documentThemeSaveDialog"
        title: qsTr("Save Current Theme")
        fileMode: Dialogs.FileDialog.SaveFile
        defaultSuffix: "thmx"
        nameFilters: [qsTr("Office Theme (*.thmx)")]
        onAccepted: root.report(root.host.workbookTools.exportTheme(selectedFile))
    }
    property Connections requests: Connections {
        target: root.host.workbookTools
        function onPropertiesRequested() { root.properties.load(); root.properties.open() }
        function onThemeRequested(tab) { root.theme.load(tab); root.theme.open() }
        function onThemeImportRequested() { root.themeFile.open() }
        function onThemeEffectsImportRequested() { root.effectsFile.open() }
        function onThemeExportRequested() { root.themeSave.open() }
        function onBackgroundRequested() { root.backgroundFile.open() }
    }
}
