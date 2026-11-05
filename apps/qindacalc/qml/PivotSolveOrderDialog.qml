// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

Tk.Dialog {
    id: dialog
    required property CalcHost host
    property var rules: []
    property int current: 0
    property string error: ""
    objectName: "pivotSolveOrderDialog"
    title: qsTr("Calculated Item Solve Order")
    dialogWidth: Tk.Theme.size.dialogWidth
    primaryText: qsTr("Close")
    secondaryText: ""
    function load() { rules = host.pivotItemRules(); current = 0; error = "" }
    function move(delta) {
        const next = current + delta
        error = host.movePivotItemFormula(current, next)
        if (error.length === 0) { rules = host.pivotItemRules(); current = next }
    }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice { objectName: "pivotSolveOrderError"; visible: dialog.error.length > 0; variant: "danger"; text: dialog.error }
        Tk.Caption { text: qsTr("Later formulas take precedence where calculated items intersect."); wrapMode: Text.WordWrap }
        Tk.Scroll {
            objectName: "pivotSolveOrderList"
            implicitHeight: Tk.Theme.size.row * 6
            Tk.Flex {
                direction: Tk.Flex.Column
                Repeater {
                    model: dialog.rules
                    Tk.ListRow {
                        required property var modelData
                        required property int index
                        objectName: "pivotSolveRule_" + index
                        text: modelData.label
                        secondaryText: modelData.formula
                        selected: dialog.current === index
                        onClicked: dialog.current = index
                    }
                }
            }
        }
        Tk.Caption {
            objectName: "pivotSolveOrderScope"
            text: dialog.current >= 0 && dialog.current < dialog.rules.length ? dialog.rules[dialog.current].scope : ""
            wrapMode: Text.WordWrap
        }
        Tk.TextField {
            objectName: "pivotSolveOrderFormula"
            text: dialog.current >= 0 && dialog.current < dialog.rules.length ? dialog.rules[dialog.current].formula : ""
            readOnly: true
            mono: true
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            wrap: Tk.Flex.Wrap
            gap: Tk.Theme.space.sm
            Tk.Button { objectName: "pivotSolveMoveUp"; text: qsTr("Move Up"); iconName: "arrow-up"; enabled: dialog.current > 0; onClicked: dialog.move(-1) }
            Tk.Button { objectName: "pivotSolveMoveDown"; text: qsTr("Move Down"); iconName: "arrow-down"; enabled: dialog.current >= 0 && dialog.current + 1 < dialog.rules.length; onClicked: dialog.move(1) }
        }
    }
}
