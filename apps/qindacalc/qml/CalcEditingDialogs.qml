// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Calc

// The dialogs of QindaCalc's everyday editing tools (M106, D-123) and the
// host requests that open them: Paste Special, Series, Custom Lists, Insert /
// Delete Cells, Go To, Go To Special, Fill Across Worksheets, and Find and
// Replace (with its Format dialog). The window holds this as a non-Item
// object (Tk.AppWindow seats ONE content child); each dialog reaches the
// window's overlay through hostItem.
QtObject {
    id: root

    required property CalcHost host
    property Item hostItem: null

    property PasteSpecialDialog pasteSpecial: PasteSpecialDialog { host: root.host; hostItem: root.hostItem }
    property FillSeriesDialog fillSeries: FillSeriesDialog { host: root.host; hostItem: root.hostItem }
    property CustomListsDialog customLists: CustomListsDialog { host: root.host; hostItem: root.hostItem }
    property InsertDeleteCellsDialog cells: InsertDeleteCellsDialog { host: root.host; hostItem: root.hostItem }
    property GoToDialog goTo: GoToDialog { host: root.host; hostItem: root.hostItem; onSpecialRequested: root.openGoToSpecial() }
    property GoToSpecialDialog goToSpecial: GoToSpecialDialog { host: root.host; hostItem: root.hostItem }
    property FillAcrossDialog fillAcross: FillAcrossDialog { host: root.host; hostItem: root.hostItem }
    property FindFormatDialog findFormat: FindFormatDialog {
        host: root.host
        hostItem: root.hostItem
        onFormatChosen: function(format) {
            if (forReplace) root.find.replaceFormat = format
            else root.find.findFormat = format
        }
    }
    property FindReplaceDialog find: FindReplaceDialog {
        host: root.host
        hostItem: root.hostItem
        onFormatRequested: function(forReplace, current) { root.findFormat.load(current, forReplace); root.findFormat.open() }
    }

    function openGoToSpecial() { root.goToSpecial.load(); root.goToSpecial.open() }
    function openFind(replace) { root.find.open_(replace) }

    property Connections requests: Connections {
        target: root.host.editing
        function onPasteSpecialRequested() { root.pasteSpecial.load(); root.pasteSpecial.open() }
        function onSeriesRequested() { root.fillSeries.load(); root.fillSeries.open() }
        function onCustomListsRequested() { root.customLists.load(); root.customLists.open() }
        function onCellsDialogRequested(mode) { root.cells.load(mode); root.cells.open() }
        function onGoToRequested() { root.goTo.load(); root.goTo.open() }
        function onGoToSpecialRequested() { root.openGoToSpecial() }
        function onFillAcrossRequested() { root.fillAcross.load(); root.fillAcross.open() }
    }
}
