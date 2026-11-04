// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Templates as T
import QindaTK as Tk
import QindaOffice.Calc

// Developer ▸ Visual Basic (M114, D-131): the workbook's VBA project — the
// project tree (Microsoft Excel Objects, Forms, Modules, Class Modules),
// one module's code in QindaTK's code editor (line numbers, colouring, the
// compile error at its line), Insert Module / Class Module, Remove, Run
// (F5: the Sub at the caret), Stop, and the Immediate window that
// Debug.Print writes to. A module's edits become the document's when the
// editor loses focus, another module is chosen, a macro runs or the
// window closes — one undo step "Edit macro code" each.
//
// AGENT-NOTE: a view window owned by the document window (ADR-0110, as
// ChartWindows and CalcViewWindows): sized once, never resized from here.
Window {
    id: editorWindow

    required property CalcHost host
    readonly property CalcMacros macros: editorWindow.host.macros

    objectName: "vbaEditorWindow"
    title: qsTr("Visual Basic — %1").arg(editorWindow.host.title)
    color: Tk.Theme.color.surface
    onActiveChanged: if (!editorWindow.active) editorWindow.macros.commitEditor()
    onClosing: editorWindow.macros.commitEditor()

    function kindIcon(kind) {
        return kind === "document" ? "sheet" : kind === "class" ? "component" : kind === "form" ? "panel-top" : "file-braces"
    }
    function groupTitle(kind) {
        return kind === "document" ? qsTr("Microsoft Excel Objects") : kind === "form" ? qsTr("Forms")
             : kind === "class" ? qsTr("Class Modules") : qsTr("Modules")
    }
    function goToLine() {
        if (editorWindow.macros.editorLine > 0) codeEditor.goToLine(editorWindow.macros.editorLine)
    }

    Shortcut { sequence: "F5"; onActivated: editorWindow.macros.runFromEditor(codeEditor.cursorPosition) }
    Shortcut { sequences: [StandardKey.Save]; onActivated: { editorWindow.macros.commitEditor(); editorWindow.host.save() } }
    Shortcut { sequences: [StandardKey.Close]; onActivated: editorWindow.close() }

    Connections {
        target: editorWindow.macros
        function onCurrentModuleChanged() { Qt.callLater(editorWindow.goToLine) }
    }
    Connections {
        target: editorWindow.macros.editorDocument
        function onTextChanged() { colouring.restart() }
    }
    Timer { id: colouring; interval: 300; onTriggered: editorWindow.macros.highlightEditor() }
    // The colours are the code editor's own (keyword, string, number,
    // comment, type); the runtime's lexer says which is which.
    Component.onCompleted: editorWindow.macros.highlightEditor()

    Tk.Flex {
        anchors.fill: parent
        direction: Tk.Flex.Column
        gap: 0
        Tk.Box {
            objectName: "vbaToolbar"
            color: Tk.Theme.color.panel
            borderBottom: Tk.Theme.size.border
            borderColor: Tk.Theme.color.divider
            padding: Tk.Theme.space.xs
            Tk.Flex {
                direction: Tk.Flex.Row
                gap: Tk.Theme.space.xs
                wrap: Tk.Flex.Wrap
                Tk.Button {
                    objectName: "vbaInsertModule"
                    small: true
                    iconName: "file-plus"
                    text: qsTr("Module")
                    tooltip: qsTr("Insert ▸ Module")
                    enabled: !editorWindow.macros.running
                    onClicked: editorWindow.macros.insertModule("module")
                }
                Tk.Button {
                    objectName: "vbaInsertClass"
                    small: true
                    iconName: "component"
                    text: qsTr("Class Module")
                    tooltip: qsTr("Insert ▸ Class Module")
                    enabled: !editorWindow.macros.running
                    onClicked: editorWindow.macros.insertModule("class")
                }
                Tk.Button {
                    objectName: "vbaRemoveModule"
                    small: true
                    iconName: "trash-2"
                    text: qsTr("Remove")
                    tooltip: qsTr("Remove the module (standard and class modules)")
                    enabled: !editorWindow.macros.running && editorWindow.macros.currentModule.length > 0
                    onClicked: {
                        const why = editorWindow.macros.removeModule(editorWindow.macros.currentModule)
                        if (why.length > 0) editorWindow.host.showStatusMessage(why, 6000)
                    }
                }
                Tk.ToolSeparator {}
                Tk.Button {
                    objectName: "vbaRun"
                    small: true
                    iconName: "play"
                    text: qsTr("Run")
                    tooltip: qsTr("Run the macro at the cursor (F5)")
                    enabled: !editorWindow.macros.running
                    onClicked: editorWindow.macros.runFromEditor(codeEditor.cursorPosition)
                }
                Tk.Button {
                    objectName: "vbaStop"
                    small: true
                    iconName: "square"
                    text: qsTr("Stop")
                    tooltip: qsTr("Stop the running macro (Ctrl+Break)")
                    enabled: editorWindow.macros.running
                    onClicked: editorWindow.macros.stop()
                }
                Tk.Button {
                    objectName: "vbaMacros"
                    small: true
                    iconName: "scroll-text"
                    text: qsTr("Macros…")
                    enabled: !editorWindow.macros.running
                    onClicked: editorWindow.host.actions.trigger("calcMacrosAction")
                }
            }
        }
        Tk.Notice {
            objectName: "vbaEditorNote"
            visible: text.length > 0
            variant: editorWindow.macros.compileError.length > 0 ? "danger" : "info"
            text: editorWindow.macros.compileError.length > 0 ? editorWindow.macros.compileError : editorWindow.macros.editorNote
        }
        Tk.Splitter {
            objectName: "vbaSplitter"
            Tk.Flex.grow: 1
            Tk.Flex.basis: 0
            orientation: Qt.Horizontal
            Tk.Box {
                T.SplitView.preferredWidth: Math.min(240, Math.round(editorWindow.width * 0.32))
                T.SplitView.minimumWidth: 120
                color: Tk.Theme.color.panel
                padding: Tk.Theme.space.xs
                Tk.Scroll {
                    Tk.Flex {
                        objectName: "vbaProjectTree"
                        direction: Tk.Flex.Column
                        gap: 0
                        Tk.Label {
                            text: qsTr("VBAProject (%1)").arg(editorWindow.host.title)
                            muted: true
                        }
                        Repeater {
                            model: editorWindow.macros.modules
                            Tk.Flex {
                                id: row
                                required property var modelData
                                required property int index
                                readonly property var previous: row.index > 0 ? editorWindow.macros.modules[row.index - 1] : null
                                direction: Tk.Flex.Column
                                gap: 0
                                Tk.Overline {
                                    visible: row.previous === null || row.previous.kind !== row.modelData.kind
                                    title: editorWindow.groupTitle(row.modelData.kind)
                                }
                                Tk.ListRow {
                                    objectName: "vbaModule_" + row.modelData.display
                                    small: true
                                    indent: Tk.Theme.space.md
                                    iconName: editorWindow.kindIcon(row.modelData.kind)
                                    text: row.modelData.display
                                    selected: row.modelData.name === editorWindow.macros.currentModule
                                    onClicked: editorWindow.macros.selectModule(row.modelData.name)
                                }
                            }
                        }
                    }
                }
            }
            Tk.Splitter {
                T.SplitView.fillWidth: true
                orientation: Qt.Vertical
                Tk.CodeEditor {
                    id: codeEditor
                    objectName: "vbaCodeEditor"
                    T.SplitView.fillHeight: true
                    document: editorWindow.macros.editorDocument
                    readOnly: editorWindow.macros.editorReadOnly
                    tooltip: qsTr("Module code")
                    onActiveFocusChanged: if (!codeEditor.activeFocus) editorWindow.macros.commitEditor()
                }
                Tk.Flex {
                    objectName: "immediatePane"
                    T.SplitView.preferredHeight: 140
                    T.SplitView.minimumHeight: 60
                    direction: Tk.Flex.Column
                    gap: 0
                    Tk.Box {
                        color: Tk.Theme.color.panel
                        padding: Tk.Theme.space.xs
                        Tk.Flex {
                            direction: Tk.Flex.Row
                            gap: Tk.Theme.space.sm
                            align: Tk.Flex.Center
                            Tk.Overline { title: qsTr("Immediate"); Tk.Flex.grow: 1 }
                            Tk.Button {
                                objectName: "immediateClear"
                                small: true
                                text: qsTr("Clear")
                                onClicked: editorWindow.macros.clearImmediate()
                            }
                        }
                    }
                    Tk.Scroll {
                        Tk.Flex.grow: 1
                        Tk.Flex.basis: 0
                        Tk.TextArea {
                            objectName: "immediateWindow"
                            readOnly: true
                            mono: true
                            rows: 4
                            text: editorWindow.macros.immediateText
                            tooltip: qsTr("Immediate window: Debug.Print output")
                        }
                    }
                }
            }
        }
    }
}
