// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// Go To (F5, Ctrl+G; M106, D-123): a reference (A1:B9, Sheet2!C3, several as
// "A1:B2,D4"), a named range, or one of the last references; Special… opens
// Go To Special. A reference that is nothing is said in the status bar.
Tk.Dialog {
    id: dialog

    required property CalcHost host
    property var state: ({})
    signal specialRequested()

    objectName: "goToDialog"
    title: qsTr("Go To")
    dialogWidth: 360
    primaryText: qsTr("OK")

    function load() {
        dialog.state = dialog.host.editing.goToState()
        reference.text = ""
    }
    onAccepted: {
        const why = dialog.host.editing.goTo(reference.text)
        if (why.length > 0) dialog.host.showStatusMessage(why, 6000)
    }
    onOpened: reference.forceActiveFocus(Qt.TabFocusReason)

    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.SectionHeader { title: qsTr("Go to") }
        Tk.Scroll {
            implicitHeight: Tk.Theme.size.row * 6
            Tk.Flex {
                direction: Tk.Flex.Column
                gap: 0
                Repeater {
                    model: (dialog.state.recent || []).concat(dialog.state.names || [])
                    Tk.ListRow {
                        required property string modelData
                        required property int index
                        objectName: "goToEntry_" + index
                        text: modelData
                        small: true
                        onClicked: reference.text = modelData
                        onDoubleClicked: { reference.text = modelData; dialog.accept() }
                    }
                }
            }
        }
        Tk.PropertyRow {
            label: qsTr("Reference")
            Tk.TextField { id: reference; objectName: "goToReference"; width: Tk.Theme.size.fieldWidth * 1.5; onAccepted: dialog.accept() }
        }
        Tk.Flex {
            direction: Tk.Flex.Row
            Tk.Button {
                objectName: "goToSpecialButton"
                text: qsTr("Special…")
                onClicked: { dialog.close(); dialog.specialRequested() }
            }
        }
    }
}
