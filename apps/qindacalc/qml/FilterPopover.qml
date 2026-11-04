// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk

// The AutoFilter dropdown (M108, D-125), as Excel's: Sort A to Z / Z to A /
// by Color, Clear Filter From "<column>", Filter by Color, Text / Number /
// Date Filters (Equals … Custom Filter …, Top 10, Above / Below Average, the
// date periods), and under them the checklist with Search (FilterValueList.qml)
// and OK / Cancel. Every choice is a signal the window answers: `choice`
// applies a criterion, `sortChosen` sorts, `dialogRequested` opens the Custom
// AutoFilter, Between or Top 10 dialog. AGENT-NOTE: one popover with its own
// OK — a menu of checkable entries would close on the first click, so picking
// three values would take three trips.
Tk.Popover {
    id: popover

    property int column: -1
    property var state: ({})
    // "sort" or "filter": what a pick in the colour list does.
    property string colorMode: "filter"

    signal choice(int column, var choice)
    signal sortChosen(int column, var how)
    signal dialogRequested(string kind, int column, int preset)

    objectName: "calcFilterMenu"
    padding: Tk.Theme.space.xs

    // The Custom AutoFilter operators the submenus preset (CustomChoice in filter_text.h).
    readonly property int equals: 0
    readonly property int notEquals: 1
    readonly property int greater: 2
    readonly property int greaterOrEqual: 3
    readonly property int less: 4
    readonly property int lessOrEqual: 5
    readonly property int beginsWith: 6
    readonly property int endsWith: 8
    readonly property int contains: 10
    readonly property int notContains: 11

    readonly property string typeTitle: state.kind === "date" ? qsTr("Date Filters")
        : state.kind === "number" ? qsTr("Number Filters") : qsTr("Text Filters")
    readonly property bool hasColors: (state.fillColors || []).length > 1 || (state.fontColors || []).length > 1
        || ((state.fillColors || []).length > 0 && state.noFill === true) || ((state.fontColors || []).length > 0 && state.noFontColor === true)
        || (state.icons || []).length > 0

    function show(column, state, point) {
        popover.column = column
        popover.state = state
        values.load(state)
        popover.x = point.x
        popover.y = point.y
        popover.open()
    }
    function dynamic(name) { popover.choice(popover.column, { type: "dynamic", name: name }); popover.close() }
    function ask(kind, preset) { popover.dialogRequested(kind, popover.column, preset); popover.close() }
    function pickColor(cell, color) {
        if (popover.colorMode === "sort") {
            popover.sortChosen(popover.column, { by: cell ? "cellColor" : "fontColor", color: color })
        } else {
            popover.choice(popover.column, { type: "color", cellColor: cell, color: color })
        }
        colors.close()
        popover.close()
    }
    function pickIcon(icon) {
        if (popover.colorMode === "sort") {
            popover.sortChosen(popover.column, { by: "icon", set: icon.set, index: icon.index })
        } else {
            popover.choice(popover.column, { type: "icon", set: icon.set, index: icon.index })
        }
        colors.close()
        popover.close()
    }
    function openColors(mode, anchor) {
        popover.colorMode = mode
        colors.anchorItem = anchor
        colors.open()
    }

    component Command: Tk.ListRow {
        property bool submenu: false
        implicitWidth: 220
        trailing: Tk.Icon { visible: parent !== null && submenu; name: "chevron-right"; implicitWidth: 12; implicitHeight: 12 }
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: 0
        Command {
            objectName: "calcFilterSortAscending"
            text: popover.state.kind === "date" ? qsTr("Sort Oldest to Newest") : popover.state.kind === "number" ? qsTr("Sort Smallest to Largest") : qsTr("Sort A to Z")
            iconName: "arrow-up-a-z"
            active: popover.state.sorted === 1
            onClicked: { popover.sortChosen(popover.column, { by: "value", descending: false }); popover.close() }
        }
        Command {
            objectName: "calcFilterSortDescending"
            text: popover.state.kind === "date" ? qsTr("Sort Newest to Oldest") : popover.state.kind === "number" ? qsTr("Sort Largest to Smallest") : qsTr("Sort Z to A")
            iconName: "arrow-down-z-a"
            active: popover.state.sorted === -1
            onClicked: { popover.sortChosen(popover.column, { by: "value", descending: true }); popover.close() }
        }
        Command {
            id: sortColor
            objectName: "calcFilterSortByColor"
            submenu: true
            visible: popover.hasColors
            text: qsTr("Sort by Color")
            iconName: "palette"
            onClicked: popover.openColors("sort", sortColor)
        }
        Tk.Divider { }
        Command {
            objectName: "calcFilterClearColumn"
            text: qsTr("Clear Filter From “%1”").arg(popover.state.title || "")
            iconName: "eraser"
            enabled: popover.state.filtered === true
            onClicked: { popover.choice(popover.column, { type: "clear" }); popover.close() }
        }
        Command {
            id: filterColor
            objectName: "calcFilterByColor"
            submenu: true
            visible: popover.hasColors
            text: qsTr("Filter by Color")
            iconName: "paintbrush"
            onClicked: popover.openColors("filter", filterColor)
        }
        Command {
            id: typeRow
            objectName: "calcFilterTypeFilters"
            submenu: true
            text: popover.typeTitle
            iconName: "filter"
            onClicked: typeMenu.popup(typeRow, typeRow.width - 4, 0)
        }
        Tk.Divider { }
        FilterValueList { id: values; objectName: "calcFilterValues" }
        Tk.Flex {
            objectName: "calcFilterButtons"
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            Tk.Spacer { }
            Tk.Button { objectName: "calcFilterCancel"; text: qsTr("Cancel"); small: true; onClicked: popover.close() }
            Tk.Button {
                objectName: "calcFilterOk"
                text: qsTr("OK")
                small: true
                variant: "accent"
                enabled: values.checkedCount > 0
                onClicked: { popover.choice(popover.column, values.result()); popover.close() }
            }
        }
    }

    // Text Filters, Number Filters, Date Filters: {label, run: [kind, preset or name]}.
    readonly property var menuEntries: {
        const custom = function(label, preset) { return { label: label, run: ["custom", preset] } }
        const dyn = function(label, name) { return { label: label, run: ["dynamic", name] } }
        if (popover.state.kind === "text") {
            return [custom(qsTr("Equals…"), popover.equals), custom(qsTr("Does Not Equal…"), popover.notEquals),
                    custom(qsTr("Begins With…"), popover.beginsWith), custom(qsTr("Ends With…"), popover.endsWith),
                    custom(qsTr("Contains…"), popover.contains), custom(qsTr("Does Not Contain…"), popover.notContains)]
        }
        if (popover.state.kind === "number") {
            return [custom(qsTr("Equals…"), popover.equals), custom(qsTr("Does Not Equal…"), popover.notEquals),
                    custom(qsTr("Greater Than…"), popover.greater), custom(qsTr("Greater Than Or Equal To…"), popover.greaterOrEqual),
                    custom(qsTr("Less Than…"), popover.less), custom(qsTr("Less Than Or Equal To…"), popover.lessOrEqual),
                    { label: qsTr("Between…"), run: ["between", 0] }, { label: qsTr("Top 10…"), run: ["top10", 0] },
                    dyn(qsTr("Above Average"), "aboveAverage"), dyn(qsTr("Below Average"), "belowAverage")]
        }
        return [custom(qsTr("Equals…"), popover.equals), custom(qsTr("Before…"), popover.less), custom(qsTr("After…"), popover.greater),
                { label: qsTr("Between…"), run: ["between", 0] },
                dyn(qsTr("Tomorrow"), "tomorrow"), dyn(qsTr("Today"), "today"), dyn(qsTr("Yesterday"), "yesterday"),
                dyn(qsTr("Next Week"), "nextWeek"), dyn(qsTr("This Week"), "thisWeek"), dyn(qsTr("Last Week"), "lastWeek"),
                dyn(qsTr("Next Month"), "nextMonth"), dyn(qsTr("This Month"), "thisMonth"), dyn(qsTr("Last Month"), "lastMonth"),
                dyn(qsTr("Next Quarter"), "nextQuarter"), dyn(qsTr("This Quarter"), "thisQuarter"), dyn(qsTr("Last Quarter"), "lastQuarter"),
                dyn(qsTr("Next Year"), "nextYear"), dyn(qsTr("This Year"), "thisYear"), dyn(qsTr("Last Year"), "lastYear"),
                dyn(qsTr("Year to Date"), "yearToDate")]
    }
    function run(entry) {
        if (entry.run[0] === "dynamic") popover.dynamic(entry.run[1])
        else popover.ask(entry.run[0], entry.run[1])
    }
    Tk.Menu {
        id: typeMenu
        objectName: "calcFilterTypeMenu"
        Repeater {
            model: popover.menuEntries
            delegate: Tk.MenuItem {
                required property var modelData
                objectName: "calcFilterEntry_" + (modelData.run[0] === "dynamic" ? modelData.run[1] : modelData.label)
                text: modelData.label
                onTriggered: popover.run(modelData)
            }
        }
        Tk.Menu {
            title: qsTr("All Dates in the Period")
            enabled: popover.state.kind === "date"
            Repeater {
                model: popover.state.kind === "date" ? [["Q1", qsTr("Quarter 1")], ["Q2", qsTr("Quarter 2")], ["Q3", qsTr("Quarter 3")],
                        ["Q4", qsTr("Quarter 4")], ["M1", qsTr("January")], ["M2", qsTr("February")], ["M3", qsTr("March")],
                        ["M4", qsTr("April")], ["M5", qsTr("May")], ["M6", qsTr("June")], ["M7", qsTr("July")], ["M8", qsTr("August")],
                        ["M9", qsTr("September")], ["M10", qsTr("October")], ["M11", qsTr("November")], ["M12", qsTr("December")]] : []
                delegate: Tk.MenuItem {
                    required property var modelData
                    objectName: "calcFilterPeriod_" + modelData[0]
                    text: modelData[1]
                    onTriggered: popover.dynamic(modelData[0])
                }
            }
        }
        Tk.MenuSeparator { }
        Tk.MenuItem { text: qsTr("Custom Filter…"); objectName: "calcFilterCustom"; onTriggered: popover.ask("custom", -2) }
    }

    // Colours and icons of the rows that show: Sort by Color / Filter by Color.
    Tk.Popover {
        id: colors
        objectName: "calcFilterColors"
        placement: "right"
        padding: Tk.Theme.space.sm
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.xs
            Tk.Overline { text: qsTr("Cell Color"); visible: (popover.state.fillColors || []).length > 0 || popover.state.noFill === true }
            Tk.ColorSwatches {
                objectName: "calcFilterFillColors"
                visible: (popover.state.fillColors || []).length > 0
                colors: popover.state.fillColors || []
                columns: 6
                onSelected: function(color) { popover.pickColor(true, String(color)) }
            }
            Tk.Button { objectName: "calcFilterNoFill"; small: true; text: qsTr("No Fill"); visible: popover.state.noFill === true && (popover.state.fillColors || []).length > 0
                onClicked: popover.pickColor(true, "") }
            Tk.Overline { text: qsTr("Font Color"); visible: (popover.state.fontColors || []).length > 0 || popover.state.noFontColor === true }
            Tk.ColorSwatches {
                objectName: "calcFilterFontColors"
                visible: (popover.state.fontColors || []).length > 0
                colors: popover.state.fontColors || []
                columns: 6
                onSelected: function(color) { popover.pickColor(false, String(color)) }
            }
            Tk.Button { objectName: "calcFilterAutomatic"; small: true; text: qsTr("Automatic"); visible: popover.state.noFontColor === true && (popover.state.fontColors || []).length > 0
                onClicked: popover.pickColor(false, "") }
            Tk.Overline { text: qsTr("Cell Icon"); visible: (popover.state.icons || []).length > 0 }
            Repeater {
                model: popover.state.icons || []
                Tk.ListRow {
                    required property var modelData
                    objectName: "calcFilterIcon_" + modelData.set + "_" + modelData.index
                    text: modelData.set + " · " + (modelData.index + 1)
                    onClicked: popover.pickIcon(modelData)
                }
            }
        }
    }
}
