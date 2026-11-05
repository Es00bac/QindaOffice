// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs as Dialogs
import QindaTK as Tk
import QindaOffice.Calc
Tk.Dialog {
    id: dialog
    required property CalcHost host
    property var draft: ({ colors: ({}) })
    property int tab: 0
    property string problem: ""
    property string colorKey: ""
    property bool reopen: false
    objectName: "documentThemeDialog"
    title: qsTr("Document Theme")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.5
    primaryText: qsTr("Apply")
    onClosed: if (reopen) { reopen = false; open() }
    function set(key, value) {
        if (draft[key] === value) return
        const next = Object.assign({}, draft)
        next[key] = value
        draft = next
    }
    function setColor(key, value) {
        const colors = Object.assign({}, draft.colors)
        colors[key] = value
        set("colors", colors)
    }
    function validColor(text) { return /^#[0-9a-fA-F]{6}$/.test(text || "") }
    function palette() {
        return Object.values(draft.colors || {}).filter(function(value) { return dialog.validColor(value) })
    }
    function load(which) {
        draft = host.workbookTools.themeState()
        tab = which
        problem = ""
        heading.currentIndex = host.fontFamilies.indexOf(draft.major)
        heading.editText = draft.major || ""
        body.currentIndex = host.fontFamilies.indexOf(draft.minor)
        body.editText = draft.minor || ""
    }
    onAccepted: {
        set("major", heading.editText)
        set("minor", body.editText)
        problem = host.workbookTools.applyTheme(draft)
        if (problem.length > 0) reopen = true
    }
    property Dialogs.ColorDialog colorPicker: Dialogs.ColorDialog {
        objectName: "themeColorPicker"
        title: qsTr("Theme Color")
        onAccepted: dialog.setColor(dialog.colorKey, selectedColor.toString())
    }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.PropertyRow {
            label: qsTr("Theme name")
            Tk.TextField { objectName: "documentThemeName"; text: dialog.draft.name || ""; onTextEdited: dialog.set("name", text) }
        }
        Tk.TabStrip {
            objectName: "documentThemeTabs"
            model: [qsTr("Colors"), qsTr("Fonts")]
            currentIndex: dialog.tab
            onTabActivated: function(index) { dialog.tab = index }
        }
        Tk.Notice { objectName: "documentThemeProblem"; visible: dialog.problem.length > 0; text: dialog.problem; variant: "danger" }
        Tk.Flex {
            visible: dialog.tab === 0
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.xs
            Repeater {
                model: [{ key: "lt1", label: qsTr("Light 1") }, { key: "dk1", label: qsTr("Dark 1") },
                        { key: "lt2", label: qsTr("Light 2") }, { key: "dk2", label: qsTr("Dark 2") },
                        { key: "accent1", label: qsTr("Accent 1") }, { key: "accent2", label: qsTr("Accent 2") },
                        { key: "accent3", label: qsTr("Accent 3") }, { key: "accent4", label: qsTr("Accent 4") },
                        { key: "accent5", label: qsTr("Accent 5") }, { key: "accent6", label: qsTr("Accent 6") },
                        { key: "hlink", label: qsTr("Hyperlink") }, { key: "folHlink", label: qsTr("Followed hyperlink") }]
                Tk.Flex {
                    id: colorRow
                    required property var modelData
                    gap: Tk.Theme.space.sm
                    Tk.Label { text: colorRow.modelData.label; Tk.Flex.grow: 1 }
                    Tk.ColorButton {
                        objectName: "themeColor_" + colorRow.modelData.key
                        color: dialog.validColor(dialog.draft.colors[colorRow.modelData.key])
                            ? dialog.draft.colors[colorRow.modelData.key] : Tk.Theme.color.surface
                        colors: dialog.palette()
                        onColorSelected: function(value) { dialog.setColor(colorRow.modelData.key, value.toString()) }
                        onCustomRequested: {
                            dialog.colorKey = colorRow.modelData.key
                            dialog.colorPicker.selectedColor = color
                            dialog.colorPicker.open()
                        }
                    }
                    Tk.TextField {
                        objectName: "themeColorText_" + colorRow.modelData.key
                        implicitWidth: Tk.Theme.size.controlSm * 4
                        mono: true
                        text: dialog.draft.colors[colorRow.modelData.key] || ""
                        onTextEdited: dialog.setColor(colorRow.modelData.key, text)
                    }
                }
            }
        }
        Tk.Flex {
            visible: dialog.tab === 1
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.PropertyRow {
                label: qsTr("Heading font")
                Tk.ComboBox {
                    id: heading
                    objectName: "themeHeadingFont"
                    editable: true
                    model: dialog.host.fontFamilies
                    onActivated: function(index) { dialog.set("major", model[index]) }
                }
            }
            Tk.PropertyRow {
                label: qsTr("Body font")
                Tk.ComboBox {
                    id: body
                    objectName: "themeBodyFont"
                    editable: true
                    model: dialog.host.fontFamilies
                    onActivated: function(index) { dialog.set("minor", model[index]) }
                }
            }
        }
        Tk.Label {
            objectName: "documentThemeEffectsName"
            text: qsTr("Effects: %1").arg(dialog.draft.effects || "")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }
        Tk.Label {
            muted: true
            text: qsTr("Theme colors and fonts update linked formatting. Explicit colors and fonts stay unchanged.")
            wrapMode: Text.Wrap
        }
    }
}
