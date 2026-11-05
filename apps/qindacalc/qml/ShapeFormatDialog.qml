// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs as Dialogs
import QindaTK as Tk
import QindaOffice.Calc
Tk.Dialog {
    id: dialog
    required property CalcHost host
    readonly property var tools: host.shapeTools
    property var base: ({})
    property var changes: ({})
    readonly property var values: Object.assign({}, base, changes)
    property int tab: 0
    property string problem: ""
    property string colorProperty: "fillColor"
    property bool reopen: false
    objectName: "shapeFormatDialog"
    title: qsTr("Format Shape")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.3
    primaryText: qsTr("OK")
    primaryEnabled: base.id !== undefined
    function load() { base = tools.beginFormat(); changes = ({}); problem = ""; tab = 0 }
    function set(key, value) {
        const next = Object.assign({}, changes)
        next[key] = value
        if (values.lockAspect && key === "width" && values.width > 0) next.height = value * values.height / values.width
        if (values.lockAspect && key === "height" && values.height > 0) next.width = value * values.width / values.height
        changes = next
    }
    onClosed: if (reopen) { reopen = false; open() }
    onAccepted: { problem = tools.apply(base.id, changes); reopen = problem.length > 0 }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.ComboBox {
            objectName: "shapeObjectChoice"
            model: dialog.tools.objects; textRole: "label"
            currentIndex: model.findIndex(function(entry) { return String(entry.id) === String(dialog.base.id) })
            onActivated: function(index) { dialog.tools.select(dialog.tools.objects[index].id); dialog.load() }
        }
        Tk.TabStrip {
            objectName: "shapeFormatTabs"
            model: [qsTr("Style"), qsTr("Text"), qsTr("Size"), qsTr("Properties")]
            currentIndex: dialog.tab
            onTabActivated: function(index) { dialog.tab = index }
        }
        Tk.Notice { objectName: "shapeFormatProblem"; visible: dialog.problem.length > 0; text: dialog.problem; variant: "danger" }
        Tk.Flex {
            visible: dialog.tab === 0
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.PropertyRow {
                label: qsTr("Geometry")
                Tk.ComboBox {
                    objectName: "shapeGeometry"
                    model: dialog.tools.presets; textRole: "label"
                    currentIndex: model.findIndex(function(entry) { return entry.id === dialog.values.geometry })
                    onActivated: function(index) { dialog.set("geometry", dialog.tools.presets[index].id) }
                }
            }
            Repeater {
                model: [{ key: "fillColor", label: qsTr("Fill") }, { key: "strokeColor", label: qsTr("Outline") }]
                delegate: Tk.PropertyRow {
                    id: colorRow
                    required property var modelData
                    label: modelData.label
                    Tk.ColorButton {
                        id: colorButton
                        objectName: "shape_" + colorRow.modelData.key
                        noColorEntry: true
                        Binding { target: colorButton; property: "color"; value: dialog.values[colorRow.modelData.key] || "transparent" }
                        Binding { target: colorButton; property: "colorMode"; value: colorButton.color.a === 0 ? "none" : "color" }
                        onColorSelected: function(color) { dialog.set(colorRow.modelData.key, color.toString()) }
                        onNoColorSelected: dialog.set(colorRow.modelData.key, "transparent")
                        onCustomRequested: { dialog.colorProperty = colorRow.modelData.key; customColor.open() }
                    }
                }
            }
            Tk.PropertyRow {
                label: qsTr("Outline width")
                Tk.NumberField { objectName: "shapeStrokeWidth"; from: 0; to: 1584; decimals: 2; stepSize: 0.25; suffix: " pt"; value: dialog.values.strokeWidth || 0; onValueModified: function(value) { dialog.set("strokeWidth", value) } }
            }
            Tk.PropertyRow {
                label: qsTr("Dash")
                Tk.ComboBox {
                    objectName: "shapeDash"
                    readonly property var ids: ["", "dot", "dash", "lgDash", "dashDot", "lgDashDotDot"]
                    model: [qsTr("Solid"), qsTr("Dot"), qsTr("Dash"), qsTr("Long dash"), qsTr("Dash dot"), qsTr("Dash dot dot")]
                    currentIndex: Math.max(0, ids.indexOf(dialog.values.strokeDash || ""))
                    onActivated: function(index) { dialog.set("strokeDash", ids[index]) }
                }
            }
            Repeater {
                model: [{ key: "startArrow", label: qsTr("Start arrow") }, { key: "endArrow", label: qsTr("End arrow") }]
                delegate: Tk.PropertyRow {
                    id: arrowRow
                    required property var modelData
                    label: modelData.label
                    Tk.ComboBox {
                        objectName: "shape_" + arrowRow.modelData.key
                        readonly property var ids: ["none", "triangle", "stealth", "diamond", "oval", "arrow"]
                        model: [qsTr("None"), qsTr("Triangle"), qsTr("Stealth"), qsTr("Diamond"), qsTr("Oval"), qsTr("Arrow")]
                        currentIndex: Math.max(0, ids.indexOf(dialog.values[arrowRow.modelData.key] || "none"))
                        onActivated: function(index) { dialog.set(arrowRow.modelData.key, ids[index]) }
                    }
                }
            }
        }
        Tk.Flex {
            visible: dialog.tab === 1
            enabled: dialog.values.canEditText === true
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.TextArea {
                objectName: "shapeText"
                rows: 3
                text: dialog.values.text || ""
                onTextChanged: if (activeFocus) dialog.set("text", text)
            }
            Tk.PropertyRow {
                label: qsTr("Font")
                Tk.TextField { objectName: "shapeFontFamily"; text: dialog.values.fontFamily || ""; onTextEdited: dialog.set("fontFamily", text) }
            }
            Tk.PropertyRow {
                label: qsTr("Size")
                Tk.NumberField { objectName: "shapeFontSize"; from: 1; to: 4000; decimals: 1; suffix: " pt"; value: dialog.values.fontSize || 11; onValueModified: function(value) { dialog.set("fontSize", value) } }
            }
            Tk.Flex {
                wrap: Tk.Flex.Wrap
                gap: Tk.Theme.space.sm
                Tk.CheckBox { objectName: "shapeBold"; text: qsTr("Bold"); checked: dialog.values.bold === true; onToggled: dialog.set("bold", checked) }
                Tk.CheckBox { objectName: "shapeItalic"; text: qsTr("Italic"); checked: dialog.values.italic === true; onToggled: dialog.set("italic", checked) }
                Tk.CheckBox { objectName: "shapeUnderline"; text: qsTr("Underline"); checked: !!dialog.values.underline && dialog.values.underline !== "none"; onToggled: dialog.set("underline", checked ? "sng" : "none") }
                Tk.ColorButton {
                    id: fontColorButton
                    objectName: "shapeFontColor"
                    Binding { target: fontColorButton; property: "color"; value: dialog.values.fontColor || "black" }
                    onColorSelected: function(color) { dialog.set("fontColor", color.toString()) }
                    onCustomRequested: { dialog.colorProperty = "fontColor"; customColor.open() }
                }
            }
            Tk.CheckBox { objectName: "shapeTextWrap"; text: qsTr("Wrap text in shape"); checked: dialog.values.wrap !== false; onToggled: dialog.set("wrap", checked) }
            Tk.PropertyRow {
                label: qsTr("Vertical alignment")
                Tk.ComboBox { objectName: "shapeTextAnchor"; model: [qsTr("Top"), qsTr("Middle"), qsTr("Bottom"), qsTr("Justified"), qsTr("Distributed")]; currentIndex: dialog.values.verticalAlignment || 0; onActivated: function(index) { dialog.set("verticalAlignment", index) } }
            }
            Tk.PropertyRow {
                label: qsTr("Autofit")
                Tk.ComboBox { objectName: "shapeAutoFit"; model: [qsTr("Do not autofit"), qsTr("Shrink text on overflow"), qsTr("Resize shape to fit text")]; currentIndex: dialog.values.autoFit || 0; onActivated: function(index) { dialog.set("autoFit", index) } }
            }
        }
        Tk.Flex {
            visible: dialog.tab === 2
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Repeater {
                model: [{ key: "width", label: qsTr("Width") }, { key: "height", label: qsTr("Height") }, { key: "x", label: qsTr("Left") }, { key: "y", label: qsTr("Top") }]
                delegate: Tk.PropertyRow {
                    id: sizeRow
                    required property var modelData
                    label: modelData.label
                    Tk.NumberField { objectName: "shape_" + sizeRow.modelData.key; from: 0; to: 1e9; decimals: 3; suffix: " px"; value: dialog.values[sizeRow.modelData.key] || 0; onValueModified: function(value) { dialog.set(sizeRow.modelData.key, value) } }
                }
            }
            Tk.CheckBox { objectName: "shapeLockAspect"; text: qsTr("Lock aspect ratio"); checked: dialog.values.lockAspect === true; onToggled: dialog.set("lockAspect", checked) }
            Tk.PropertyRow {
                label: qsTr("Rotation")
                Tk.NumberField { objectName: "shapeRotation"; from: -360; to: 360; decimals: 2; suffix: "°"; value: dialog.values.rotation || 0; onValueModified: function(value) { dialog.set("rotation", value) } }
            }
            Tk.CheckBox { objectName: "shapeFlipH"; text: qsTr("Flip horizontal"); checked: dialog.values.flipH === true; onToggled: dialog.set("flipH", checked) }
            Tk.CheckBox { objectName: "shapeFlipV"; text: qsTr("Flip vertical"); checked: dialog.values.flipV === true; onToggled: dialog.set("flipV", checked) }
        }
        Tk.Flex {
            visible: dialog.tab === 3
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.PropertyRow { label: qsTr("Name"); Tk.TextField { objectName: "shapeName"; text: dialog.values.name || ""; onTextEdited: dialog.set("name", text) } }
            Tk.PropertyRow { label: qsTr("Alt title"); Tk.TextField { objectName: "shapeAltTitle"; text: dialog.values.title || ""; onTextEdited: dialog.set("title", text) } }
            Tk.TextArea {
                objectName: "shapeAltDescription"
                placeholderText: qsTr("Describe this object's purpose")
                tooltip: qsTr("Alt description")
                text: dialog.values.description || ""
                onTextChanged: if (activeFocus) dialog.set("description", text)
            }
            Tk.CheckBox { objectName: "shapeDecorative"; text: qsTr("Mark as decorative"); checked: dialog.values.decorative === true; onToggled: dialog.set("decorative", checked) }
            Tk.ComboBox { objectName: "shapePlacement"; model: [qsTr("Move with cells"), qsTr("Move and size with cells"), qsTr("Do not move or size with cells")]; currentIndex: dialog.values.placement || 0; onActivated: function(index) { dialog.set("placement", index) } }
            Tk.CheckBox { objectName: "shapeLocked"; text: qsTr("Locked when sheet is protected"); checked: dialog.values.locked !== false; onToggled: dialog.set("locked", checked) }
            Tk.CheckBox { objectName: "shapePrintable"; text: qsTr("Print object"); checked: dialog.values.printable !== false; onToggled: dialog.set("printable", checked) }
            Tk.CheckBox { objectName: "shapeHidden"; text: qsTr("Hidden"); checked: dialog.values.hidden === true; onToggled: dialog.set("hidden", checked) }
        }
    }
    property Dialogs.ColorDialog customColor: Dialogs.ColorDialog {
        title: qsTr("Shape Color")
        onAccepted: dialog.set(dialog.colorProperty, selectedColor.toString())
    }
}
