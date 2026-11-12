// SPDX-License-Identifier: GPL-3.0-or-later
#include "books_service.h"
#include "accounts.h"
#include "banking.h"
#include "company_file.h"
#include "documents.h"
#include "lists.h"
#include "purchases.h"
#include "sales.h"

namespace QindaOffice::Apps::Books {
using namespace ::QindaOffice::Books;

QVariantList BooksService::openCredits(qint64 customerId) const
{
    QVariantList result;
    if (auto *company = file()) {
        Documents documents(*company);
        for (const auto &credit : Sales(*company).openCredits(customerId)) {
            auto row = documentRow(credit);
            const auto available = documents.openBalance(credit.id).minor();
            row.insert(QStringLiteral("unapplied"), available);
            row.insert(QStringLiteral("unappliedText"), moneyFormat().text(available));
            result.append(row);
        }
    }
    return result;
}

QVariantList BooksService::vendorCredits(qint64 vendorId) const
{
    QVariantList result;
    if (auto *company = file()) {
        Documents documents(*company);
        DocumentFilter filter;
        filter.kinds = {DocKind::VendorCredit};
        filter.partyId = vendorId;
        filter.includeVoid = false;
        filter.includeDrafts = false;
        for (const auto &credit : documents.list(filter)) {
            const auto available = documents.openBalance(credit.id).minor();
            if (available <= 0) continue;
            auto row = documentRow(credit);
            row.insert(QStringLiteral("unapplied"), available);
            row.insert(QStringLiteral("unappliedText"), moneyFormat().text(available));
            result.append(row);
        }
    }
    return result;
}

QVariantMap BooksService::applyCustomerCredit(const QVariantMap &map)
{
    auto *company = file();
    if (!company) return noCompany();
    QString error;
    const auto amount = moneyFormat().parse(map.value(QStringLiteral("amount")), &error);
    if (!amount) return Format::failure(error);
    const auto date = Format::date(map.value(QStringLiteral("date")));
    return Format::result(Sales(*company).applyCredit(Format::id(map.value(QStringLiteral("sourceDocId"))),
        Format::id(map.value(QStringLiteral("invoiceId"))), company->money(*amount), date.isValid() ? date : todayDate()));
}

QVariantMap BooksService::refundCustomer(const QVariantMap &map)
{
    auto *company = file();
    if (!company) return noCompany();
    QString error;
    const auto amount = moneyFormat().parse(map.value(QStringLiteral("amount")), &error);
    if (!amount) return Format::failure(error);
    RefundInput input;
    input.customerId = Format::id(map.value(QStringLiteral("customerId")));
    input.creditDocId = Format::id(map.value(QStringLiteral("creditDocId")));
    input.bankAccountId = Format::id(map.value(QStringLiteral("bankAccountId")));
    input.amount = company->money(*amount);
    input.date = Format::date(map.value(QStringLiteral("date")));
    if (!input.date.isValid()) input.date = todayDate();
    input.memo = map.value(QStringLiteral("memo")).toString();
    return Format::result(Sales(*company).refund(input));
}

QVariantMap BooksService::applyVendorCredit(const QVariantMap &map)
{
    auto *company = file();
    if (!company) return noCompany();
    QString error;
    const auto amount = moneyFormat().parse(map.value(QStringLiteral("amount")), &error);
    if (!amount) return Format::failure(error);
    const auto date = Format::date(map.value(QStringLiteral("date")));
    return Format::result(Purchases(*company).applyVendorCredit(Format::id(map.value(QStringLiteral("creditId"))),
        Format::id(map.value(QStringLiteral("billId"))), company->money(*amount), date.isValid() ? date : todayDate()));
}

QVariantMap BooksService::createTerms(const QVariantMap &map)
{
    if (auto *company = file()) {
        Terms terms;
        terms.name = map.value(QStringLiteral("name")).toString().trimmed();
        terms.dueDays = map.value(QStringLiteral("dueDays")).toInt();
        return Format::result(Lists(*company).createTerms(terms));
    }
    return noCompany();
}

QVariantMap BooksService::removeAccount(qint64 id)
{
    return file() ? Format::result(ChartOfAccounts(*file()).remove(id)) : noCompany();
}

QVariantMap BooksService::matchBankLine(qint64 lineId, qint64 journalLineId)
{
    return file() ? Format::result(Banking(*file()).match(lineId, journalLineId)) : noCompany();
}

QVariantMap BooksService::integrityCheck() const
{
    if (!file()) return noCompany();
    const auto problems = file()->integrityProblems();
    return {{QStringLiteral("ok"), problems.isEmpty()}, {QStringLiteral("problems"), problems}};
}
} // namespace QindaOffice::Apps::Books
