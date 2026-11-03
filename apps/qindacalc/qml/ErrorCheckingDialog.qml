// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Formulas ▸ Error Checking (M104, D-121): Excel's stepping dialog over the
// active sheet's errors — "Error in cell B2", the formula, what is wrong and
// the buttons Excel has: the rule's fix (Convert to Number, Copy Formula from
// Above, Update Formula to Include Cells, Lock Cell, …), Help on this error,
// Show Calculation Steps… (Evaluate Formula), Ignore Error (written to the
// sheet's <ignoredErrors>), Edit in Formula Bar, Options…, and Previous /
// Next. The cell is selected as each error comes up.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var state: ({ found: false, complete: false })
    property bool helpShown: false
    // Edit in Formula Bar closes the dialog first: the popup hands the focus back to the
    // window as it finishes closing, which would take it from the formula bar again.
    property bool editAfterClose: false

    signal optionsRequested()
    signal stepsRequested()
    signal formulaBarRequested()

    objectName: "errorCheckingDialog"
    title: qsTr("Error Checking")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.3
    primaryText: qsTr("Close")
    secondaryText: ""

    function load() {
        dialog.state = dialog.host.formulas.errorCheckBegin()
        dialog.helpShown = false
    }
    onClosed: if (dialog.editAfterClose) {
        dialog.editAfterClose = false
        dialog.formulaBarRequested()
    }
    function move(next) {
        dialog.state = next
        dialog.helpShown = false
    }

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Notice {
            objectName: "errorCheckComplete"
            visible: dialog.state.complete === true
            variant: "success"
            text: dialog.state.count > 0 ? qsTr("The error check is complete for the entire sheet.") : qsTr("No errors were found on this sheet.")
        }
        Tk.Flex {
            visible: dialog.state.found === true
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.sm
                align: Tk.Flex.Center
                Tk.Overline { objectName: "errorCheckCell"; title: qsTr("Error in cell %1").arg(dialog.state.cell || ""); wide: true }
                Tk.Spacer { }
                Tk.Caption { objectName: "errorCheckCount"; muted: true; text: qsTr("%1 of %2").arg((dialog.state.index || 0) + 1).arg(dialog.state.count || 0) }
            }
            Tk.Mono { objectName: "errorCheckFormula"; text: dialog.state.formula || ""; wrapMode: Text.Wrap; elide: Text.ElideNone }
            Tk.Notice {
                objectName: "errorCheckMessage"
                variant: "warning"
                title: dialog.state.title || ""
                text: dialog.state.message || ""
            }
            Tk.Notice { objectName: "errorCheckHelp"; visible: dialog.helpShown; variant: "info"; text: dialog.state.help || "" }
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.xs
                wrap: Tk.Flex.Wrap
                Repeater {
                    model: dialog.state.fixes || []
                    Tk.Button {
                        required property var modelData
                        objectName: "errorCheckFix_" + modelData.id
                        small: true
                        text: modelData.label
                        onClicked: dialog.move(dialog.host.formulas.errorCheckFix(modelData.id))
                    }
                }
                Tk.Button { objectName: "errorCheckHelpButton"; small: true; text: qsTr("Help on this error"); onClicked: dialog.helpShown = !dialog.helpShown }
                Tk.Button {
                    objectName: "errorCheckSteps"; small: true; text: qsTr("Show Calculation Steps…")
                    available: dialog.state.canShowSteps === true
                    onClicked: dialog.stepsRequested()
                }
                Tk.Button { objectName: "errorCheckIgnore"; small: true; text: qsTr("Ignore Error"); onClicked: dialog.move(dialog.host.formulas.errorCheckIgnore()) }
                Tk.Button { objectName: "errorCheckEdit"; small: true; text: qsTr("Edit in Formula Bar"); onClicked: { dialog.editAfterClose = true; dialog.close() } }
                Tk.Button { objectName: "errorCheckOptions"; small: true; text: qsTr("Options…"); onClicked: dialog.optionsRequested() }
            }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            gap: Tk.Theme.space.xs
            justify: Tk.Flex.End
            Tk.Button {
                objectName: "errorCheckPrevious"; small: true; iconName: "chevron-left"; text: qsTr("Previous")
                available: (dialog.state.index || 0) > 0 || dialog.state.complete === true
                onClicked: dialog.move(dialog.host.formulas.errorCheckPrevious())
            }
            Tk.Button {
                objectName: "errorCheckNext"; small: true; trailingIconName: "chevron-right"; text: qsTr("Next")
                available: dialog.state.found === true
                onClicked: dialog.move(dialog.host.formulas.errorCheckNext())
            }
        }
    }
}
