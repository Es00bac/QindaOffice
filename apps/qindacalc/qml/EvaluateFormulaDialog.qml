// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Formulas ▸ Evaluate Formula (M104, D-121): the formula of the active cell
// worked out a part at a time, as Excel's dialog does — the part that will be
// evaluated next is underlined; Evaluate replaces it with its value, Step In
// enters the formula of the cell the underlined reference names, Step Out
// finishes that formula and returns its value, Restart goes back to the start.
// Every step's value is what the engine's own evaluator gives (eval_steps.h),
// so the last one is the value of the cell.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var view: ({ active: false })

    objectName: "evaluateFormulaDialog"
    title: qsTr("Evaluate Formula")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.4
    primaryText: qsTr("Close")
    secondaryText: ""

    function load() {
        dialog.view = dialog.host.formulas.evaluateBegin()
    }
    onClosed: dialog.host.formulas.evaluateEnd()

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice {
            objectName: "evaluateNoFormula"
            visible: dialog.view.active !== true
            variant: "warning"
            text: qsTr("Evaluate Formula needs the active cell to hold a formula.")
        }
        Tk.KeyValue { objectName: "evaluateReference"; visible: dialog.view.active === true; key: qsTr("Reference"); value: dialog.view.where || "" }
        Tk.Box {
            visible: dialog.view.active === true
            objectName: "evaluateBox"
            color: Tk.Theme.color.inputBg
            borderColor: Tk.Theme.color.inputBorder
            borderWidth: Tk.Theme.size.border
            padding: Tk.Theme.space.sm
            Tk.Label {
                objectName: "evaluateText"
                width: parent ? parent.width : 0
                mono: true
                textFormat: Text.RichText
                wrapMode: Text.WrapAnywhere
                elide: Text.ElideNone
                text: dialog.view.html || ""
            }
        }
        Tk.Caption {
            objectName: "evaluateHint"
            visible: dialog.view.active === true
            muted: true
            text: dialog.view.finished === true
                  ? qsTr("The formula has been evaluated: its value is %1.").arg(dialog.view.result)
                  : qsTr("The part that is underlined is evaluated next.")
        }
        Tk.Flex {
            visible: dialog.view.active === true
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            wrap: Tk.Flex.Wrap
            Tk.Button {
                objectName: "evaluateStepIn"; small: true; text: qsTr("Step In")
                available: dialog.view.canStepIn === true
                onClicked: dialog.view = dialog.host.formulas.evaluateStepIn()
            }
            Tk.Button {
                objectName: "evaluateStepOut"; small: true; text: qsTr("Step Out")
                available: dialog.view.canStepOut === true
                onClicked: dialog.view = dialog.host.formulas.evaluateStepOut()
            }
            Tk.Spacer { }
            Tk.Button {
                objectName: "evaluateRestart"; small: true; text: qsTr("Restart")
                onClicked: dialog.view = dialog.host.formulas.evaluateRestart()
            }
            Tk.Button {
                objectName: "evaluateStep"; small: true; variant: "accent"; text: qsTr("Evaluate")
                available: dialog.view.finished !== true
                onClicked: dialog.view = dialog.host.formulas.evaluateStep()
            }
        }
    }
}
