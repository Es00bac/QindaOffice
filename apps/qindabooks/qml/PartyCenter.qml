// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Books.App

// QuickBooks-style name center: select a customer/vendor to see all of its
// transactions and open a posting without losing the list context.
Tk.Flex {
    id: center
    property BooksService books: null
    property BooksHost host: null
    property string kind: "customer"
    property string listObjectName: ""
    property var rows: []
    property var transactions: []
    property var selectedId: 0
    readonly property var selected: rows.find(function(row) { return row.id === center.selectedId }) || ({})
    direction: width < Tk.Theme.size.panelMinWidth * 3 ? Tk.Flex.Column : Tk.Flex.Row
    gap: Tk.Theme.space.md

    function refreshTransactions() {
        transactions = books !== null && books.hasCompany && selectedId > 0
            ? books.documents({ kind: "all", status: "all", partyId: selectedId }) : []
    }
    function resetSelection() {
        let index = rows.findIndex(function(row) { return row.id === center.selectedId })
        if (index < 0 && rows.length > 0) index = 0
        people.currentIndex = index
        selectedId = index >= 0 ? rows[index].id : 0
        refreshTransactions()
    }
    onRowsChanged: Qt.callLater(resetSelection)
    onSelectedIdChanged: {
        const index = rows.findIndex(function(row) { return row.id === center.selectedId })
        if (people.currentIndex !== index) people.currentIndex = index
        refreshTransactions()
        if (visible && host !== null) host.selectedPartyId = selectedId
    }
    onVisibleChanged: if (visible && host !== null) host.selectedPartyId = selectedId
    Component.onCompleted: resetSelection()
    Connections { target: center.books; function onChanged() { center.refreshTransactions() } }

    Tk.DataTable {
        id: people
        objectName: center.listObjectName
        Tk.Flex.grow: 1
        Tk.Flex.basis: 0
        model: center.rows
        alternatingRows: true
        emptyText: center.kind === "customer" ? qsTr("No customers yet") : qsTr("No vendors yet")
        onCurrentIndexChanged: center.selectedId = currentIndex >= 0 && currentIndex < center.rows.length ? center.rows[currentIndex].id : 0
        onActivated: function(index) { center.host.partyDialogRequested(center.kind, center.rows[index].id) }
        columns: [
            Tk.TableColumn { key: "name"; title: qsTr("Name"); flex: 2
                formatter: function(value, row) { return value + (row.active === false ? qsTr(" (inactive)") : "") } },
            Tk.TableColumn { key: "balance"; title: qsTr("Open balance"); width: Tk.Theme.size.tableColumn * 1.5; align: Qt.AlignRight; mono: true
                formatter: function(value, row) { return row.balanceText } }
        ]
    }
    Tk.Flex {
        Tk.Flex.grow: 2
        Tk.Flex.basis: 0
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.sm
        Tk.Flex {
            direction: Tk.Flex.Row
            align: Tk.Flex.Center
            gap: Tk.Theme.space.sm
            Tk.Heading { level: 3; text: String(center.selected.name || qsTr("Transactions")); Tk.Flex.grow: 1; elide: Text.ElideRight }
            Tk.Button { objectName: center.kind + "CenterEdit"; text: qsTr("Edit"); iconName: "pencil"; enabled: center.selectedId > 0
                onClicked: center.host.partyDialogRequested(center.kind, center.selectedId) }
        }
        Tk.Caption { text: [center.selected.company, center.selected.email, center.selected.phone].filter(function(value) { return value }).join(" · "); wrapMode: Text.Wrap; visible: text.length > 0 }
        DocumentTable {
            objectName: center.kind + "CenterTransactions"
            Tk.Flex.grow: 1
            Tk.Flex.basis: 0
            rows: center.transactions
            showDue: false
            showParty: false
            compactColumns: true
            partyTitle: center.kind === "customer" ? qsTr("Customer") : qsTr("Vendor")
            onOpenRequested: function(row) { center.host.documentEditorRequested(String(row.kind), row.id) }
            onCurrentChanged: if (current !== null) {
                center.host.selectedDocumentId = current.id
                center.host.setPrintSource("document", current.id, ({}))
            }
        }
    }
}
