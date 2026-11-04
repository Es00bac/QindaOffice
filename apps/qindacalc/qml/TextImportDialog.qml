// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Data ▸ From Text/CSV (M108, D-125): the file the owner chose, previewed as
// Excel's import window shows it — File Origin and delimiter detected, the
// first rows split and their columns typed — and Load, to a new worksheet or
// to a cell of this one, as a table whose connection (a legacy text query)
// Refresh and Refresh All read again. The file was read when it was chosen;
// nothing else reads it.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var info: ({})
    property var preview: ({})
    property var origins: []
    property string error: ""
    property bool reopen: false
    readonly property int shownRows: 30
    readonly property int shownColumns: 10

    objectName: "textImportDialog"
    title: dialog.info.fileName || qsTr("From Text/CSV")
    subtitle: dialog.info.path || ""
    dialogWidth: Tk.Theme.size.dialogWidth * 1.9
    primaryText: qsTr("Load")
    primaryEnabled: dialog.info.ok === true && (dialog.preview.error || "").length === 0
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    function format() {
        return {
            codePage: dialog.origins.length > 0 ? dialog.origins[origin.currentIndex].codePage : 65001,
            comma: comma.checked, tab: tabBox.checked, semicolon: semicolon.checked, space: spaceBox.checked,
            other: otherBox.checked ? otherField.text : "", consecutive: consecutive.checked,
            qualifier: qualifier.currentIndex === 0 ? "\"" : qualifier.currentIndex === 1 ? "'" : "",
            firstRow: parseInt(startRow.text) || 1, header: header.checked, detection: [1, 2, 0][detection.currentIndex]
        }
    }
    function refresh() {
        dialog.preview = dialog.info.ok === true ? dialog.host.queries.previewWith(dialog.format()) : ({})
    }
    // The owner chose `url` (the file dialog, or a test): read it, detect, open.
    function loadFile(url) {
        dialog.info = dialog.host.queries.openFile(url)
        dialog.error = dialog.info.ok === true ? "" : (dialog.info.error || "")
        dialog.origins = dialog.info.origins || []
        if (dialog.info.ok === true) {
            const f = dialog.info.format
            for (let i = 0; i < dialog.origins.length; ++i) {
                if (dialog.origins[i].codePage === f.codePage) origin.currentIndex = i
            }
            comma.checked = f.comma; tabBox.checked = f.tab; semicolon.checked = f.semicolon; spaceBox.checked = f.space
            otherBox.checked = f.other.length > 0; otherField.text = f.other
            consecutive.checked = f.consecutive
            qualifier.currentIndex = f.qualifier === "\"" ? 0 : f.qualifier === "'" ? 1 : 2
            header.checked = f.header; startRow.text = String(f.firstRow); detection.currentIndex = [2, 0, 1][f.detection]
            newSheet.checked = true
            location.text = "$A$1"
            dialog.preview = dialog.info.preview
        } else {
            dialog.preview = ({})
        }
        dialog.open()
    }
    onAccepted: {
        const answer = dialog.format()
        answer.where = newSheet.checked ? 0 : 1
        answer.location = location.text
        const problem = dialog.host.queries.load(answer)
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }
    onRejected: dialog.host.queries.closeFile()

    function glyph(kind) {
        return { number: "1.2", percent: "%", date: qsTr("Date"), datetime: qsTr("Date/Time"), boolean: qsTr("T/F"), text: "ABC" }[kind] || "ABC"
    }

    Tk.Scroll {
        implicitHeight: Tk.Theme.size.row * 17
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.Notice { objectName: "textImportError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
            Tk.Notice {
                objectName: "textImportNotice"
                visible: dialog.error.length === 0 && (dialog.preview.error || "").length > 0
                variant: "warning"
                text: dialog.preview.error || ""
            }
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.md
                wrap: Tk.Flex.Wrap
                Tk.PropertyRow {
                    label: qsTr("File Origin")
                    Tk.ComboBox {
                        id: origin; objectName: "textImportOrigin"; small: true
                        model: dialog.origins.map(function(o) { return o.name })
                        onActivated: dialog.refresh()
                    }
                }
                Tk.PropertyRow {
                    label: qsTr("Data Type Detection")
                    Tk.ComboBox {
                        id: detection; objectName: "textImportDetection"; small: true
                        model: [qsTr("Based on first 200 rows"), qsTr("Based on entire dataset"), qsTr("Do not detect data types")]
                        onActivated: dialog.refresh()
                    }
                }
            }
            Tk.SectionHeader { title: qsTr("Delimiter") }
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.md
                wrap: Tk.Flex.Wrap
                Tk.CheckBox { id: comma; objectName: "textImportComma"; text: qsTr("Comma"); onToggled: dialog.refresh() }
                Tk.CheckBox { id: tabBox; objectName: "textImportTab"; text: qsTr("Tab"); onToggled: dialog.refresh() }
                Tk.CheckBox { id: semicolon; objectName: "textImportSemicolon"; text: qsTr("Semicolon"); onToggled: dialog.refresh() }
                Tk.CheckBox { id: spaceBox; objectName: "textImportSpace"; text: qsTr("Space"); onToggled: dialog.refresh() }
                Tk.CheckBox { id: otherBox; objectName: "textImportOther"; text: qsTr("Other"); onToggled: dialog.refresh() }
                Tk.TextField { id: otherField; objectName: "textImportOtherChar"; mono: true; small: true; enabled: otherBox.checked; implicitWidth: 40; maximumLength: 1; onTextEdited: dialog.refresh() }
                Tk.CheckBox { id: consecutive; objectName: "textImportConsecutive"; text: qsTr("Treat consecutive delimiters as one"); onToggled: dialog.refresh() }
            }
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.md
                wrap: Tk.Flex.Wrap
                Tk.PropertyRow {
                    label: qsTr("Text qualifier")
                    Tk.ComboBox { id: qualifier; objectName: "textImportQualifier"; small: true; model: [qsTr("Double quote (\")"), qsTr("Single quote (')"), qsTr("None")]; onActivated: dialog.refresh() }
                }
                Tk.PropertyRow {
                    label: qsTr("Start at row")
                    Tk.TextField { id: startRow; objectName: "textImportStartRow"; mono: true; small: true; implicitWidth: 56; text: "1"; onTextEdited: dialog.refresh() }
                }
                Tk.CheckBox { id: header; objectName: "textImportHeader"; text: qsTr("My data has headers"); checked: true; onToggled: dialog.refresh() }
            }
            Tk.SectionHeader { title: qsTr("Preview"); count: String((dialog.preview.rows || []).length) + ((dialog.preview.truncated === true) ? "+" : "") }
            Tk.Scroll {
                objectName: "textImportPreview"
                implicitHeight: Tk.Theme.size.row * 7
                Tk.Flex {
                    direction: Tk.Flex.Column
                    gap: 0
                    Tk.Flex {
                        direction: Tk.Flex.Row
                        gap: 0
                        Repeater {
                            model: (dialog.preview.columns || []).slice(0, dialog.shownColumns)
                            Tk.Flex {
                                id: columnBox
                                required property var modelData
                                required property int index
                                objectName: "textImportColumn_" + index
                                direction: Tk.Flex.Column
                                gap: 0
                                implicitWidth: Tk.Theme.size.row * 4
                                Tk.Label { text: modelData.name; font.weight: Font.DemiBold; elide: Text.ElideRight; Tk.Flex.grow: 1 }
                                Tk.Caption { text: dialog.glyph(modelData.kind) }
                                Repeater {
                                    model: (dialog.preview.rows || []).slice(0, dialog.shownRows)
                                    Tk.Label {
                                        required property var modelData
                                        required property int index
                                        text: modelData[columnBox.index] === undefined ? "" : modelData[columnBox.index]
                                        elide: Text.ElideRight
                                    }
                                }
                            }
                        }
                    }
                }
            }
            Tk.Caption {
                visible: (dialog.preview.columns || []).length > dialog.shownColumns
                text: qsTr("%n more column(s) load too.", "", (dialog.preview.columns || []).length - dialog.shownColumns)
            }
            Tk.SectionHeader { title: qsTr("Load to") }
            Tk.RadioButton { id: newSheet; objectName: "textImportNewSheet"; text: qsTr("A table on a new worksheet"); checked: true; onToggled: existing.checked = !checked }
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.xs
                Tk.RadioButton { id: existing; objectName: "textImportExisting"; text: qsTr("A table at this cell"); onToggled: newSheet.checked = !checked }
                Tk.TextField { id: location; objectName: "textImportLocation"; mono: true; small: true; enabled: existing.checked; text: "$A$1"; Tk.Flex.grow: 1 }
            }
        }
    }
}
