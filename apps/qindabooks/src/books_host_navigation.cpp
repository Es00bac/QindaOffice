// SPDX-License-Identifier: GPL-3.0-or-later
#include "books_host.h"

namespace QindaOffice::Apps::Books {
namespace {
struct Destination {
    const char *id, *label, *view;
    int section;
    const char *action, *menu, *icon, *group;
};
// AGENT-CONTRACT: one route catalog drives the rail, menu, command search
// and BooksAgent. Existing workspace/action IDs keep their identities.
const Destination routes[] = {
    {"home", QT_TRANSLATE_NOOP("BooksHost", "Home"), "dashboard", 0, "booksGoHomeAction", "viewMenu", "house", "Company"},
    {"invoices", QT_TRANSLATE_NOOP("BooksHost", "Invoices & receipts"), "sales", 0, "booksGoInvoicesAction", "booksSalesMenu", "receipt-text", "Customers"},
    {"estimates", QT_TRANSLATE_NOOP("BooksHost", "Estimates"), "sales", 1, "booksGoEstimatesAction", "booksSalesMenu", "file-text", "Customers"},
    {"customers", QT_TRANSLATE_NOOP("BooksHost", "Customer Center"), "sales", 2, "booksCustomerCenterAction", "booksSalesMenu", "users", "Customers"},
    {"items", QT_TRANSLATE_NOOP("BooksHost", "Item List"), "sales", 3, "booksItemListAction", "booksSalesMenu", "package", "Customers"},
    {"bills", QT_TRANSLATE_NOOP("BooksHost", "Bills & expenses"), "expenses", 0, "booksGoBillsAction", "booksExpensesMenu", "file-input", "Vendors"},
    {"purchaseOrders", QT_TRANSLATE_NOOP("BooksHost", "Purchase orders"), "expenses", 1, "booksGoPurchaseOrdersAction", "booksExpensesMenu", "clipboard-list", "Vendors"},
    {"vendors", QT_TRANSLATE_NOOP("BooksHost", "Vendor Center"), "expenses", 2, "booksVendorCenterAction", "booksExpensesMenu", "store", "Vendors"},
    {"bankFeeds", QT_TRANSLATE_NOOP("BooksHost", "Bank feeds"), "banking", 0, "booksGoBankFeedsAction", "booksBankingMenu", "landmark", "Banking"},
    {"register", QT_TRANSLATE_NOOP("BooksHost", "Use Register"), "banking", 1, "booksUseRegisterAction", "booksBankingMenu", "book-open", "Banking"},
    {"bankRules", QT_TRANSLATE_NOOP("BooksHost", "Bank rules"), "banking", 2, "booksGoBankRulesAction", "booksBankingMenu", "workflow", "Banking"},
    {"chartOfAccounts", QT_TRANSLATE_NOOP("BooksHost", "Chart of Accounts"), "accounting", 0, "booksChartOfAccountsAction", "booksAccountingMenu", "list-tree", "Accountant"},
    {"journal", QT_TRANSLATE_NOOP("BooksHost", "General Journal"), "accounting", 1, "booksGoJournalAction", "booksAccountingMenu", "book-text", "Accountant"},
    {"salesTax", QT_TRANSLATE_NOOP("BooksHost", "Sales Tax Center"), "accounting", 2, "booksSalesTaxCenterAction", "booksAccountingMenu", "percent", "Accountant"},
    {"reports", QT_TRANSLATE_NOOP("BooksHost", "Report Center"), "reports", 0, "booksReportCenterAction", "booksReportsMenu", "chart-line", "Accountant"},
    {"time", QT_TRANSLATE_NOOP("BooksHost", "Time activities"), "time", 0, "booksGoTimeAction", "booksTimeMenu", "timer", "Employees"},
    {"employees", QT_TRANSLATE_NOOP("BooksHost", "Employee Center"), "time", 1, "booksEmployeeCenterAction", "booksTimeMenu", "user-round", "Employees"},
    {"payroll", QT_TRANSLATE_NOOP("BooksHost", "Payroll Center"), "payroll", 0, "booksPayrollCenterAction", "booksPayrollMenu", "wallet-cards", "Employees"},
    {"ownerPay", QT_TRANSLATE_NOOP("BooksHost", "Owner pay"), "payroll", 1, "booksGoOwnerPayAction", "booksPayrollMenu", "hand-coins", "Employees"},
    {"estimatedTaxes", QT_TRANSLATE_NOOP("BooksHost", "Estimated taxes"), "payroll", 2, "booksGoEstimatedTaxesAction", "booksPayrollMenu", "calculator", "Employees"},
    {"payrollEmployees", QT_TRANSLATE_NOOP("BooksHost", "Employee payroll"), "payroll", 3, "booksGoPayrollEmployeesAction", "booksPayrollMenu", "users", "Employees"},
    {"paychecks", QT_TRANSLATE_NOOP("BooksHost", "Paychecks"), "payroll", 4, "booksGoPaychecksAction", "booksPayrollMenu", "receipt", "Employees"},
    {"payrollLiabilities", QT_TRANSLATE_NOOP("BooksHost", "Payroll liabilities"), "payroll", 5, "booksGoPayrollLiabilitiesAction", "booksPayrollMenu", "landmark", "Employees"},
};
QString s(const char *text) { return QString::fromLatin1(text); }
} // namespace

QVariantList BooksHost::destinations()
{
    QVariantList result;
    for (const auto &route : routes)
        result.append(QVariantMap{{s("id"), s(route.id)}, {s("label"), tr(route.label)},
            {s("view"), s(route.view)}, {s("section"), route.section}, {s("action"), s(route.action)},
            {s("iconName"), s(route.icon)}, {s("group"), tr(route.group)}});
    return result;
}

bool BooksHost::navigate(const QString &destination)
{
    for (const auto &route : routes) {
        if (destination != s(route.id)) continue;
        setCurrentView(s(route.view));
        if (m_destination != destination) {
            m_destination = destination;
            emit currentDestinationChanged();
        }
        emit destinationRequested(s(route.view), route.section);
        return true;
    }
    return false;
}

void BooksHost::reportNavigation(const QString &view, int section)
{
    if (view != m_view) return;
    for (const auto &route : routes) {
        if (view != s(route.view) || section != route.section) continue;
        if (m_destination != s(route.id)) {
            m_destination = s(route.id);
            emit currentDestinationChanged();
        }
        return;
    }
}

void BooksHost::createNavigationActions()
{
    for (const auto &route : routes) {
        const QString destination = s(route.id);
        auto *entry = actions()->add(s(route.action), tr(route.label), {}, s(route.icon));
        connect(entry, &Quick::ActionEntry::triggered, this, [this, destination] { navigate(destination); });
        menuTree()->appendTo(s(route.menu), Quick::MenuNode::action(s(route.action)));
    }
}
} // namespace QindaOffice::Apps::Books
