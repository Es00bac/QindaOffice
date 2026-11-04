// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Data ▸ Sort (M108, D-125): Excel's Sort dialog. Levels (Add, Delete, Copy,
// Move Up / Down; at most 64), each on a Column (a Row when sorting left to
// right), sorted on Cell Values, Cell Color, Font Color or Conditional
// Formatting Icon, in an Order — A to Z, Z to A, a custom list, or a colour or
// icon On Top / On Bottom — with "My data has headers" and Options (case
// sensitive, left to right). One undo step; the data's refusals (merged cells
// of different sizes, an array) show here and keep the dialog open.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var state: ({})
    property var levels: []
    property var columns: []
    property var lists: []
    property bool hasHeader: true
    property bool caseSensitive: false
    property bool leftToRight: false
    property int selected: 0
    property string error: ""
    // What each key offers (colours, icons, data kind), by key; cleared when
    // the range, the headers or the orientation change.
    property var choices: ({})
    property bool reopen: false

    // Options… and Order ▸ Custom List… are dialogs of their own, seated beside
    // this one (CalcDataDialogs.qml); they answer through setOptions / setList.
    signal optionsRequested()
    signal customListRequested(int level)

    readonly property var sortOnNames: [qsTr("Cell Values"), qsTr("Cell Color"), qsTr("Font Color"), qsTr("Conditional Formatting Icon")]
    readonly property var sortOnKeys: ["value", "cellColor", "fontColor", "icon"]

    objectName: "sortDialog"
    title: qsTr("Sort")
    subtitle: dialog.state.range || ""
    dialogWidth: Tk.Theme.size.dialogWidth * 1.55
    primaryText: qsTr("OK")
    primaryEnabled: dialog.levels.length > 0
    onClosed: if (dialog.reopen) {
        dialog.reopen = false
        dialog.open()
    }

    function load() {
        dialog.state = dialog.host.sortDialogState()
        dialog.levels = dialog.state.levels || []
        dialog.columns = dialog.state.columns || []
        dialog.lists = dialog.state.lists || []
        dialog.hasHeader = dialog.state.hasHeader === true
        dialog.caseSensitive = dialog.state.caseSensitive === true
        dialog.leftToRight = false
        dialog.selected = 0
        dialog.choices = ({})
        dialog.error = ""
    }
    function head() {
        return { range: dialog.state.range, hasHeader: dialog.hasHeader, leftToRight: dialog.leftToRight,
                 caseSensitive: dialog.caseSensitive }
    }
    function refreshColumns() {
        dialog.choices = ({})
        dialog.columns = dialog.host.sortColumns(dialog.head())
        // A level whose key left the range names the first column again.
        const first = dialog.columns.length > 0 ? dialog.columns[0].index : 0
        const last = dialog.columns.length > 0 ? dialog.columns[dialog.columns.length - 1].index : 0
        dialog.levels = dialog.levels.map(function(l) {
            return (l.key < first || l.key > last) ? Object.assign({}, l, { key: first }) : l
        })
    }
    function choicesFor(key) {
        // AGENT-GUARD: filled in place - this runs inside the Order boxes' bindings, and assigning
        // the property here would make each of them depend on its own result (a binding loop).
        if (dialog.choices[key] === undefined) {
            dialog.choices[key] = dialog.host.sortKeyChoices(dialog.head(), key)
        }
        return dialog.choices[key]
    }
    function change(i, patch) {
        const next = dialog.levels.slice()
        next[i] = Object.assign({}, next[i], patch)
        dialog.levels = next
    }
    function addLevel() {
        if (dialog.levels.length >= (dialog.state.maxLevels || 64)) return
        const key = dialog.columns.length > 0 ? dialog.columns[0].index : 0
        const next = dialog.levels.slice()
        next.splice(dialog.selected + 1, 0, { key: key, by: "value", descending: false, customList: [], color: "", iconSet: "", iconId: 0 })
        dialog.levels = next
        dialog.selected = dialog.selected + 1
    }
    function copyLevel() {
        if (dialog.levels.length >= (dialog.state.maxLevels || 64) || dialog.levels.length === 0) return
        const next = dialog.levels.slice()
        next.splice(dialog.selected + 1, 0, Object.assign({}, next[dialog.selected]))
        dialog.levels = next
        dialog.selected = dialog.selected + 1
    }
    function deleteLevel() {
        if (dialog.levels.length === 0) return
        const next = dialog.levels.slice()
        next.splice(dialog.selected, 1)
        dialog.levels = next
        dialog.selected = Math.max(0, Math.min(dialog.selected, next.length - 1))
    }
    function move(by) {
        const to = dialog.selected + by
        if (to < 0 || to >= dialog.levels.length) return
        const next = dialog.levels.slice()
        const level = next.splice(dialog.selected, 1)[0]
        next.splice(to, 0, level)
        dialog.levels = next
        dialog.selected = to
    }
    // The Order drop-down of a level: the labels, and what each one sets.
    function orders(level) {
        const info = dialog.choicesFor(level.key) || {}
        const out = []
        if (level.by === "value") {
            const kind = info.kind || "text"
            out.push({ label: kind === "date" ? qsTr("Oldest to Newest") : kind === "number" ? qsTr("Smallest to Largest") : qsTr("A to Z"),
                       patch: { descending: false, customList: [] } })
            out.push({ label: kind === "date" ? qsTr("Newest to Oldest") : kind === "number" ? qsTr("Largest to Smallest") : qsTr("Z to A"),
                       patch: { descending: true, customList: [] } })
            if ((level.customList || []).length > 0) {
                out.push({ label: level.customList.join(", "), patch: { descending: false, customList: level.customList } })
            }
            out.push({ label: qsTr("Custom List…"), custom: true })
        } else if (level.by === "icon") {
            for (const icon of (info.icons || [])) {
                out.push({ label: icon.set + " #" + (icon.index + 1), patch: { iconSet: icon.set, iconId: icon.index } })
            }
            if (info.noIcon) out.push({ label: qsTr("No Cell Icon"), patch: { iconSet: "", iconId: 99 } })
        } else {
            const cell = level.by === "cellColor"
            for (const c of (cell ? info.fillColors : info.fontColors) || []) {
                out.push({ label: c, color: c, patch: { color: c } })
            }
            if (cell ? info.noFill : info.noFontColor) {
                out.push({ label: cell ? qsTr("No Cell Color") : qsTr("Automatic"), patch: { color: "" } })
            }
        }
        return out
    }
    function orderIndex(level) {
        const list = dialog.orders(level)
        for (let i = 0; i < list.length; ++i) {
            const p = list[i].patch
            if (p === undefined) continue
            if (level.by === "value") {
                if ((level.customList || []).length > 0) { if (p.customList === level.customList) return i }
                else if (p.descending === level.descending && (p.customList || []).length === 0) return i
            } else if (level.by === "icon") {
                if (p.iconSet === level.iconSet && p.iconId === level.iconId) return i
            } else if (p.color === level.color) return i
        }
        return 0
    }
    function pickOrder(i, index) {
        const list = dialog.orders(dialog.levels[i])
        const entry = list[index]
        if (entry.custom) {
            dialog.customListRequested(i)
        } else {
            dialog.change(i, entry.patch)
        }
    }
    function setList(level, list) { dialog.change(level, { customList: list, descending: false }) }
    function setOptions(caseSensitive, leftToRight) {
        const changed = leftToRight !== dialog.leftToRight
        dialog.caseSensitive = caseSensitive
        dialog.leftToRight = leftToRight
        if (changed) {
            dialog.refreshColumns()
            dialog.levels = [{ key: dialog.columns.length > 0 ? dialog.columns[0].index : 0, by: "value", descending: false,
                               customList: [], color: "", iconSet: "", iconId: 0 }]
            dialog.selected = 0
        }
    }
    function setSortOn(i, by) {
        const base = { by: by, descending: false, customList: [], color: "", iconSet: "", iconId: 0 }
        dialog.change(i, base)
        // The first colour or icon of the key is the default choice.
        const level = dialog.levels[i]
        const list = dialog.orders(level)
        if (by !== "value" && list.length > 0) dialog.change(i, list[0].patch)
    }
    onAccepted: {
        const request = dialog.head()
        request.levels = dialog.levels
        const problem = dialog.host.applySort(request)
        if (problem.length > 0) {
            dialog.error = problem
            dialog.reopen = true
        }
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { objectName: "sortError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.Flex {
            objectName: "sortToolbar"
            direction: Tk.Flex.Row
            wrap: Tk.Flex.Wrap
            gap: Tk.Theme.space.xs
            Tk.Button { objectName: "sortAddLevel"; small: true; text: qsTr("Add Level"); iconName: "plus"
                available: dialog.levels.length < (dialog.state.maxLevels || 64); onClicked: dialog.addLevel() }
            Tk.Button { objectName: "sortDeleteLevel"; small: true; text: qsTr("Delete Level"); iconName: "minus"
                available: dialog.levels.length > 0; onClicked: dialog.deleteLevel() }
            Tk.Button { objectName: "sortCopyLevel"; small: true; text: qsTr("Copy Level"); iconName: "copy"
                available: dialog.levels.length > 0 && dialog.levels.length < (dialog.state.maxLevels || 64); onClicked: dialog.copyLevel() }
            Tk.Button { objectName: "sortMoveUp"; small: true; iconName: "arrow-up"; tooltip: qsTr("Move Up")
                available: dialog.selected > 0; onClicked: dialog.move(-1) }
            Tk.Button { objectName: "sortMoveDown"; small: true; iconName: "arrow-down"; tooltip: qsTr("Move Down")
                available: dialog.selected < dialog.levels.length - 1; onClicked: dialog.move(1) }
            Tk.Button { objectName: "sortOptionsButton"; small: true; text: qsTr("Options…"); onClicked: dialog.optionsRequested() }
            Tk.CheckBox {
                objectName: "sortHeaders"
                text: qsTr("My data has headers")
                checked: dialog.hasHeader
                onToggled: { dialog.hasHeader = checked; dialog.refreshColumns() }
            }
        }
        Tk.Scroll {
            implicitHeight: Math.min(Tk.Theme.size.row * 9, Math.max(Tk.Theme.size.row * 5, dialog.levels.length * (Tk.Theme.size.control * 2 + Tk.Theme.space.md * 2)))
            Tk.Flex {
                objectName: "sortLevels"
                direction: Tk.Flex.Column
                gap: Tk.Theme.space.xs
                Repeater {
                    model: dialog.levels.length
                    Tk.Box {
                        id: card
                        required property int index
                        readonly property var level: dialog.levels[index] || ({})
                        objectName: "sortLevel_" + index
                        padding: Tk.Theme.space.xs
                        color: dialog.selected === index ? Tk.Theme.color.controlActiveBg : "transparent"
                        borderWidth: Tk.Theme.size.border
                        borderColor: dialog.selected === index ? Tk.Theme.color.controlActiveBorder : Tk.Theme.color.divider
                        radius: Tk.Theme.radius.sm
                        TapHandler { onTapped: dialog.selected = card.index }
                        Tk.Flex {
                            direction: Tk.Flex.Column
                            gap: Tk.Theme.space.xs
                            Tk.Flex {
                                direction: Tk.Flex.Row
                                gap: Tk.Theme.space.xs
                                align: Tk.Flex.Center
                                Tk.Label { text: card.index === 0 ? dialog.leftToRight ? qsTr("Sort by row") : qsTr("Sort by") : qsTr("Then by"); Tk.Flex.shrink: 0; Tk.Flex.minWidth: 64 }
                                Tk.ComboBox {
                                    objectName: "sortColumn_" + card.index
                                    small: true
                                    Tk.Flex.grow: 1
                                    model: dialog.columns.map(function(c) { return c.name })
                                    currentIndex: {
                                        for (let i = 0; i < dialog.columns.length; ++i) if (dialog.columns[i].index === card.level.key) return i
                                        return 0
                                    }
                                    onActivated: function(i) { dialog.selected = card.index; dialog.change(card.index, { key: dialog.columns[i].index, customList: [], color: "", iconSet: "", iconId: 0 }) }
                                }
                            }
                            Tk.Flex {
                                direction: Tk.Flex.Row
                                gap: Tk.Theme.space.xs
                                Tk.ComboBox {
                                    objectName: "sortOn_" + card.index
                                    small: true
                                    Tk.Flex.grow: 1
                                    model: dialog.sortOnNames
                                    currentIndex: Math.max(0, dialog.sortOnKeys.indexOf(card.level.by))
                                    onActivated: function(i) { dialog.selected = card.index; dialog.setSortOn(card.index, dialog.sortOnKeys[i]) }
                                }
                                Tk.ComboBox {
                                    objectName: "sortOrder_" + card.index
                                    small: true
                                    Tk.Flex.grow: 1
                                    model: dialog.orders(card.level).map(function(o) { return o.label })
                                    currentIndex: dialog.orderIndex(card.level)
                                    onActivated: function(i) { dialog.selected = card.index; dialog.pickOrder(card.index, i) }
                                }
                                Tk.ComboBox {
                                    objectName: "sortPlace_" + card.index
                                    visible: card.level.by !== "value"
                                    small: true
                                    model: [qsTr("On Top"), qsTr("On Bottom")]
                                    currentIndex: card.level.descending ? 1 : 0
                                    onActivated: function(i) { dialog.selected = card.index; dialog.change(card.index, { descending: i === 1 }) }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
