// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk

// The checklist of an AutoFilter dropdown (M108, D-125): Select All over the
// column's values, each with a check box and its count, "(Blanks)" last — or,
// for a column of dates, the Year ▸ Month ▸ Day tree Excel shows — and a Search
// box that narrows the list to what contains the text and checks exactly
// that ("Select All Search Results"). AGENT-NOTE: one list with its own OK
// (FilterPopover.qml); a menu of checkable items would close on the first click.
Tk.Flex {
    id: list

    direction: Tk.Flex.Column
    gap: Tk.Theme.space.xs

    property var items: []            // [{key, label, depth, leaf, count, checked}] from the host
    property int blanks: 0
    property bool tree: false
    property var checkedKeys: ({})    // leaf key → checked
    property bool blankChecked: true
    property var collapsed: ({})      // node key → true
    property string query: ""
    property var snapshot: null       // the checks before a search began
    readonly property string blankKey: "\u0001blank"

    function load(state) {
        list.items = state.items || []
        list.blanks = state.blanks || 0
        list.tree = state.tree === true
        const map = {}
        for (const item of list.items) if (item.leaf) map[item.key] = item.checked === true
        list.checkedKeys = map
        list.blankChecked = state.blankChecked !== false
        list.collapsed = ({})
        list.query = ""
        list.snapshot = null
    }
    function leavesUnder(node) {
        if (node.leaf) return [node.key]
        const prefix = node.key.startsWith("y:") ? "d:" + node.key.slice(2) + "-" : "d:" + node.key.slice(2) + "-"
        const out = []
        for (const item of list.items) if (item.leaf && item.key.startsWith(prefix)) out.push(item.key)
        return out
    }
    // 0 none, 1 all, 2 some of the leaves under a node.
    function stateOf(node) {
        const leaves = list.leavesUnder(node)
        let on = 0
        for (const key of leaves) if (list.checkedKeys[key]) ++on
        return on === 0 ? 0 : on === leaves.length ? 1 : 2
    }
    function matches(node) {
        if (list.query.length === 0) return true
        const needle = list.query.toLowerCase()
        if (node.label.toLowerCase().indexOf(needle) >= 0) return true
        if (node.leaf) return false
        return list.leavesUnder(node).some(function(key) { return key.toLowerCase().indexOf(needle) >= 0 || list.labelOf(key).toLowerCase().indexOf(needle) >= 0 })
    }
    function labelOf(key) {
        for (const item of list.items) if (item.key === key) return item.label
        return key
    }
    // The nodes on screen: those the search keeps, with collapsed nodes' children folded away.
    readonly property var shown: {
        const out = []
        let hideBelow = 99
        for (const node of list.items) {
            if (node.depth > hideBelow) continue
            hideBelow = 99
            if (!list.matches(node)) continue
            out.push(node)
            if (!node.leaf && list.collapsed[node.key] === true && list.query.length === 0) hideBelow = node.depth
        }
        return out
    }
    readonly property bool blankShown: list.blanks > 0 && (list.query.length === 0 || qsTr("(Blanks)").toLowerCase().indexOf(list.query.toLowerCase()) >= 0)
    readonly property int checkedCount: {
        let n = 0
        for (const item of list.items) if (item.leaf && list.checkedKeys[item.key]) ++n
        return n + (list.blanks > 0 && list.blankChecked ? 1 : 0)
    }
    readonly property int total: {
        let n = 0
        for (const item of list.items) if (item.leaf) ++n
        return n + (list.blanks > 0 ? 1 : 0)
    }
    // Everything the search shows, or everything.
    function shownLeaves() {
        const out = []
        for (const node of list.items) if (node.leaf && list.matches(node)) out.push(node.key)
        return out
    }
    function setAll(on) {
        const map = Object.assign({}, list.checkedKeys)
        for (const key of list.query.length > 0 ? list.shownLeaves() : list.items.filter(function(n) { return n.leaf }).map(function(n) { return n.key })) map[key] = on
        list.checkedKeys = map
        if (list.blankShown) list.blankChecked = on
    }
    function toggleNode(node) {
        const on = list.stateOf(node) !== 1
        const map = Object.assign({}, list.checkedKeys)
        for (const key of list.leavesUnder(node)) map[key] = on
        list.checkedKeys = map
    }
    function search(text) {
        if (text.length > 0 && list.snapshot === null) list.snapshot = { keys: list.checkedKeys, blank: list.blankChecked }
        list.query = text
        if (text.length > 0) {
            // Excel checks exactly the search results.
            const map = {}
            const hit = {}
            for (const key of list.shownLeaves()) hit[key] = true
            for (const item of list.items) if (item.leaf) map[item.key] = hit[item.key] === true
            list.checkedKeys = map
            list.blankChecked = list.blankShown
        } else if (list.snapshot !== null) {
            list.checkedKeys = list.snapshot.keys
            list.blankChecked = list.snapshot.blank
            list.snapshot = null
        }
    }
    // The answer: the checked leaves (the search results while searching) and the blanks.
    function result() {
        const keys = []
        for (const item of list.items) if (item.leaf && list.checkedKeys[item.key]) keys.push(item.key)
        return { type: "values", checked: keys, blank: list.blanks > 0 && list.blankChecked }
    }

    Tk.SearchField {
        id: field
        objectName: "calcFilterSearch"
        small: true
        placeholderText: qsTr("Search")
        onSearched: function(text) { list.search(text) }
    }
    Tk.CheckBox {
        objectName: "calcFilterSelectAll"
        text: list.query.length > 0 ? qsTr("Select All Search Results") : qsTr("(Select All)")
        tristate: true
        checkState: list.checkedCount === 0 ? Qt.Unchecked : list.checkedCount === list.total ? Qt.Checked : Qt.PartiallyChecked
        onClicked: list.setAll(list.checkedCount < list.total)
    }
    Tk.Divider { }
    Tk.Scroll {
        objectName: "calcFilterList"
        implicitWidth: 220
        implicitHeight: Math.min(220, (list.shown.length + (list.blankShown ? 1 : 0)) * 22 + 4)
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: 0
            Repeater {
                model: list.shown
                Tk.Flex {
                    id: row
                    required property var modelData
                    direction: Tk.Flex.Row
                    gap: 0
                    align: Tk.Flex.Center
                    Item { Tk.Flex.shrink: 0; implicitWidth: row.modelData.depth * Tk.Theme.space.lg; implicitHeight: 1 }
                    Tk.IconButton {
                        visible: !row.modelData.leaf && list.query.length === 0
                        small: true
                        iconName: list.collapsed[row.modelData.key] === true ? "chevron-right" : "chevron-down"
                        tooltip: qsTr("Expand or collapse")
                        onClicked: { const m = Object.assign({}, list.collapsed); m[row.modelData.key] = !(m[row.modelData.key] === true); list.collapsed = m }
                    }
                    Item { visible: row.modelData.leaf && list.tree && list.query.length === 0; implicitWidth: Tk.Theme.size.controlSm; implicitHeight: 1 }
                    Tk.CheckBox {
                        objectName: "calcFilterValue_" + row.modelData.key
                        text: row.modelData.label.length > 0 ? row.modelData.label : qsTr("(empty)")
                        tristate: !row.modelData.leaf
                        checkState: { const s = list.stateOf(row.modelData); return s === 0 ? Qt.Unchecked : s === 1 ? Qt.Checked : Qt.PartiallyChecked }
                        onClicked: list.toggleNode(row.modelData)
                    }
                }
            }
            Tk.CheckBox {
                objectName: "calcFilterBlanks"
                visible: list.blankShown
                text: qsTr("(Blanks)")
                checked: list.blankChecked
                onToggled: list.blankChecked = checked
            }
        }
    }
}
