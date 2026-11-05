// SPDX-License-Identifier: GPL-3.0-or-later
// The repeated fields read this popup's draft, not an instantiator's context.
pragma ComponentBehavior: Bound
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

Tk.Dialog {
    id: pictureDialog
    required property CalcHost host
    readonly property var tools: host.pictureTools
    property var base: ({})
    property var changes: ({})
    readonly property var values: Object.assign({}, base, changes)
    property int tab: 0
    property int unit: 0
    readonly property real factor: unit === 0 ? 96 / 2.54 : unit === 1 ? 96 : 1
    readonly property string unitLabel: [" cm", " in", " px"][unit]
    property string problem: ""
    property bool reopen: false
    onClosed: if (reopen) { reopen = false; open() }
    objectName: "pictureFormatDialog"
    title: qsTr("Format Picture")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.3
    primaryText: qsTr("OK")
    primaryEnabled: base.id !== undefined
    function load() { base = tools.beginFormat(); changes = ({}); problem = ""; tab = 0 }
    function set(key, value) {
        const next = Object.assign({}, changes)
        next[key] = value
        if (values.lockAspect && key === "width" && values.width > 0)
            next.height = value * values.height / values.width
        if (values.lockAspect && key === "height" && values.height > 0)
            next.width = value * values.width / values.height
        changes = next
    }
    onAccepted: {
        problem = tools.apply(base.id, changes)
        if (problem.length > 0) reopen = true
    }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.ComboBox {
            objectName: "pictureObjectChoice"
            model: pictureDialog.tools.objects
            textRole: "label"
            currentIndex: pictureDialog.tools.objects.findIndex(function(p) { return String(p.id) === String(pictureDialog.base.id) })
            onActivated: function(index) { pictureDialog.tools.select(pictureDialog.tools.objects[index].id); pictureDialog.load() }
        }
        Tk.TabStrip {
            objectName: "pictureFormatTabs"
            model: [qsTr("Size & Position"), qsTr("Crop"), qsTr("Properties")]
            currentIndex: pictureDialog.tab
            onTabActivated: function(index) { pictureDialog.tab = index }
        }
        Tk.Notice { objectName: "pictureFormatProblem"; visible: pictureDialog.problem.length > 0; text: pictureDialog.problem; variant: "danger" }
        Tk.Flex {
            visible: pictureDialog.tab === 0
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.ComboBox {
                objectName: "pictureUnits"
                model: [qsTr("Centimeters"), qsTr("Inches"), qsTr("Pixels")]
                currentIndex: pictureDialog.unit
                onActivated: function(index) { pictureDialog.unit = index }
            }
            Repeater {
                model: [{ key: "width", label: qsTr("Width") }, { key: "height", label: qsTr("Height") },
                        { key: "x", label: qsTr("Left") }, { key: "y", label: qsTr("Top") }]
                delegate: Tk.Flex {
                    id: sizeRow
                    required property var modelData
                    readonly property var form: pictureDialog
                    gap: Tk.Theme.space.sm
                    Tk.Label { text: sizeRow.modelData.label; Tk.Flex.grow: 1 }
                    Tk.NumberField {
                        objectName: "picture_" + sizeRow.modelData.key
                        from: 0; to: 1e9; decimals: 3; stepSize: pictureDialog.unit === 2 ? 1 : 0.1
                        suffix: pictureDialog.unitLabel
                        value: sizeRow.form ? (sizeRow.form.values[sizeRow.modelData.key] || 0) / sizeRow.form.factor : 0
                        onValueModified: function(value) { sizeRow.form.set(sizeRow.modelData.key, value * sizeRow.form.factor) }
                    }
                }
            }
            Tk.CheckBox { objectName: "pictureLockAspect"; text: qsTr("Lock aspect ratio"); checked: pictureDialog.values.lockAspect === true; onToggled: pictureDialog.set("lockAspect", checked) }
            Tk.Flex {
                gap: Tk.Theme.space.sm
                Tk.Label { text: qsTr("Rotation"); Tk.Flex.grow: 1 }
                Tk.NumberField {
                    objectName: "pictureRotation"; from: -360; to: 360; decimals: 2; suffix: "°"
                    value: pictureDialog.values.rotation || 0
                    onValueModified: function(value) { pictureDialog.set("rotation", value) }
                }
            }
            Tk.CheckBox { objectName: "pictureFlipH"; text: qsTr("Flip horizontal"); checked: pictureDialog.values.flipH === true; onToggled: pictureDialog.set("flipH", checked) }
            Tk.CheckBox { objectName: "pictureFlipV"; text: qsTr("Flip vertical"); checked: pictureDialog.values.flipV === true; onToggled: pictureDialog.set("flipV", checked) }
        }
        Tk.Flex {
            visible: pictureDialog.tab === 1
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.Label { text: qsTr("Crop from each edge as a percentage of the original picture. Negative values add space."); wrapMode: Text.WordWrap }
            Repeater {
                model: [{ key: "cropLeft", label: qsTr("Left") }, { key: "cropTop", label: qsTr("Top") },
                        { key: "cropRight", label: qsTr("Right") }, { key: "cropBottom", label: qsTr("Bottom") }]
                delegate: Tk.Flex {
                    id: cropRow
                    required property var modelData
                    readonly property var form: pictureDialog
                    gap: Tk.Theme.space.sm
                    Tk.Label { text: cropRow.modelData.label; Tk.Flex.grow: 1 }
                    Tk.NumberField {
                        objectName: "picture_" + cropRow.modelData.key
                        from: -2147483.647; to: 2147483.647; decimals: 2; suffix: " %"
                        value: cropRow.form ? (cropRow.form.values[cropRow.modelData.key] || 0) * 100 : 0
                        onValueModified: function(value) { cropRow.form.set(cropRow.modelData.key, value / 100) }
                    }
                }
            }
        }
        Tk.Flex {
            visible: pictureDialog.tab === 2
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.Label { text: qsTr("Name") }
            Tk.TextField { objectName: "pictureName"; text: pictureDialog.values.name || ""; onTextEdited: pictureDialog.set("name", text) }
            Tk.ComboBox {
                objectName: "picturePlacement"
                model: [qsTr("Move and size with cells"), qsTr("Move but don't size with cells"), qsTr("Don't move or size with cells")]
                currentIndex: [1, 0, 2].indexOf(pictureDialog.values.placement || 0)
                onActivated: function(index) { pictureDialog.set("placement", [1, 0, 2][index]) }
            }
            Tk.CheckBox { objectName: "pictureLocked"; text: qsTr("Locked when the worksheet is protected"); checked: pictureDialog.values.locked === true; onToggled: pictureDialog.set("locked", checked) }
            Tk.CheckBox { objectName: "picturePrint"; text: qsTr("Print picture"); checked: pictureDialog.values.printable === true; onToggled: pictureDialog.set("printable", checked) }
            Tk.CheckBox { objectName: "pictureHidden"; text: qsTr("Hidden"); checked: pictureDialog.values.hidden === true; onToggled: pictureDialog.set("hidden", checked) }
            Tk.Label { text: qsTr("Alt text title") }
            Tk.TextField { objectName: "pictureAltTitle"; text: pictureDialog.values.title || ""; onTextEdited: pictureDialog.set("title", text) }
            Tk.Label { text: qsTr("Alt text description") }
            Tk.TextArea { objectName: "pictureAltDescription"; text: pictureDialog.values.description || ""; onTextChanged: if (activeFocus) pictureDialog.set("description", text) }
            Tk.CheckBox { objectName: "pictureDecorative"; text: qsTr("Mark as decorative"); checked: pictureDialog.values.decorative === true; onToggled: pictureDialog.set("decorative", checked) }
        }
    }
}
