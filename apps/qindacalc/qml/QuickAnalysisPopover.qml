// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc
Tk.Popover {
    id: panel
    required property CalcHost host
    property bool active: true
    property var groups: []
    property string problem: ""
    objectName: "quickAnalysisPopover"
    width: Math.min(Tk.Theme.size.dialogWidth, parent ? Math.max(0, parent.width - Tk.Theme.space.md * 2) : Tk.Theme.size.dialogWidth)
    function load() { groups = host.quickAnalysis.groups(); group.currentIndex = 0; problem = "" }
    // Popover's public content item is a Tk.Scroll. Bound its horizontal
    // viewport so Flex wraps the very first category as well as later ones.
    property Binding boundContentWidth: Binding {
        target: panel.contentItem
        property: "overflowX"
        value: Tk.Scroll.Hidden
    }
    onClosed: host.quickAnalysis.clearPreview()
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Label { text: qsTr("Quick Analysis"); font.bold: true }
        Tk.ComboBox {
            id: group
            objectName: "quickAnalysisGroup"
            model: panel.groups
            textRole: "title"
            onCurrentIndexChanged: panel.host.quickAnalysis.clearPreview()
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            wrap: Tk.Flex.Wrap
            gap: Tk.Theme.space.sm
            Repeater {
                model: group.currentIndex >= 0 && group.currentIndex < panel.groups.length ? panel.groups[group.currentIndex].actions : []
                Tk.Button {
                    required property string modelData
                    readonly property var command: panel.host.actions.entry(modelData)
                    objectName: "quickAnalysis_" + modelData
                    text: command ? command.plainText : ""
                    iconName: command ? command.iconName : ""
                    enabled: command && command.enabled
                    function preview() {
                        if (panel.visible && (hovered || activeFocus)) panel.problem = panel.host.quickAnalysis.preview(modelData)
                        else panel.host.quickAnalysis.clearPreview()
                    }
                    onHoveredChanged: preview()
                    onActiveFocusChanged: preview()
                    onClicked: panel.host.actions.trigger(modelData)
                }
            }
        }
        Tk.Label { text: qsTr("Point to an option to preview it. Choose an option to apply it."); wrapMode: Text.Wrap; muted: true }
        Tk.Notice { objectName: "quickAnalysisProblem"; visible: panel.problem.length > 0; text: panel.problem; variant: "warning" }
    }
    Connections {
        target: panel.host.quickAnalysis
        enabled: panel.active
        function onRequested() { panel.load(); panel.open() }
        function onApplied() { panel.close() }
        function onDismissed() { panel.close() }
        function onFailed(problem) { panel.problem = problem }
    }
}
