// SPDX-License-Identifier: GPL-3.0-or-later
#include "books_agent.h"
#include <QStringList>
#include <limits>

namespace QindaOffice::Apps::Books {
namespace {
QString s(const char *text) { return QString::fromLatin1(text); }
QJsonObject text() { return {{s("type"), s("string")}, {s("maxLength"), 65536}}; }
QJsonObject flag() { return {{s("type"), s("boolean")}}; }
QJsonObject integer() { return {{s("type"), s("integer")}, {s("minimum"), 0}, {s("maximum"), 9007199254740991.0}}; }
QJsonObject identifier() {
    // Maps bypass moc's typed qint64 conversion. Bound decimal ID strings
    // here too: QVariant::toLongLong can otherwise turn overflow into zero,
    // which document editors interpret as a request to create a new record.
    static const QString pattern = [] {
        const QString maximum = QString::number(std::numeric_limits<qint64>::max());
        QStringList alternatives{QStringLiteral("[0-9]{1,18}")};
        for (qsizetype i = 0; i < maximum.size(); ++i) {
            const int digit = maximum[i].unicode() - QLatin1Char('0').unicode();
            if (digit == 0) continue;
            auto part = maximum.left(i) + QStringLiteral("[0-%1]").arg(digit - 1);
            if (i + 1 < maximum.size()) part += QStringLiteral("[0-9]{%1}").arg(maximum.size() - i - 1);
            alternatives.append(part);
        }
        alternatives.append(maximum);
        return QStringLiteral("^(") + alternatives.join(QLatin1Char('|')) + QStringLiteral(")$");
    }();
    return {{s("anyOf"), QJsonArray{integer(), QJsonObject{{s("type"), s("string")},
        {s("maxLength"), 19}, {s("pattern"), pattern}}}}};
}
QJsonObject money() {
    return {{s("description"), s("Decimal text in company currency (e.g. 125.50), or an integer in minor units (12550). Never a floating point number.")},
        {s("anyOf"), QJsonArray{text(), QJsonObject{{s("type"), s("integer")}, {s("minimum"), -9007199254740991.0}, {s("maximum"), 9007199254740991.0}}}}};
}
QJsonObject date() { return {{s("type"), s("string")}, {s("pattern"), s("^([0-9]{4}-[0-9]{2}-[0-9]{2})?$")}}; }
QJsonObject choice(std::initializer_list<const char *> values) {
    QJsonArray array;
    for (const auto *value : values) array.append(s(value));
    return {{s("type"), s("string")}, {s("enum"), array}};
}
QJsonObject array(const QJsonObject &item) {
    return {{s("type"), s("array")}, {s("items"), item}, {s("maxItems"), 20000}};
}
QJsonObject object(const QJsonObject &properties, const QJsonArray &required = {}) {
    return {{s("type"), s("object")}, {s("properties"), properties},
        {s("required"), required}, {s("additionalProperties"), false}};
}
QJsonObject document() {
    const auto line = object({{s("id"), identifier()}, {s("itemId"), identifier()}, {s("accountId"), identifier()},
        {s("classId"), identifier()}, {s("customerId"), identifier()}, {s("poLineId"), identifier()}, {s("timeEntryId"), identifier()},
        {s("description"), text()}, {s("quantity"), text()}, {s("rate"), text()},
        {s("amount"), money()}, {s("taxable"), flag()}, {s("closed"), flag()}});
    return object({{s("id"), identifier()}, {s("kind"), choice({"invoice", "estimate", "salesReceipt", "creditMemo", "bill", "expense", "check", "creditCardCharge", "vendorCredit", "purchaseOrder"})},
        {s("state"), choice({"draft", "open"})}, {s("partyId"), identifier()}, {s("date"), date()}, {s("dueDate"), date()},
        {s("termsId"), identifier()}, {s("number"), text()}, {s("memo"), text()}, {s("notes"), text()},
        {s("reference"), text()}, {s("accountId"), identifier()}, {s("paymentAccountId"), identifier()},
        {s("depositAccountId"), identifier()}, {s("taxRateId"), identifier()}, {s("shipTo"), text()}, {s("toPrint"), flag()},
        {s("discountPercent"), text()}, {s("discountAmount"), text()}, {s("lines"), array(line)},
        {s("lockOverrideReason"), text()}, {s("reason"), text()}}, {s("kind"), s("lines")});
}
} // namespace

QJsonObject BooksAgent::serviceSchemas(const QString &domain, const QString &method) const
{
    if (domain == s("payroll")) {
        // Payroll's full maps (including W-4/state/custom-tax structures) are
        // described by the registered service contract and its read/preview
        // operations. The engine remains authoritative for yearly tax rules.
        if (method == s("payrollDraft")) return {{s("payDateIso"), date()}};
        if (method == s("previewPayroll") || method == s("runPayroll")) {
            const auto row = object({{s("employeeId"), identifier()}, {s("hours"), text()}, {s("pay"), text()},
                {s("bonus"), money()}, {s("checkNumber"), text()}, {s("name"), text()}, {s("hourly"), flag()},
                {s("payText"), text()}, {s("frequencyText"), text()}}, {s("employeeId")});
            return {{s("run"), object({{s("payDate"), date()}, {s("periodStart"), date()}, {s("periodEnd"), date()},
                {s("bankAccountId"), identifier()}, {s("toPrint"), flag()}, {s("rows"), array(row)}},
                {s("payDate"), s("periodStart"), s("periodEnd"), s("bankAccountId"), s("rows")})}};
        }
        if (method == s("adjustPaycheck")) return {{s("corrected"), object({
            {s("hours"), text()}, {s("pay"), text()}, {s("bonus"), money()}, {s("payDate"), date()}})}};
        if (method == s("payLiability")) return {{s("map"), object({{s("tax"), text()}, {s("start"), date()},
            {s("end"), date()}, {s("bankAccountId"), identifier()}, {s("date"), date()}, {s("amount"), text()}, {s("reference"), text()}})}};
        if (method == s("payOwner")) return {{s("map"), object({{s("kind"), choice({"draw", "distribution", "dividend"})},
            {s("ownerId"), identifier()}, {s("bankAccountId"), identifier()}, {s("amount"), money()}, {s("date"), date()},
            {s("method"), choice({"check", "transfer"})}, {s("checkNumber"), text()}, {s("toPrint"), flag()}, {s("memo"), text()}})}};
        return {};
    }
    if (method == s("applyCustomerCredit")) return {{s("map"), object({
        {s("sourceDocId"), identifier()}, {s("invoiceId"), identifier()}, {s("amount"), money()}, {s("date"), date()}},
        {s("sourceDocId"), s("invoiceId"), s("amount")})}};
    if (method == s("applyVendorCredit")) return {{s("map"), object({
        {s("creditId"), identifier()}, {s("billId"), identifier()}, {s("amount"), money()}, {s("date"), date()}},
        {s("creditId"), s("billId"), s("amount")})}};
    if (method == s("refundCustomer")) return {{s("map"), object({
        {s("customerId"), identifier()}, {s("creditDocId"), identifier()}, {s("bankAccountId"), identifier()},
        {s("amount"), money()}, {s("date"), date()}, {s("memo"), text()}},
        {s("customerId"), s("creditDocId"), s("bankAccountId"), s("amount")})}};
    if (method == s("createTerms")) return {{s("map"), object({{s("name"), text()},
        {s("dueDays"), QJsonObject{{s("type"), s("integer")}, {s("minimum"), 0}, {s("maximum"), 2147483647}}}},
        {s("name"), s("dueDays")})}};
    if (method == s("saveClass")) return {{s("map"), object({{s("name"), text()}, {s("parentId"), identifier()}}, {s("name")})}};
    if (method == s("saveTaxRate")) return {{s("map"), object({{s("id"), identifier()}, {s("name"), text()},
        {s("percent"), text()}, {s("rate"), text()}, {s("agencyId"), identifier()}, {s("agencyName"), text()}, {s("halfEven"), flag()}})}};
    if (method == s("recordSalesTaxPayment")) return {{s("map"), object({{s("agencyId"), identifier()},
        {s("bankAccountId"), identifier()}, {s("amount"), money()}, {s("date"), date()}, {s("memo"), text()}})}};
    if (method == s("categorize")) return {{s("map"), object({{s("accountId"), identifier()}, {s("partyId"), identifier()},
        {s("classId"), identifier()}, {s("memo"), text()}}, {s("accountId")})}};
    if (method == s("saveRule")) return {{s("map"), object({{s("id"), identifier()}, {s("name"), text()},
        {s("priority"), QJsonObject{{s("type"), s("integer")}, {s("minimum"), -2147483648.0}, {s("maximum"), 2147483647}}},
        {s("payeeContains"), text()}, {s("direction"), choice({"any", "in", "out"})},
        {s("amountMin"), money()}, {s("amountMax"), money()}, {s("bankAccountId"), identifier()},
        {s("accountId"), identifier()}, {s("partyId"), identifier()}, {s("classId"), identifier()},
        {s("memo"), text()}, {s("active"), flag()}})}};
    if (method == s("saveCheckAlignment")) return {{s("map"), object({{s("printer"), text()}, {s("x"), text()},
        {s("y"), text()}, {s("unit"), choice({"in", "mm"})}}, {s("printer"), s("x"), s("y"), s("unit")})}};
    if (method == s("saveDocument") || method == s("computeTotals")) return {{s("draft"), document()}};
    if (method == s("documents")) return {{s("filter"), object({{s("kind"), text()}, {s("status"), text()},
        {s("from"), date()}, {s("to"), date()}, {s("partyId"), identifier()}, {s("search"), text()}})}};
    if (method == s("saveParty")) return {{s("map"), object({{s("id"), identifier()},
        {s("kind"), choice({"customer", "vendor", "owner"})}, {s("name"), text()}, {s("company"), text()},
        {s("email"), text()}, {s("phone"), text()}, {s("address"), text()}, {s("shippingAddress"), text()},
        {s("notes"), text()}, {s("contact"), text()}, {s("billingAddress"), text()},
        {s("termsId"), identifier()}, {s("defaultAccountId"), identifier()},
        {s("taxRateId"), identifier()}, {s("taxId"), text()}, {s("is1099"), flag()}, {s("active"), flag()}})}};
    if (method == s("saveAccount")) return {{s("map"), object({{s("id"), identifier()}, {s("type"), text()},
        {s("number"), text()}, {s("name"), text()}, {s("description"), text()}, {s("parentId"), identifier()},
        {s("openingBalance"), money()}, {s("openingDate"), date()}})}};
    if (method == s("saveItem")) return {{s("map"), object({{s("id"), identifier()}, {s("name"), text()},
        {s("type"), choice({"service", "product", "other"})}, {s("kind"), text()},
        {s("description"), text()}, {s("sku"), text()}, {s("price"), money()}, {s("cost"), money()},
        {s("incomeAccountId"), identifier()}, {s("expenseAccountId"), identifier()}, {s("taxable"), flag()}, {s("active"), flag()}})}};
    if (method == s("receivePayment")) return {{s("map"), object({{s("customerId"), identifier()},
        {s("date"), date()}, {s("amount"), money()}, {s("depositAccountId"), identifier()},
        {s("reference"), text()}, {s("memo"), text()}, {s("method"), text()},
        {s("applications"), array(object({{s("invoiceId"), identifier()}, {s("amount"), money()}}))}}, {s("customerId"), s("amount")})}};
    if (method == s("payBills")) return {{s("map"), object({{s("date"), date()},
        {s("paymentAccountId"), identifier()}, {s("reference"), text()}, {s("toPrint"), flag()},
        {s("bills"), array(object({{s("billId"), identifier()}, {s("amount"), money()}}))}}, {s("paymentAccountId"), s("bills")})}};
    if (method == s("postJournalEntry") || method == s("checkJournalEntry")) return {{s("map"), object({
        {s("id"), identifier()}, {s("date"), date()}, {s("number"), text()}, {s("memo"), text()},
        {s("reason"), text()}, {s("lockOverrideReason"), text()},
        {s("lines"), array(object({{s("accountId"), identifier()}, {s("debit"), money()}, {s("credit"), money()},
            {s("partyId"), identifier()}, {s("classId"), identifier()}, {s("memo"), text()}}))}}, {s("lines")})}};
    if (method == s("transfer")) return {{s("map"), object({{s("fromAccountId"), identifier()}, {s("toAccountId"), identifier()},
        {s("amount"), money()}, {s("date"), date()}, {s("memo"), text()}}, {s("fromAccountId"), s("toAccountId"), s("amount")})}};
    if (method == s("deposit")) return {{s("map"), object({{s("accountId"), identifier()}, {s("bankAccountId"), identifier()},
        {s("date"), date()}, {s("memo"), text()}, {s("paymentIds"), array(identifier())}}, {s("paymentIds")})}};
    if (method == s("runReport") || method == s("exportReport")) return {{s("options"), object({
        {s("from"), date()}, {s("to"), date()}, {s("asOf"), date()}, {s("basis"), choice({"cash", "accrual"})},
        {s("comparison"), choice({"none", "priorPeriod", "priorYear"})}, {s("columns"), text()},
        {s("sessionId"), identifier()}, {s("accountId"), identifier()}, {s("fiscalYear"), integer()}, {s("classId"), identifier()}})}};
    if (method == s("saveEmployee")) return {{s("map"), object({{s("id"), identifier()}, {s("name"), text()},
        {s("email"), text()}, {s("phone"), text()}, {s("address"), text()}, {s("notes"), text()},
        {s("rate"), text()}, {s("active"), flag()}})}};
    if (method == s("saveTimeEntry")) return {{s("map"), object({{s("id"), identifier()}, {s("date"), date()},
        {s("worker"), text()}, {s("customerId"), identifier()}, {s("itemId"), identifier()}, {s("duration"), text()},
        {s("billable"), flag()}, {s("notes"), text()}, {s("classId"), identifier()}}, {s("worker"), s("duration")})}};
    return {};
}
} // namespace QindaOffice::Apps::Books
