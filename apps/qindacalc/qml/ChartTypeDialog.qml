// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Chart Design ▸ Change Chart Type (M105, D-122), Excel's dialog: every family
// and kind replaces the chart's type (every series becomes it), and Combo
// draws each series as a kind of its own — columns with a line, areas under
// columns — with a "Secondary Axis" box per series for a second value axis.
// One undo step; CalcCharts::applyChangeType says when a kind cannot take the
// data.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    readonly property var tools: host.chartTools
    property var families: []
    property string family: "column"
    property string kindId: ""
    // Combo: [{index, name, kindId, secondary}]
    property var combo: []
    readonly property bool comboOn: family === "combo"
    // The kinds a combination may use (2-D, one plot each).
    property var comboKinds: []
    readonly property var familyKinds: {
        for (let i = 0; i < families.length; ++i) if (families[i].id === family) return families[i].kinds
        return []
    }

    objectName: "chartTypeDialog"
    title: qsTr("Change Chart Type")
    dialogWidth: 720
    primaryText: qsTr("OK")
    primaryEnabled: comboOn ? combo.length > 0 : kindId.length > 0
    onAccepted: {
        const answer = dialog.tools.applyChangeType(dialog.comboOn ? "" : dialog.kindId, dialog.comboOn ? dialog.combo : [])
        if (answer.length > 0) dialog.host.showStatusMessage(answer, 8000)
    }

    function load() {
        const all = tools.families().filter(function(f) { return f.id !== "combo" })
        families = all.concat([{ id: "combo", label: qsTr("Combo"), kinds: [] }])
        const flat = []
        for (const f of all) {
            if (["column", "bar", "line", "area", "scatter"].indexOf(f.id) < 0) continue
            for (const k of f.kinds) if (!k.threeD) flat.push(k)
        }
        comboKinds = flat
        const state = tools.changeTypeState()
        combo = state.series || []
        kindId = state.kindId || ""
        family = state.kindId && state.kindId.length > 0 ? familyOf(state.kindId) : "combo"
    }
    function familyOf(id) {
        for (let i = 0; i < families.length; ++i)
            for (let k = 0; k < families[i].kinds.length; ++k)
                if (families[i].kinds[k].id === id) return families[i].id
        return "column"
    }
    function setCombo(position, key, value) {
        const next = combo.slice()
        const copy = Object.assign({}, next[position])
        copy[key] = value
        next[position] = copy
        combo = next
    }
    function kindIndex(id) {
        for (let i = 0; i < comboKinds.length; ++i) if (comboKinds[i].id === id) return i
        return 0
    }

    Tk.Flex {
        direction: Tk.Flex.Row
        gap: Tk.Theme.space.md
        Tk.Scroll {
            implicitHeight: Tk.Theme.size.row * 8
            Tk.Flex.basis: Tk.Theme.size.row * 5
            Tk.Flex.shrink: 0
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: 0
                Repeater {
                    model: dialog.families
                    Tk.ListRow {
                        required property var modelData
                        objectName: "chartTypeFamily_" + modelData.id
                        text: modelData.label
                        selected: dialog.family === modelData.id
                        onClicked: {
                            dialog.family = modelData.id
                            if (modelData.kinds.length > 0 && dialog.familyOf(dialog.kindId) !== modelData.id) dialog.kindId = modelData.kinds[0].id
                        }
                    }
                }
            }
        }
        Tk.Grid {
            visible: !dialog.comboOn
            columns: "1fr 1fr"
            gap: Tk.Theme.space.xs
            Tk.Flex.grow: 1
            Repeater {
                model: dialog.comboOn ? [] : dialog.familyKinds
                Tk.Card {
                    required property var modelData
                    objectName: "chartTypeKind_" + modelData.id
                    interactive: true
                    selected: dialog.kindId === modelData.id
                    padding: Tk.Theme.space.xs
                    tooltip: modelData.label
                    onClicked: dialog.kindId = modelData.id
                    Tk.Flex {
                        direction: Tk.Flex.Row
                        gap: Tk.Theme.space.xs
                        align: Tk.Flex.Center
                        Tk.Icon { name: modelData.icon; size: 16 }
                        Tk.Label { text: modelData.label; Tk.Flex.grow: 1; Tk.Flex.shrink: 1 }
                    }
                }
            }
        }
        Tk.Flex {
            visible: dialog.comboOn
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.xs
            Tk.Flex.grow: 1
            Tk.SectionHeader { title: qsTr("Choose the chart type and axis for your data series") }
            Repeater {
                model: dialog.comboOn ? dialog.combo : []
                Tk.Flex {
                    required property var modelData
                    required property int index
                    direction: Tk.Flex.Row
                    gap: Tk.Theme.space.sm
                    align: Tk.Flex.Center
                    Tk.Label { text: modelData.name; Tk.Flex.basis: 120; Tk.Flex.shrink: 1; elide: Text.ElideRight }
                    Tk.ComboBox {
                        objectName: "chartTypeSeriesKind_" + index
                        Tk.Flex.grow: 1
                        model: dialog.comboKinds
                        textRole: "label"
                        currentIndex: dialog.kindIndex(modelData.kindId)
                        onActivated: function(i) { dialog.setCombo(index, "kindId", dialog.comboKinds[i].id) }
                    }
                    Tk.CheckBox {
                        objectName: "chartTypeSeriesSecondary_" + index
                        text: qsTr("Secondary Axis")
                        checked: modelData.secondary === true
                        onToggled: dialog.setCombo(index, "secondary", checked)
                    }
                }
            }
        }
    }
}
