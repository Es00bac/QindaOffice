// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// The Developer tab's windows and dialogs (M114, D-131): the Visual Basic
// editor (one window per document, made on first use), the Macros dialog
// with Macro Options, Macro Security and the dialogs a running macro
// shows. (The macros' Ctrl+letter keys are CalcMacros' event filter: they
// outrank the window's own commands, as in Excel.)
// AGENT-GUARD: a QtObject, not an Item — the window seats ONE content child.
QtObject {
    id: root

    required property CalcHost host
    property Item hostItem: null
    property Window parentWindow: null
    property Window editorWindow: null

    function openEditor() {
        if (root.editorWindow === null) {
            root.editorWindow = editorComponent.createObject(root, {
                width: root.parentWindow !== null ? Math.round(root.parentWindow.width * 0.85) : 1000,
                height: root.parentWindow !== null ? Math.round(root.parentWindow.height * 0.85) : 700
            })
        }
        root.editorWindow.show()
        root.editorWindow.raise()
        root.editorWindow.requestActivate()
    }

    property Component editorComponent: Component {
        VbaEditorWindow { host: root.host }
    }

    property MacrosDialog macros: MacrosDialog {
        host: root.host
        hostItem: root.hostItem
        onOptionsRequested: function(name) {
            root.settings.options.load(name)
            root.settings.options.open()
        }
    }
    property MacroSettingsDialogs settings: MacroSettingsDialogs { host: root.host; hostItem: root.hostItem }
    property MacroRunDialogs run: MacroRunDialogs {
        host: root.host
        hostItem: root.hostItem
        onDebugRequested: function(module, line) { root.host.macros.debugAt(module, line) }
    }

    property Connections requests: Connections {
        target: root.host.macros
        function onEditorRequested() { root.openEditor() }
        function onMacrosRequested() {
            root.macros.load()
            root.macros.open()
        }
        function onSecurityRequested() { root.settings.security.open() }
    }
}
