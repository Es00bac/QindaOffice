// SPDX-License-Identifier: GPL-3.0-or-later
#include "books_app_test_support.h"
#include "books_agent.h"
#include "agent_host.h"
#include "agent_schema.h"
#include "lists.h"
#include <QJsonDocument>
#include <QMetaMethod>

using namespace BooksAppTest;
using namespace QindaOffice::Apps::Books;
using QindaTK::AgentHost;
namespace {
QString s(const char *text) { return QString::fromLatin1(text); }
bool completed(const QJsonObject &result) { return result.value(s("status")).toString() == s("completed"); }
qint64 resultId(const QJsonObject &result) { return result.value(s("result")).toObject().value(s("id")).toInteger(); }
QString json(const QJsonObject &value) { return QString::fromUtf8(QJsonDocument(value).toJson(QJsonDocument::Compact)); }

struct Session {
    QTemporaryDir dir;
    BooksHost window;
    AgentHost host;
    int sequence = 0;
    QJsonObject created;
    Session() {
        window.books()->setToday(kToday);
        host.addProvider(window.agentProvider(), AgentHost::Grant::Edit);
        created = call("books.createCompany", {{s("fileUrl"), url(dir, s("company.qbooks")).toString()},
            {s("settings"), QJsonObject{{s("name"), s("Agent Books LLC")}}}, {s("templateId"), s("general")}});
    }
    QJsonObject request(const char *action, const QJsonObject &arguments = {}) {
        return {{s("document_id"), window.agentProvider()->id()}, {s("action"), s(action)},
            {s("arguments"), arguments}, {s("if_revision"), window.agentProvider()->revision()},
            {s("request_id"), QString::number(++sequence)}};
    }
    QJsonObject call(const char *action, const QJsonObject &arguments = {}) {
        return host.request(s("action.invoke"), request(action, arguments));
    }
    qint64 account(const char *operation) {
        return call(operation).value(s("result")).toArray().first().toObject().value(s("id")).toInteger();
    }
    qint64 party(const char *kind, const char *name) {
        return resultId(call("books.saveParty", {{s("map"), QJsonObject{{s("kind"), s(kind)}, {s("name"), s(name)}}}}));
    }
    QJsonObject draft(const char *kind, qint64 partyId, qint64 accountId, const char *amount) {
        return {{s("kind"), s(kind)}, {s("partyId"), partyId}, {s("date"), s("2026-03-01")},
            {s("lines"), QJsonArray{QJsonObject{{s("accountId"), accountId}, {s("description"), s("Work")}, {s("amount"), s(amount)}}}}};
    }
};
} // namespace

class QindaBooksAgentTest final : public QObject {
    Q_OBJECT
private slots:
    void everyPublicServiceOperationIsExplicitlyRegistered() {
        Session session;
        QVERIFY2(completed(session.created), qPrintable(json(session.created)));
        const auto *provider = session.window.agentProvider();
        QVERIFY(provider != nullptr);
        QVERIFY2(provider->state()[s("registration_errors")].toArray().isEmpty(), qPrintable(json(provider->state())));
        const auto catalog = provider->actions();
        QVERIFY(catalog.size() >= 194);
        QHash<QString, QJsonObject> actions;
        for (const auto &value : catalog) {
            const auto action = value.toObject();
            const QString id = action[s("id")].toString();
            QVERIFY2(!actions.contains(id), qPrintable(id));
            actions.insert(id, action);
        }
        for (const auto &[service, domain] : QList<QPair<const QObject *, QString>>{
                 {session.window.books(), s("books")}, {session.window.payroll(), s("payroll")}}) {
            const auto *meta = service->metaObject();
            for (int i = meta->methodOffset(); i < meta->methodCount(); ++i) {
                const auto method = meta->method(i);
                if (method.methodType() != QMetaMethod::Method) continue;
                const QString id = domain + QLatin1Char('.') + QString::fromLatin1(method.name());
                QVERIFY2(actions.contains(id), qPrintable(id));
                QCOMPARE(actions[id][s("readOnly")].toBool(), method.isConst());
                QVERIFY2(!actions[id][s("description")].toString().isEmpty(), qPrintable(id));
                const auto schema = actions[id][s("inputSchema")].toObject();
                QVERIFY(!schema[s("additionalProperties")].toBool(true));
                const auto invalid = QindaTK::validateAgentJson(QJsonObject{}, schema);
                QVERIFY2(!invalid.contains(s("schema")), qPrintable(id + s(": ") + invalid));
            }
        }
        QVERIFY(!actions.contains(s("books.deleteLater")));
        QVERIFY(!actions.contains(s("books.setToday")));
        QVERIFY(!actions.contains(s("books.file")));
    }

    void invoicePaymentRetryAuditAndClosedPeriodUseTheRealLedger() {
        Session session;
        QVERIFY2(completed(session.created), qPrintable(json(session.created)));
        const auto income = session.account("books.incomeAccounts");
        const auto bank = session.account("books.paymentAccounts");
        const auto customer = session.party("customer", "Harbor Books");
        QVERIFY(income && bank && customer);
        auto draft = session.draft("invoice", customer, income, "125.50");
        const auto request = session.request("books.saveDocument", {{s("draft"), draft}});
        const auto posted = session.host.request(s("action.invoke"), request);
        QVERIFY2(completed(posted), qPrintable(json(posted)));
        const auto invoice = resultId(posted);
        QVERIFY(invoice > 0);
        const auto replay = session.host.request(s("action.invoke"), request);
        QVERIFY(replay[s("replayed")].toBool());
        QCOMPARE(resultId(replay), invoice);
        QCOMPARE(session.window.books()->documents({{s("kind"), s("invoice")}}).size(), 1);
        auto bad = draft;
        bad[s("lines")] = QJsonArray{QJsonObject{{s("accountId"), income}, {s("ammount"), s("500")}}};
        QCOMPARE(session.call("books.saveDocument", {{s("draft"), bad}})[s("status")].toString(), s("validation_failed"));
        QCOMPARE(session.window.books()->documents({{s("kind"), s("invoice")}}).size(), 1);
        bad = draft;
        bad[s("id")] = s("9223372036854775808");
        QCOMPARE(session.call("books.saveDocument", {{s("draft"), bad}})[s("status")].toString(), s("validation_failed"));
        QCOMPARE(session.window.books()->documents({{s("kind"), s("invoice")}}).size(), 1);
        const QJsonArray applications{QJsonObject{{s("invoiceId"), invoice}, {s("amount"), s("125.50")}}};
        const QJsonObject payment{
            {s("customerId"), customer}, {s("amount"), s("125.50")}, {s("date"), s("2026-03-02")},
            {s("depositAccountId"), bank}, {s("applications"), applications}};
        const auto paid = session.call("books.receivePayment", {{s("map"), payment}});
        QVERIFY2(completed(paid), qPrintable(json(paid)));
        QCOMPARE(session.call("books.document", {{s("id"), invoice}})[s("result")].toObject()[s("balance")].toInteger(), 0);
        bool attributed = false;
        for (const auto &row : session.window.books()->auditTrail(s("document"), invoice))
            attributed |= row.toMap()[s("user")].toString() == s("agent/local:books.saveDocument");
        QVERIFY(attributed);
        QVERIFY(!session.window.books()->file()->userName().startsWith(s("agent/local:")));
        QVERIFY(completed(session.call("books.setLockDate", {{s("isoDate"), s("2026-03-31")}, {s("reason"), s("Month closed")}})));
        const auto refused = session.call("books.saveDocument", {{s("draft"), draft}});
        QCOMPARE(refused[s("status")].toString(), s("validation_failed"));
        draft[s("lockOverrideReason")] = s("Accountant correction authorized for March");
        QVERIFY(completed(session.call("books.saveDocument", {{s("draft"), draft}})));
        QVERIFY(completed(session.call("books.integrityCheck")));
    }

    void customerRefundAndBothCreditApplicationsShareTheEngine() {
        Session session;
        QVERIFY(completed(session.created));
        const auto income = session.account("books.incomeAccounts");
        const auto expense = session.account("books.expenseAccounts");
        const auto bank = session.account("books.paymentAccounts");
        const auto customer = session.party("customer", "A customer");
        const auto vendor = session.party("vendor", "A vendor");
        const auto invoice = resultId(session.call("books.saveDocument", {{s("draft"), session.draft("invoice", customer, income, "100.00")}}));
        const auto credit = resultId(session.call("books.saveDocument", {{s("draft"), session.draft("creditMemo", customer, income, "60.00")}}));
        QVERIFY(invoice && credit);
        auto applied = session.call("books.applyCustomerCredit", {{s("map"), QJsonObject{
            {s("sourceDocId"), credit}, {s("invoiceId"), invoice}, {s("amount"), s("40.00")}}}});
        QVERIFY2(completed(applied), qPrintable(json(applied)));
        QCOMPARE(session.window.books()->document(invoice)[s("balance")].toLongLong(), 6000);
        const auto credits = session.call("books.openCredits", {{s("customerId"), customer}})[s("result")].toArray();
        QCOMPARE(credits.size(), 1);
        QCOMPARE(credits.first().toObject()[s("unapplied")].toInteger(), 2000);
        const auto refund = session.call("books.refundCustomer", {{s("map"), QJsonObject{
            {s("customerId"), customer}, {s("creditDocId"), credit}, {s("bankAccountId"), bank}, {s("amount"), s("20.00")}}}});
        QVERIFY2(completed(refund), qPrintable(json(refund)));
        QVERIFY(session.call("books.openCredits", {{s("customerId"), customer}})[s("result")].toArray().isEmpty());
        const auto bill = resultId(session.call("books.saveDocument", {{s("draft"), session.draft("bill", vendor, expense, "100.00")}}));
        const auto vendorCredit = resultId(session.call("books.saveDocument", {{s("draft"), session.draft("vendorCredit", vendor, expense, "50.00")}}));
        QVERIFY(bill && vendorCredit);
        applied = session.call("books.applyVendorCredit", {{s("map"), QJsonObject{
            {s("creditId"), vendorCredit}, {s("billId"), bill}, {s("amount"), s("50.00")}}}});
        QVERIFY2(completed(applied), qPrintable(json(applied)));
        QCOMPARE(session.window.books()->document(bill)[s("balance")].toLongLong(), 5000);
        QVERIFY(session.window.books()->vendorCredits(vendor).isEmpty());
        QVERIFY(session.window.books()->file()->integrityProblems().isEmpty());
    }

    void readGrantPagesAndRevisionsRemainAccurate() {
        Session session;
        QVERIFY(completed(session.created));
        for (int i = 0; i < 205; ++i) QVERIFY(ok(session.window.books()->saveParty({{s("kind"), s("customer")}, {s("name"), QStringLiteral("Customer %1").arg(i, 3, 10, QLatin1Char('0'))}})));
        auto *provider = session.window.agentProvider();
        session.host.setGrant(provider->id(), AgentHost::Grant::Read);
        QSet<qint64> seen;
        int offset = 0;
        do {
            const auto result = session.call("books.parties", {{s("kind"), s("customer")},
                {s("_page"), QJsonObject{{s("offset"), offset}, {s("limit"), 50}}}});
            QVERIFY2(completed(result), qPrintable(json(result)));
            QVERIFY(result[s("read_only")].toBool());
            QCOMPARE(result[s("page")].toObject()[s("total")].toInt(), 205);
            for (const auto &row : result[s("result")].toArray()) {
                const auto id = row.toObject()[s("id")].toInteger();
                QVERIFY(!seen.contains(id));
                seen.insert(id);
            }
            const auto next = result[s("page")].toObject()[s("next_offset")];
            if (next.isNull()) break;
            offset = next.toInt();
        } while (offset < 205);
        QCOMPARE(seen.size(), 205);
        QCOMPARE(session.call("books.saveParty", {{s("map"), QJsonObject{{s("name"), s("Refused")}}}})[s("status")].toString(), s("read_only"));
        auto oldRequest = session.request("books.accounts");
        QVERIFY(ok(session.window.books()->saveParty({{s("name"), s("Human edit")}})));
        QCOMPARE(session.host.request(s("action.invoke"), oldRequest)[s("status")].toString(), s("stale_revision"));
        session.host.setGrant(provider->id(), AgentHost::Grant::Off);
        QCOMPARE(session.call("books.accounts")[s("status")].toString(), s("access_denied"));
    }

    void navigationFileOutputsAndSaveAsAreConcrete() {
        Session session;
        QVERIFY(completed(session.created));
        for (const auto &routeValue : BooksHost::destinations()) {
            const auto route = QJsonObject::fromVariantMap(routeValue.toMap());
            const auto result = session.call("books.navigate", {{s("destination"), route[s("id")]}});
            QVERIFY2(completed(result), qPrintable(json(result)));
            QCOMPARE(session.window.currentDestination(), route[s("id")].toString());
            QCOMPARE(session.window.currentView(), route[s("view")].toString());
        }
        QVERIFY(!completed(session.call("books.activateCommand", {{s("id"), s("agentEdit")}})));
        QVERIFY(!completed(session.call("books.navigate", {{s("destination"), s("missing")}})));
        QVERIFY(!completed(session.call("books.backupTo", {{s("fileUrl"), s("https://example.invalid/a")}})));
        const auto reportPath = url(session.dir, s("balance.pdf"));
        const auto exported = session.call("books.exportReport", {{s("id"), s("balance_sheet")},
            {s("options"), QJsonObject{{s("asOf"), s("2026-03-31")}}}, {s("fileUrl"), reportPath.toString()}, {s("format"), s("pdf")}});
        QVERIFY2(completed(exported), qPrintable(json(exported)));
        QFile pdf(reportPath.toLocalFile());
        QVERIFY(pdf.open(QIODevice::ReadOnly));
        QVERIFY(pdf.read(5) == QByteArrayLiteral("%PDF-"));
        const auto original = session.window.booksDocument()->canonicalPath();
        const auto copy = url(session.dir, s("copy.qbooks"));
        QVERIFY(completed(session.call("books.saveAs", {{s("fileUrl"), copy.toString()}})));
        QCOMPARE(session.window.booksDocument()->canonicalPath(), copy.toLocalFile());
        QVERIFY(!completed(session.call("books.saveAs", {{s("fileUrl"), copy.toString()}})));
        QVERIFY(session.party("customer", "Only in copy") > 0);
        QString error;
        const auto source = QindaOffice::Books::CompanyFile::open(original, &error);
        QVERIFY2(source != nullptr, qPrintable(error));
        QVERIFY(QindaOffice::Books::Lists(*source).parties(QindaOffice::Books::PartyKind::Customer).isEmpty());
    }

    void accountOpeningBalancesAreAtomicAndDatesDoNotSilentlyDefault() {
        Session session;
        QVERIFY(completed(session.created));
        const auto count = session.window.books()->accounts(true).size();
        const QJsonObject map{{s("name"), s("New bank")}, {s("number"), s("1099")},
            {s("type"), s("Bank")}, {s("openingBalance"), s("12.345")}, {s("openingDate"), s("2026-03-01")}};
        const auto before = session.window.agentProvider()->revision();
        const auto failed = session.call("books.saveAccount", {{s("map"), map}});
        QCOMPARE(failed[s("status")].toString(), s("validation_failed"));
        QCOMPARE(session.window.books()->accounts(true).size(), count);
        QCOMPARE(session.window.agentProvider()->revision(), before);
        auto valid = map;
        valid[s("openingBalance")] = s("250.00");
        QVERIFY(completed(session.call("books.saveAccount", {{s("map"), valid}})));
        QCOMPARE(session.window.books()->accounts(true).size(), count + 1);
        auto draft = session.draft("invoice", session.party("customer", "Dates"), session.account("books.incomeAccounts"), "10.00");
        draft[s("date")] = s("2026-02-30");
        QVERIFY(!completed(session.call("books.saveDocument", {{s("draft"), draft}})));
        QVERIFY(session.window.books()->documents({{s("kind"), s("invoice")}}).isEmpty());
        const auto agencies = session.window.books()->taxAgencies().size();
        const QJsonObject badRate{{s("name"), s("")}, {s("agencyName"), s("New agency must roll back")}, {s("rate"), s("8.25")}};
        const auto rate = session.call("books.saveTaxRate", {{s("map"), badRate}});
        QCOMPARE(rate[s("status")].toString(), s("validation_failed"));
        QCOMPARE(session.window.books()->taxAgencies().size(), agencies);
    }

    void payrollRunsAndConnectionJobsReturnRealOutcomes() {
        Session session;
        QVERIFY(completed(session.created));
        const auto bank = session.account("books.paymentAccounts");
        const QJsonObject setup{{s("entity"), s("sCorporation")}, {s("ein"), s("00-0000000")},
            {s("colorado"), false}, {s("stateCode"), s("TX")}, {s("payrollBankAccountId"), bank}};
        auto result = session.call("payroll.saveSetup", {{s("map"), setup}});
        QVERIFY2(completed(result), qPrintable(json(result)));
        const QJsonObject employee{{s("firstName"), s("Jane")}, {s("lastName"), s("Doe")}, {s("ssn"), s("900-00-0001")},
            {s("street"), s("1 Elm Street")}, {s("city"), s("Austin")}, {s("state"), s("TX")}, {s("zip"), s("78701")},
            {s("payType"), s("salary")}, {s("payRate"), s("78000")}, {s("frequency"), s("biweekly")},
            {s("w4Status"), s("singleOrMarriedSeparately")}, {s("ownerEmployee"), true}};
        result = session.call("payroll.saveEmployee", {{s("map"), employee}});
        QVERIFY2(completed(result), qPrintable(json(result)));
        auto run = session.call("payroll.payrollDraft", {{s("payDateIso"), s("2026-03-27")}})[s("result")].toObject();
        run[s("toPrint")] = false;
        result = session.call("payroll.previewPayroll", {{s("run"), run}});
        QVERIFY2(completed(result), qPrintable(json(result)));
        result = session.call("payroll.runPayroll", {{s("run"), run}});
        QVERIFY2(completed(result), qPrintable(json(result)));
        result = session.call("payroll.paychecks", {{s("fromIso"), s("2026-01-01")}, {s("toIso"), s("2026-12-31")}});
        QCOMPARE(result[s("result")].toArray().size(), 1);
        result = session.call("books.syncConnections");
        QVERIFY2(completed(result), qPrintable(json(result)));
        const auto id = result[s("result")].toObject()[s("id")].toString();
        QVERIFY(!id.isEmpty());
        QTRY_COMPARE(session.call("books.job", {{s("id"), id}})[s("result")].toObject()[s("state")].toString(), s("finished"));
        QVERIFY(!session.window.agentProvider()->state()[s("notifications")].toArray().isEmpty());
        auto outcome = session.call("books.job", {{s("id"), id}})[s("result")].toObject()[s("outcome")].toObject();
        QVERIFY(outcome.contains(s("status")));
        const QVariantMap partial{{s("ok"), false}, {s("imported"), 2}, {s("errors"), QStringList{s("Fixture error")}}};
        emit session.window.books()->connectionSyncFinished(id, partial);
        outcome = session.call("books.job", {{s("id"), id}})[s("result")].toObject()[s("outcome")].toObject();
        QCOMPARE(outcome[s("status")].toString(), s("partial"));
        const auto copy = url(session.dir, s("job-copy.qbooks"));
        QVERIFY(completed(session.call("books.saveAs", {{s("fileUrl"), copy.toString()}})));
        emit session.window.books()->connectionSyncFinished(id, partial);
        QVERIFY(!completed(session.call("books.job", {{s("id"), id}})));
    }

    void nativePrintSourcesExportAndRejectAnUnknownPrinter() {
        Session session;
        QVERIFY(completed(session.created));
        const auto selected = session.call("books.setPrintSource", {{s("kind"), s("report")}, {s("id"), s("balance_sheet")},
            {s("options"), QJsonObject{{s("asOf"), s("2026-03-31")}}}});
        QVERIFY2(completed(selected), qPrintable(json(selected)));
        const auto path = url(session.dir, s("print-source.pdf"));
        const auto exported = session.call("books.exportPrintSource", {{s("fileUrl"), path.toString()}});
        QVERIFY2(completed(exported), qPrintable(json(exported)));
        QFile file(path.toLocalFile());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.read(5), QByteArrayLiteral("%PDF-"));
        const auto prepared = session.request("books.print", {{s("printerName"), s("No such printer - fixture")}});
        session.window.setPrintSource(s("report"), s("profit_and_loss"), {{s("from"), s("2026-03-01")}, {s("to"), s("2026-03-31")}});
        QCOMPARE(session.host.request(s("action.invoke"), prepared)[s("status")].toString(), s("stale_revision"));
        const auto refused = session.call("books.print", {{s("printerName"), s("No such printer - fixture")}});
        QCOMPARE(refused[s("status")].toString(), s("validation_failed"));
    }
};
BOOKS_APP_TEST_MAIN(QindaBooksAgentTest)
#include "tst_qindabooks_agent.moc"
