// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Templates as T
import QindaTK as Tk
import QindaOffice.Calc

// The Formulas tab's dialogs (M104, D-121) and the host requests that open
// them: Insert Function → Function Arguments (also the category drop-downs'
// choices and the fx button), Name Manager with New / Edit Name, Paste Names,
// Create from Selection, Error Checking, Evaluate Formula, the Watch Window
// with Add Watch, Formula Options, Circular References, and Excel's warning
// for a new circular reference. Also the pick session: a dialog that takes a
// reference hides while the cells are chosen on the sheet and the pick bar —
// a small floating bar that does not block the grid — shows the selection
// (CalcFormulas::beginPick / endPick); Done brings the dialog back with it.
//
// AGENT-GUARD: a QtObject, not an Item — the window seats ONE content child
// (Tk.AppWindow); the dialogs reach the window's overlay through hostItem.
QtObject {
    id: root

    required property CalcHost host
    property Item hostItem: null
    // The window's formula bar field: a call is found by the caret in its text,
    // and Paste Name / Use in Formula enter the name at the caret.
    property var formulaField: null
    property Window parentWindow: null

    property var pickOwner: null
    property var pickToken: null

    // While the formula bar is being edited its text and caret are the formula's; otherwise
    // the active cell's own formula, with the caret at its start.
    function formulaBar() {
        const f = root.formulaField
        const typing = f !== null && f.activeFocus
        return typing ? { text: f.text, caret: f.cursorPosition, editing: f.text.startsWith("=") }
                      : { text: root.host.formulaText, caret: 1, editing: false }
    }
    // fx: Function Arguments for the call under the caret of the formula,
    // or Insert Function when the formula holds none.
    function openInsertFunction() {
        const bar = root.formulaBar()
        const state = root.host.formulas.functionDialogState("", bar.text, bar.editing ? bar.caret : 1)
        if (state.found === true) {
            root.openArguments(state, bar.text)
            return
        }
        root.insertFunction.load()
        root.insertFunction.open()
    }
    function openArguments(state, formula) {
        root.functionArguments.load(state, formula)
        root.functionArguments.open()
    }
    // A function chosen by name: a new call entered at the caret of a formula being
    // edited, else replacing the cell's content.
    function openFunction(name) {
        const bar = root.formulaBar()
        const at = bar.editing ? bar.caret : -1
        const state = root.host.formulas.functionDialogState(name, bar.text, 0)
        if (state.found !== true) return
        state.start = at
        state.end = at
        root.openArguments(state, at >= 0 ? bar.text : "")
    }
    function startPick(owner, token, label, absolute) {
        root.pickOwner = owner
        root.pickToken = token
        owner.close()
        root.host.formulas.beginPick(label, absolute)
        pickBar.open()
    }
    function endPick(accept) {
        const text = root.host.formulas.endPick()
        pickBar.close()
        const owner = root.pickOwner
        root.pickOwner = null
        if (owner !== null) {
            owner.pickDone(root.pickToken, accept ? text : null)
            owner.open()
        }
    }
    // Paste Name / Use in Formula: the name goes into the formula bar at its caret (or starts "=name"
    // there) and the bar takes the focus, so Enter commits it.
    function pasteName(name) {
        const bar = root.formulaBar()
        const result = root.host.formulas.pasteName(bar.text, bar.editing ? bar.caret : 0, name)
        const field = root.formulaField
        if (field === null) return
        field.text = result.text
        Qt.callLater(function() {
            field.forceActiveFocus()
            field.cursorPosition = result.caret
        })
    }
    // A name chosen in Paste Names is entered once its dialog has closed: the popup hands the
    // focus back to the window as it finishes closing, which would take it from the formula bar.
    property var pendingName: null

    property InsertFunctionDialog insertFunction: InsertFunctionDialog {
        host: root.host
        hostItem: root.hostItem
        onChosen: function(name) { root.openFunction(name) }
    }
    property FunctionArgumentsDialog functionArguments: FunctionArgumentsDialog {
        host: root.host
        hostItem: root.hostItem
        onPickRequested: function(index) { root.startPick(root.functionArguments, index, qsTr("Function Arguments"), false) }
    }
    property NameManagerDialog nameManager: NameManagerDialog {
        host: root.host
        hostItem: root.hostItem
        onNewRequested: root.openNameEdit(null)
        onEditRequested: function(entry) { root.openNameEdit(entry) }
        onPickRequested: root.startPick(root.nameManager, "refers", qsTr("Refers to"), true)
    }
    property NameEditDialog nameEdit: NameEditDialog {
        host: root.host
        hostItem: root.hostItem
        onPickRequested: root.startPick(root.nameEdit, "refers", qsTr("Refers to"), true)
        onSaved: if (root.nameManager.visible) root.nameManager.load()
    }
    function openNameEdit(entry) {
        const state = root.host.formulas.newNameState()
        root.nameEdit.load(entry !== null ? entry : state, state.scopes, entry !== null)
        root.nameEdit.open()
    }
    property PasteNamesDialog pasteNames: PasteNamesDialog {
        host: root.host
        hostItem: root.hostItem
        onChosen: function(name) { root.pendingName = name }
        onClosed: if (root.pendingName !== null) {
            const name = root.pendingName
            root.pendingName = null
            root.pasteName(name)
        }
    }
    property CreateNamesDialog createNames: CreateNamesDialog { host: root.host; hostItem: root.hostItem }
    property ErrorCheckingDialog errorChecking: ErrorCheckingDialog {
        host: root.host
        hostItem: root.hostItem
        onOptionsRequested: { root.formulaOptions.load(); root.formulaOptions.open() }
        onStepsRequested: { root.errorChecking.close(); root.host.formulas.errorCheckShowSteps() }
        onFormulaBarRequested: root.host.formulas.errorCheckEditInFormulaBar()
    }
    property EvaluateFormulaDialog evaluateFormula: EvaluateFormulaDialog { host: root.host; hostItem: root.hostItem }
    property FormulaOptionsDialog formulaOptions: FormulaOptionsDialog { host: root.host; hostItem: root.hostItem }
    property AddWatchDialog addWatch: AddWatchDialog {
        host: root.host
        hostItem: root.hostItem
        onPickRequested: root.startPick(addWatch, "watch", qsTr("Add Watch"), true)
    }
    property Tk.MessageDialog circularWarning: Tk.MessageDialog {
        objectName: "circularWarningDialog"
        hostItem: root.hostItem
        title: qsTr("Circular Reference Warning")
        variant: "warning"
        secondaryText: ""
        text: qsTr("There are one or more circular references where a formula refers to its own cell either directly or indirectly. "
                   + "This might cause them to calculate incorrectly. Try removing or changing these references, or moving the formulas to different cells.")
    }
    // Error Checking ▸ Circular References: a menu of the cells of each cycle; choosing one goes to it.
    property Tk.Menu circularMenu: Tk.Menu {
        objectName: "circularMenu"
        title: qsTr("Circular References")
        Repeater {
            model: root.host.formulas.circularCells
            Tk.MenuItem {
                required property var modelData
                required property int index
                objectName: "circularItem_" + index
                text: modelData.label
                onTriggered: root.host.formulas.goToCircular(index)
            }
        }
    }
    // The pick bar: not modal, no scrim, near the top of the window — the grid underneath keeps taking clicks.
    property Tk.Dialog pickBar: Tk.Dialog {
        id: bar
        objectName: "pickBar"
        hostItem: root.hostItem
        modal: false
        dim: false
        closePolicy: T.Popup.NoAutoClose
        anchors.centerIn: null
        x: parent ? Math.round((parent.width - width) / 2) : 0
        y: Tk.Theme.space.xl * 4
        dialogWidth: Tk.Theme.size.dialogWidth * 0.9
        title: root.host.formulas.pickLabel
        primaryText: qsTr("Done")
        onAccepted: root.endPick(true)
        onRejected: root.endPick(false)
        Tk.Flex {
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.xs
            Tk.Caption { text: qsTr("Select cells on the sheet, then choose Done.") }
            Tk.TextField { objectName: "pickText"; mono: true; readOnly: true; text: root.host.formulas.pickText }
        }
    }
    property Component watchComponent: Component {
        WatchWindow { host: root.host; parentWindow: root.parentWindow; onAddRequested: { root.addWatch.load(); root.addWatch.open() } }
    }
    property var watchWindow: null
    function showWatchWindow() {
        if (root.watchWindow === null) {
            root.watchWindow = root.watchComponent.createObject(root)
        }
        root.watchWindow.show()
        root.watchWindow.requestActivate()
    }

    property Connections requests: Connections {
        target: root.host.formulas
        function onInsertFunctionRequested() { root.openInsertFunction() }
        function onInsertFunctionCategoryRequested(category) {
            root.insertFunction.load()
            if (category.length > 0) root.insertFunction.showCategory(category)
            root.insertFunction.open()
        }
        function onFunctionArgumentsRequested(name) { root.openFunction(name) }
        function onNameManagerRequested() { root.nameManager.load(); root.nameManager.open() }
        function onDefineNameRequested() { root.openNameEdit(null) }
        function onPasteNamesRequested() { root.pasteNames.load(); root.pasteNames.open() }
        function onCreateNamesRequested() { root.createNames.load(); root.createNames.open() }
        function onErrorCheckingRequested() { root.errorChecking.load(); root.errorChecking.open() }
        function onEvaluateFormulaRequested() { root.evaluateFormula.load(); root.evaluateFormula.open() }
        function onWatchWindowRequested() { root.showWatchWindow() }
        function onFormulaOptionsRequested() { root.formulaOptions.load(); root.formulaOptions.open() }
        function onCircularListRequested() { root.circularMenu.popup(root.hostItem, Qt.point(Math.round(root.hostItem.width / 2 - 90), Math.round(root.hostItem.height / 4))) }
        function onCircularWarningRequested() { root.circularWarning.open() }
        function onUseNameRequested(name) { root.pasteName(name) }
        function onFocusFormulaBarRequested() {
            const field = root.formulaField
            if (field !== null) Qt.callLater(function() { field.forceActiveFocus() })
        }
    }
}
