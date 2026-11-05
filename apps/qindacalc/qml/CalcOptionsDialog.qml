// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs as Dialogs
import QindaTK as Tk
import QindaOffice.Calc
Tk.Dialog {
    id: dialog
    required property CalcHost host
    property var draft: ({})
    property int page: 0
    property string problem: ""
    property bool reopen: false
    property bool loading: false
    objectName: "calcOptionsDialog"
    title: qsTr("Calc Options")
    primaryText: qsTr("OK")
    primaryEnabled: !draft.fixedDecimal || !decimalPlacesField.inputInvalid
    secondaryText: qsTr("Cancel")
    dialogWidth: Tk.Theme.size.dialogWidth * 1.35
    function load() {
        draft = host.viewTools.optionsState(); page = 0; problem = ""
        chooseReplacement((draft.replacements || []).length ? 0 : -1)
    }
    function chooseReplacement(index) {
        replacementChoice.currentIndex = index
        const entry = (draft.replacements || [])[index]
        replaceFrom.text = entry ? entry.from : ""
        replaceTo.text = entry ? entry.to : ""
    }
    function set(key, value) { const next = Object.assign({}, draft); next[key] = value; draft = next }
    function lines(text) { return text.split(/\r?\n/).map(function(word) { return word.trim() }).filter(function(word) { return word.length > 0 }) }
    function changeReplacement(remove) {
        const key = replaceFrom.text
        if (!key.length) return
        const values = (draft.replacements || []).filter(function(entry) { return entry.from.toLowerCase() !== key.toLowerCase() })
        if (!remove) values.push({from: key, to: replaceTo.text})
        values.sort(function(a, b) { return a.from.localeCompare(b.from) })
        set("replacements", values)
        let selected = -1
        for (let i = 0; i < values.length; ++i) if (values[i].from.toLowerCase() === key.toLowerCase()) { selected = i; break }
        chooseReplacement(selected >= 0 ? selected : (values.length ? 0 : -1))
    }
    onOpened: {
        // NumberField's public reset clears its draft only while enabled.
        // Briefly enable it after the popup is open, even when this option
        // is off, so Cancel never leaves a stale invalid draft next time.
        loading = true; decimalPlacesField.reset(); loading = false
    }
    onAccepted: { problem = host.viewTools.applyOptions(draft); reopen = problem.length > 0 }
    onClosed: if (reopen) { reopen = false; open() }
    property Dialogs.FolderDialog folderPicker: Dialogs.FolderDialog {
        objectName: "personalTemplatesFolderDialog"
        title: qsTr("Personal Templates Folder")
        onAccepted: dialog.set("personalTemplateFolder", dialog.host.viewTools.localFolder(selectedFolder))
    }
    property Connections requests: Connections {
        target: dialog.host.viewTools
        function onOptionsRequested() { dialog.load(); dialog.open() }
    }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.ComboBox {
            objectName: "calcOptionsCategory"
            model: [qsTr("Editing"), qsTr("Proofing"), qsTr("AutoCorrect"), qsTr("Templates and Display")]
            currentIndex: dialog.page
            onActivated: function(index) { dialog.page = index }
        }
        Tk.Flex {
            visible: dialog.page === 0
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Repeater {
                model: [{key:"enterMoves", label:qsTr("Move selection after pressing Enter")},
                    {key:"inCellEditing", label:qsTr("Allow editing directly in cells")},
                    {key:"fillHandle", label:qsTr("Enable the fill handle")},
                    {key:"cellDragDrop", label:qsTr("Enable cell drag and drop")},
                    {key:"wheelZoom", label:qsTr("Zoom with the mouse wheel")},
                    {key:"fixedDecimal", label:qsTr("Automatically insert a decimal point") }]
                Tk.CheckBox {
                    required property var modelData
                    objectName: "calcOption_" + modelData.key
                    text: modelData.label
                    checked: dialog.draft[modelData.key] === true
                    onToggled: dialog.set(modelData.key, checked)
                }
            }
            Tk.PropertyRow {
                label: qsTr("Enter direction")
                Tk.ComboBox {
                    objectName: "calcOption_enterDirection"
                    enabled: dialog.draft.enterMoves === true
                    model: [{id:"down", label:qsTr("Down")},{id:"right", label:qsTr("Right")},{id:"up", label:qsTr("Up")},{id:"left", label:qsTr("Left")}]
                    textRole: "label"
                    currentIndex: { for (let i = 0; i < model.length; ++i) if (model[i].id === dialog.draft.enterDirection) return i; return 0 }
                    onActivated: function(index) { dialog.set("enterDirection", model[index].id) }
                }
            }
            Tk.PropertyRow {
                label: qsTr("Decimal places")
                Tk.NumberField {
                    id: decimalPlacesField
                    objectName: "calcOption_decimalPlaces"
                    defaultValue: value
                    from: -300; to: 300; decimals: 0; value: dialog.draft.decimalPlaces === undefined ? 2 : dialog.draft.decimalPlaces
                    enabled: dialog.loading || dialog.draft.fixedDecimal === true
                    onValueModified: function(value) { dialog.set("decimalPlaces", value) }
                }
            }
            Tk.Label { text: qsTr("Fixed decimal entry applies to whole numbers you type. An explicit decimal point keeps the value you enter."); wrapMode: Text.Wrap; muted: true }
        }
        Tk.Flex {
            visible: dialog.page === 1
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.PropertyRow {
                label: qsTr("Dictionary")
                Tk.ComboBox {
                    id: dictionary
                    objectName: "calcOption_proofLanguage"
                    model: dialog.host.spelling.languages
                    textRole: "label"
                    currentIndex: { for (let i = 0; i < model.length; ++i) if (model[i].id === dialog.draft.proofLanguage) return i; return -1 }
                    onActivated: function(index) { dialog.set("proofLanguage", model[index].id) }
                }
            }
            Repeater {
                model: [{key:"proofUppercase", label:qsTr("Ignore words in UPPERCASE")},
                    {key:"proofNumbers", label:qsTr("Ignore words with numbers")},
                    {key:"proofAddresses", label:qsTr("Ignore internet and file addresses")},
                    {key:"proofRepeated", label:qsTr("Flag repeated words")}]
                Tk.CheckBox {
                    required property var modelData
                    objectName: "calcOption_" + modelData.key
                    text: modelData.label; checked: dialog.draft[modelData.key] === true
                    onToggled: dialog.set(modelData.key, checked)
                }
            }
            Tk.Label { text: qsTr("Personal dictionary — one word per line") }
            Tk.TextArea {
                objectName: "calcOption_personalWords"
                rows: 7
                text: ((dialog.draft.personalWords || {})[dialog.draft.proofLanguage] || []).join("\n")
                onTextChanged: if (activeFocus) {
                    const words = Object.assign({}, dialog.draft.personalWords || {})
                    words[dialog.draft.proofLanguage] = dialog.lines(text)
                    dialog.set("personalWords", words)
                }
            }
        }
        Tk.Flex {
            visible: dialog.page === 2
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Repeater {
                model: [{key:"autoReplace", label:qsTr("Correct text when entering cells")},
                    {key:"autoInitialCaps", label:qsTr("Correct TWo INitial CApitals")},
                    {key:"autoSentenceCaps", label:qsTr("Capitalize the first letter of sentences")},
                    {key:"autoDays", label:qsTr("Capitalize names of days")},
                    {key:"autoCapsLock", label:qsTr("Correct accidental use of cAPS LOCK")}]
                Tk.CheckBox {
                    required property var modelData
                    objectName: "calcOption_" + modelData.key
                    text: modelData.label; checked: dialog.draft[modelData.key] === true
                    onToggled: dialog.set(modelData.key, checked)
                }
            }
            Tk.ComboBox {
                id: replacementChoice
                objectName: "autoCorrectEntries"
                model: dialog.draft.replacements || []
                textRole: "from"
                onActivated: function(index) { dialog.chooseReplacement(index) }
            }
            Tk.PropertyRow { label: qsTr("Replace"); Tk.TextField { id: replaceFrom; objectName: "autoCorrectFrom" } }
            Tk.PropertyRow { label: qsTr("With"); Tk.TextField { id: replaceTo; objectName: "autoCorrectTo" } }
            Tk.Flex {
                gap: Tk.Theme.space.sm; wrap: Tk.Flex.Wrap
                Tk.Button { objectName: "autoCorrectAdd"; text: qsTr("Add or Replace"); enabled: replaceFrom.text.length > 0 && replaceTo.text.length > 0; onClicked: dialog.changeReplacement(false) }
                Tk.Button { objectName: "autoCorrectDelete"; text: qsTr("Delete"); enabled: replaceFrom.text.length > 0; onClicked: dialog.changeReplacement(true) }
            }
            Tk.Label { text: qsTr("Capitalization exceptions — one word per line") }
            Tk.TextArea { objectName: "autoCorrectCapitalExceptions"; rows: 2; text: (dialog.draft.capitalExceptions || []).join("\n"); onTextChanged: if (activeFocus) dialog.set("capitalExceptions", dialog.lines(text)) }
            Tk.Label { text: qsTr("Do not capitalize after — one abbreviation per line") }
            Tk.TextArea { objectName: "autoCorrectSentenceExceptions"; rows: 2; text: (dialog.draft.sentenceExceptions || []).join("\n"); onTextChanged: if (activeFocus) dialog.set("sentenceExceptions", dialog.lines(text)) }
        }
        Tk.Flex {
            visible: dialog.page === 3
            direction: Tk.Flex.Column
            gap: Tk.Theme.space.sm
            Tk.Label { text: qsTr("Personal templates folder"); wrapMode: Text.Wrap }
            Tk.TextField { objectName: "calcOption_personalTemplateFolder"; text: dialog.draft.personalTemplateFolder || ""; placeholderText: qsTr("Use the default templates folder"); onTextEdited: dialog.set("personalTemplateFolder", text) }
            Tk.Button { objectName: "calcOption_browseTemplates"; text: qsTr("Browse…"); iconName: "folder-open"; onClicked: dialog.folderPicker.open() }
            Tk.CheckBox { objectName: "calcOption_quickAnalysis"; text: qsTr("Show the Quick Analysis button on selection"); checked: dialog.draft.quickAnalysis === true; onToggled: dialog.set("quickAnalysis", checked) }
            Tk.CheckBox { objectName: "calcOption_formulaBar"; text: qsTr("Show the formula bar"); checked: dialog.draft["view.formulaBar"] === true; onToggled: dialog.set("view.formulaBar", checked) }
            Tk.Button { objectName: "calcOptionsPreferences"; text: qsTr("Window and recovery preferences…"); iconName: "settings"; onClicked: dialog.host.actions.trigger("settingsPreferencesAction") }
        }
        Tk.Notice { objectName: "calcOptionsProblem"; text: dialog.draft.fixedDecimal && decimalPlacesField.inputInvalid ? qsTr("Enter a whole number of decimal places between -300 and 300.") : dialog.problem; visible: text.length > 0; variant: "danger" }
    }
}
