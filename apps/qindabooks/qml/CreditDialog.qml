// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QindaTK as Tk
import QindaOffice.Books.App

Tk.Dialog {
    id: dialog
    objectName: "creditDialog"
    property BooksService books: null
    property string kind: "customer"
    property bool refund: false
    property var parties: []
    property var credits: []
    property var targets: []
    property var accounts: []
    readonly property var source: credits[creditBox.currentIndex] || ({})
    title: refund ? qsTr("Give a customer refund") : kind === "customer" ? qsTr("Apply customer credit") : qsTr("Apply vendor credit")
    primaryText: refund ? qsTr("Record refund") : qsTr("Apply credit")
    secondaryText: qsTr("Cancel")
    primaryEnabled: source.id > 0 && (refund ? accountBox.currentIndex >= 0 : targetBox.currentIndex >= 0) && amount.text.length > 0
    dialogWidth: Tk.Theme.size.dialogWidth * 1.5

    function openFor(partyKind, isRefund, selectedPartyId) {
        kind = partyKind
        refund = isRefund
        parties = books.parties(kind, false)
        accounts = books.bankAccounts()
        const selected = parties.findIndex(function(p) { return p.id === Number(selectedPartyId || 0) })
        partyBox.currentIndex = selected >= 0 ? selected : (parties.length > 0 ? 0 : -1)
        accountBox.currentIndex = accounts.length > 0 ? 0 : -1
        date.text = books.today
        memo.text = ""
        error.visible = false
        reload()
        open()
    }
    function reload() {
        const party = parties[partyBox.currentIndex]
        credits = party === undefined ? [] : (kind === "customer" ? books.openCredits(party.id) : books.vendorCredits(party.id))
        targets = party === undefined || refund ? [] : (kind === "customer" ? books.openInvoices(party.id) : books.unpaidBills(party.id))
        creditBox.currentIndex = credits.length > 0 ? 0 : -1
        targetBox.currentIndex = targets.length > 0 ? 0 : -1
        updateAmount()
    }
    function updateAmount() { amount.text = source.id > 0 ? books.formatPlain(source.unapplied) : "" }
    onAccepted: {
        const party = parties[partyBox.currentIndex]
        const target = targets[targetBox.currentIndex]
        let result
        if (refund) result = books.refundCustomer({ customerId: party.id, creditDocId: source.id,
            bankAccountId: accounts[accountBox.currentIndex].id, amount: amount.text, date: date.text, memo: memo.text })
        else if (kind === "customer") result = books.applyCustomerCredit({ sourceDocId: source.id,
            invoiceId: target.id, amount: amount.text, date: date.text })
        else result = books.applyVendorCredit({ creditId: source.id, billId: target.id, amount: amount.text, date: date.text })
        if (!result.ok) { error.text = String(result.error || ""); error.visible = true; Qt.callLater(dialog.open) }
    }
    Tk.Flex {
        direction: Tk.Flex.Column
        gap: Tk.Theme.space.md
        Tk.Notice { id: error; objectName: "creditError"; visible: false; variant: "danger"; title: qsTr("Not recorded") }
        Tk.Caption { text: dialog.refund ? qsTr("Record money returned against an unapplied payment or credit memo.")
            : qsTr("Apply existing credit without recording another payment."); wrapMode: Text.Wrap }
        Tk.Grid {
            columns: dialog.width < Tk.Theme.size.panelMinWidth * 3 ? "1fr" : "1fr 1fr"
            columnGap: Tk.Theme.space.lg
            rowGap: Tk.Theme.space.sm
            Tk.PropertyRow { label: dialog.kind === "customer" ? qsTr("Customer") : qsTr("Vendor")
                Tk.ComboBox { id: partyBox; objectName: "creditParty"; model: dialog.parties; textRole: "name"; onActivated: dialog.reload() } }
            Tk.PropertyRow { label: qsTr("Date")
                Tk.TextField { id: date; objectName: "creditDate"; mono: true; placeholderText: qsTr("yyyy-mm-dd") } }
            Tk.PropertyRow { label: qsTr("Available credit")
                Tk.ComboBox { id: creditBox; objectName: "creditSource"; textRole: "label"
                    model: dialog.credits.map(function(row) { return { label: String(row.number || row.kindLabel) + " · " + row.unappliedText } })
                    onActivated: dialog.updateAmount() } }
            Tk.PropertyRow { visible: !dialog.refund; label: dialog.kind === "customer" ? qsTr("Apply to invoice") : qsTr("Apply to bill")
                Tk.ComboBox { id: targetBox; objectName: "creditTarget"; textRole: "label"
                    model: dialog.targets.map(function(row) { return { label: String(row.number || row.id) + " · " + row.balanceText } }) } }
            Tk.PropertyRow { visible: dialog.refund; label: qsTr("Refund from")
                Tk.ComboBox { id: accountBox; objectName: "creditBankAccount"; model: dialog.accounts; textRole: "name" } }
            Tk.PropertyRow { label: qsTr("Amount")
                Tk.TextField { id: amount; objectName: "creditAmount"; mono: true } }
            Tk.PropertyRow { visible: dialog.refund; label: qsTr("Memo")
                Tk.TextField { id: memo; objectName: "creditMemo" } }
        }
        Tk.Caption { visible: dialog.credits.length === 0; text: qsTr("This name has no unapplied credit."); wrapMode: Text.Wrap }
    }
}
