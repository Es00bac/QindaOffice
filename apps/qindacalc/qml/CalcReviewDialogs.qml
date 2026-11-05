// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaOffice.Calc
// Non-Item owner: OfficeWindow still seats exactly one content child.
QtObject {
    id: root
    required property CalcHost host
    property Item hostItem: null
    property var formulaField: null
    property var gridHost: null
    property SpellingDialog spelling: SpellingDialog { host: root.host; hostItem: root.hostItem }
    property ThreadCommentsDialog comments: ThreadCommentsDialog { host: root.host; hostItem: root.hostItem }
    property WorkbookStatisticsDialog statistics: WorkbookStatisticsDialog { host: root.host; hostItem: root.hostItem }
    property AccessibilityDialog accessibility: AccessibilityDialog { host: root.host; hostItem: root.hostItem }
    property EditRangesDialog editRanges: EditRangesDialog { host: root.host; hostItem: root.hostItem }
    property EditRangeUnlockDialog unlockRange: EditRangeUnlockDialog { host: root.host; hostItem: root.hostItem }
    property EditRangePermissionsDialog rangePermissions: EditRangePermissionsDialog { host: root.host; hostItem: root.hostItem }
    property Connections editRangeRequests: Connections {
        target: root.host.review.editRanges
        function onDialogRequested() { root.editRanges.load(); root.editRanges.open() }
        function onUnlockRequested() { root.unlockRange.open() }
        function onUnlockFinished() { root.unlockRange.close() }
        function onSelectionPicked(references) { root.editRanges.useReferences(references) }
        function onPermissionsRequested() { root.rangePermissions.load(); root.rangePermissions.open() }
        function onPermissionsFinished() { root.rangePermissions.close() }
        function onPrincipalResolved(name, sid) { root.rangePermissions.resolve(name, sid) }
    }
    property Connections accessibilityRequests: Connections {
        target: root.host.review.accessibility
        function onDialogRequested() { root.accessibility.load(); root.accessibility.open() }
    }
    property Connections spellingRequests: Connections {
        target: root.host.spelling
        function onBeginRequested() {
            if (root.spelling.visible) return
            if (root.formulaField && root.formulaField.activeFocus)
                root.host.spelling.beginDraft(root.formulaField.text, root.formulaField.selectionStart, root.formulaField.selectionEnd, "formula")
            else if (root.gridHost && root.gridHost.editorActiveFocus) {
                const draft = root.gridHost.spellingDraft()
                root.host.spelling.beginDraft(draft.text, draft.from, draft.to, root.host.shapeTools.textEditing ? "shape" : "cell")
            } else root.host.spelling.begin("auto")
        }
        function onDialogRequested() { root.spelling.load(); root.spelling.open() }
        function onDraftUpdated(source, text) {
            if (source === "formula" && root.formulaField) root.formulaField.text = text
            else if ((source === "cell" || source === "shape") && root.gridHost) root.gridHost.applySpellingDraft(text)
        }
        function onDraftFinished(source) {
            if (source === "formula" && root.formulaField) root.formulaField.forceActiveFocus()
            else if ((source === "cell" || source === "shape") && root.gridHost) {
                if (source === "shape" && !root.host.shapeTools.textEditing) root.gridHost.grid.forceActiveFocus()
                else root.gridHost.focusSpellingDraft()
            }
        }
    }
    property Connections requests: Connections {
        target: root.host.review
        function onCommentsRequested(id) { root.comments.load(id); root.comments.open() }
        function onStatisticsRequested() { root.statistics.load(); root.statistics.open() }
    }
}
