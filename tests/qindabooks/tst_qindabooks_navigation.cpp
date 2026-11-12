// SPDX-License-Identifier: GPL-3.0-or-later
#include "books_window_scene.h"
#include "agent_host.h"
#include "support/quick_dump.h"
#include <QJsonDocument>
#include <QQuickItem>
#include <QUuid>

using namespace BooksAppTest;
namespace {
QString s(const char *text) { return QString::fromLatin1(text); }
QJsonObject invoke(QindaTK::AgentHost &host, BooksHost &window, const char *action, const QJsonObject &arguments) {
    return host.request(s("action.invoke"), {{s("document_id"), window.agentProvider()->id()},
        {s("action"), s(action)}, {s("arguments"), arguments},
        {s("if_revision"), window.agentProvider()->revision()}, {s("request_id"), QUuid::createUuid().toString()}});
}
} // namespace

class QindaBooksNavigationTest : public QObject {
    Q_OBJECT
private slots:
    void centersAndRoutesAreSharedWithAgents() {
        for (const int width : {1280, 520}) {
            WindowScene scene(QSize(width, 840));
            QVERIFY2(scene.window != nullptr, qPrintable(scene.error));
            QVERIFY(QTest::qWaitForWindowExposed(scene.window));
            QindaTK::AgentHost agents;
            QVERIFY(agents.addProvider(scene.host.agentProvider(), QindaTK::AgentHost::Grant::Edit));
            for (const auto &value : BooksHost::destinations()) {
                const auto route = value.toMap();
                const auto result = invoke(agents, scene.host, "books.navigate", {{s("destination"), route[s("id")].toString()}});
                QVERIFY2(result[s("status")].toString() == s("completed"), QJsonDocument(result).toJson().constData());
                QTRY_COMPARE(scene.host.currentDestination(), route[s("id")].toString());
                QCOMPARE(scene.host.currentView(), route[s("view")].toString());
                const auto *rail = scene.object(s("booksRail"));
                QVERIFY(rail != nullptr);
                QCOMPARE(rail->property("currentId").toString(), route[s("id")].toString());
            }
            QVERIFY(scene.host.actions()->trigger(s("booksCustomerCenterAction")));
            auto *center = scene.object(s("salesCustomers"));
            QVERIFY(center != nullptr);
            QTRY_VERIFY(center->property("visible").toBool());
            center->setProperty("selectedId", scene.harbor);
            auto *transactions = scene.object(s("customerCenterTransactions"));
            QVERIFY(transactions != nullptr);
            QTRY_VERIFY(transactions->property("count").toInt() > 0);
            auto *item = qobject_cast<QQuickItem *>(transactions);
            QVERIFY(item != nullptr);
            QTRY_VERIFY(item->width() > 0 && item->height() > 0);
            QTest::qWait(100);
            QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindabooks_customer_center_%1").arg(width));
            const auto selected = invoke(agents, scene.host, "books.selectParty", {{s("id"), scene.riverbend}});
            QCOMPARE(selected[s("status")].toString(), s("completed"));
            QCOMPARE(scene.host.selectedPartyId(), scene.riverbend);
            auto *invoiceEditor = scene.openThrough(s("booksNewInvoiceAction"), s("documentEditor"));
            QVERIFY(invoiceEditor != nullptr);
            QTRY_COMPARE(scene.object(s("documentParty"))->property("currentText").toString(), s("Riverbend Books"));
            QVERIFY(QMetaObject::invokeMethod(invoiceEditor, "reject"));
            QTRY_VERIFY(!invoiceEditor->property("visible").toBool());
            QVERIFY(scene.host.actions()->trigger(s("booksVendorCenterAction")));
            center = scene.object(s("expenseVendors"));
            center->setProperty("selectedId", scene.printer);
            transactions = scene.object(s("vendorCenterTransactions"));
            QTRY_VERIFY(transactions->property("count").toInt() > 0);
            QTest::qWait(100);
            QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindabooks_vendor_center_%1").arg(width));
            auto *tabs = scene.object(s("expensesTabs"));
            QVERIFY(QMetaObject::invokeMethod(tabs, "tabActivated", Q_ARG(int, 1)));
            QTRY_COMPARE(scene.host.currentDestination(), s("purchaseOrders"));
        }
    }

    void modalStateReadsAndExplicitDiscardAreHonest() {
        WindowScene scene(QSize(1280, 840));
        QVERIFY2(scene.window != nullptr, qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QindaTK::AgentHost agents;
        QVERIFY(agents.addProvider(scene.host.agentProvider(), QindaTK::AgentHost::Grant::Edit));
        QVERIFY(scene.host.actions()->trigger(s("booksNewInvoiceAction")));
        auto *editor = scene.object(s("documentEditor"));
        QVERIFY(editor != nullptr);
        QTRY_VERIFY(editor->property("opened").toBool());
        QTRY_VERIFY(!scene.host.agentProvider()->state()[s("modals")].toArray().isEmpty());
        const auto blocked = invoke(agents, scene.host, "books.saveParty", {{s("map"), QJsonObject{{s("name"), s("Must not post")}}}});
        QCOMPARE(blocked[s("status")].toString(), s("disabled"));
        const auto read = invoke(agents, scene.host, "books.openInvoices", {{s("customerId"), scene.harbor}});
        QCOMPARE(read[s("status")].toString(), s("completed"));
        auto result = invoke(agents, scene.host, "books.dismissDialog", {{s("object_name"), s("documentEditor")}, {s("discard"), false}});
        QCOMPARE(result[s("status")].toString(), s("validation_failed"));
        QVERIFY(editor->property("opened").toBool());
        result = invoke(agents, scene.host, "books.dismissDialog", {{s("object_name"), s("documentEditor")}, {s("discard"), true}});
        QCOMPARE(result[s("status")].toString(), s("completed"));
        QTRY_VERIFY(!editor->property("opened").toBool());
    }

    void humanCreditAndRefundDialogsPostThroughTheSameServices() {
        for (const int width : {1280, 520}) {
            WindowScene scene(QSize(width, 840));
            QVERIFY2(scene.window != nullptr, qPrintable(scene.error));
            QVERIFY(QTest::qWaitForWindowExposed(scene.window));
            const auto created = scene.host.books()->saveDocument({{s("kind"), s("creditMemo")},
                {s("partyId"), scene.harbor}, {s("date"), s("2026-03-01")},
                {s("lines"), QVariantList{QVariantMap{{s("accountId"), scene.account(s("4100"))}, {s("amount"), s("40.00")}}}}});
            QVERIFY2(ok(created), qPrintable(created[s("error")].toString()));
            auto *dialog = scene.openThrough(s("booksRefundCustomerAction"), s("creditDialog"));
            QVERIFY(dialog != nullptr);
            QVERIFY(dialog->property("primaryEnabled").toBool());
            scene.object(s("creditAmount"))->setProperty("text", s("20.00"));
            QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindabooks_customer_refund_%1").arg(width));
            QVERIFY(QMetaObject::invokeMethod(dialog, "accept"));
            QTRY_VERIFY(!dialog->property("opened").toBool());
            const auto credits = scene.host.books()->openCredits(scene.harbor);
            QCOMPARE(credits.size(), 1);
            QCOMPARE(credits.first().toMap()[s("unapplied")].toLongLong(), 2000);
            dialog = scene.openThrough(s("booksApplyCustomerCreditAction"), s("creditDialog"));
            QVERIFY(dialog != nullptr);
            QVERIFY(QMetaObject::invokeMethod(dialog, "accept"));
            QTRY_VERIFY(!dialog->property("opened").toBool());
            QCOMPARE(scene.host.books()->document(scene.invoiceId)[s("balance")].toLongLong(), 118000);
            QVERIFY(scene.host.books()->file()->integrityProblems().isEmpty());
        }
    }
};
BOOKS_APP_TEST_MAIN(QindaBooksNavigationTest)
#include "tst_qindabooks_navigation.moc"
