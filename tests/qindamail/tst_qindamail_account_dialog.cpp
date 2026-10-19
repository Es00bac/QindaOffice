// SPDX-License-Identifier: GPL-3.0-or-later
// The account dialog's Test and save path through the real window, with real
// mouse clicks (D-113). The owner's Gmail account was set up for browser
// sign-in; they opened its settings, switched to an app password, pressed
// Test and save, and the dialog vanished: the test never stayed on screen,
// so Save was never reachable and nothing reached accounts.json or the
// keyring. tst_qindamail_carddav drives the same steps through
// invokeMethod("accept") and could not see a dialog that closed itself.

#include "mail_test_support.h"

#include "fake_imap_server.h"
#include "qindamail/src/mail_host.h"

#include "support/quick_dump.h"
#include "support/ribbon_gate.h"

#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickWindow>

using namespace QindaOffice::Apps::Mail;
using MailTest::FakeImapServer;
using QindaOffice::Test::findNamed;

namespace {

void click(QQuickWindow *window, QQuickItem *item)
{
    QTest::mouseClick(window, Qt::LeftButton, {}, item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
}

} // namespace

class TestMailAccountDialog : public QObject {
    Q_OBJECT

private slots:
    void gmailSwitchedToAppPasswordTestsAndSaves_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("1280") << 1280;
        QTest::newRow("520") << 520;
    }

    void gmailSwitchedToAppPasswordTestsAndSaves()
    {
        QFETCH(int, width);
        MailTest::Env env;
        MailService *service = env.service.get();
        FakeImapServer server("abcdefghijklmnop");
        // The owner's account: Gmail, browser sign-in, no OAuth client.
        QVariantMap gmail = service->accountStore()->draftFor(QStringLiteral("gmail"), QStringLiteral("ada@gmail.com"));
        QVariantMap incoming = gmail.value(QStringLiteral("incoming")).toMap();
        incoming.insert(QStringLiteral("host"), QStringLiteral("127.0.0.1"));
        incoming.insert(QStringLiteral("port"), server.port());
        incoming.insert(QStringLiteral("security"), QStringLiteral("none"));
        gmail.insert(QStringLiteral("incoming"), incoming);
        const QVariantMap added = service->addAccount(gmail);
        QVERIFY2(added.value(QStringLiteral("ok")).toBool(), qPrintable(added.value(QStringLiteral("error")).toString()));
        const QString id = added.value(QStringLiteral("id")).toString();
        QCOMPARE(service->accountStore()->accountById(id).value(QStringLiteral("incoming")).toMap()
                     .value(QStringLiteral("authMechanism")).toString(), QStringLiteral("xoauth2"));

        MailHost host(service);
        QQmlApplicationEngine engine;
        engine.addImportPath(QStringLiteral(QQO_QINDATK_QML_ROOT));
        QQmlComponent component(&engine, QUrl(QStringLiteral("qrc:/qt/qml/QindaOffice/Mail/App/MailWindow.qml")));
        std::unique_ptr<QObject> object(component.createWithInitialProperties({{QStringLiteral("host"), QVariant::fromValue(&host)}}));
        QVERIFY2(object != nullptr, qPrintable(component.errorString()));
        auto *window = qobject_cast<QQuickWindow *>(object.get());
        host.attachWindow(window);
        window->resize(width, 800);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        emit host.accountDialogRequested(id);
        QObject *dialog = object->findChild<QObject *>(QStringLiteral("accountDialog"));
        QVERIFY(dialog != nullptr);
        QTRY_VERIFY(dialog->property("opened").toBool());
        auto *body = dialog->property("contentItem").value<QQuickItem *>();
        auto *footer = dialog->property("footer").value<QQuickItem *>();
        QVERIFY(body != nullptr && footer != nullptr);
        QQuickItem *primary = findNamed(footer, QStringLiteral("dialogPrimary"));
        QQuickItem *appPassword = findNamed(body, QStringLiteral("accountAppPassword"));
        QQuickItem *password = findNamed(body, QStringLiteral("accountPassword"));
        QVERIFY(primary != nullptr && appPassword != nullptr && password != nullptr);
        QTest::qWait(150);

        click(window, appPassword);
        QTRY_VERIFY(appPassword->property("checked").toBool());
        QTRY_VERIFY(password->isVisible());
        password->setProperty("text", QStringLiteral("abcdefghijklmnop"));
        QTRY_COMPARE(primary->property("text").toString(), QStringLiteral("Test and save"));
        QTest::qWait(150);

        // Test and save: the dialog stays up on the test step.
        click(window, primary);
        QTRY_COMPARE(dialog->property("step").toString(), QStringLiteral("testing"));
        QTRY_VERIFY(!dialog->property("testResult").toMap().isEmpty());
        const QVariantMap tested = dialog->property("testResult").toMap();
        QVERIFY2(tested.value(QStringLiteral("state")).toString() == QLatin1String("accepted"),
                 qPrintable(tested.value(QStringLiteral("state")).toString() + QStringLiteral(": ")
                            + tested.value(QStringLiteral("error")).toString()));
        QTest::qWait(300);   // past any close transition
        QVERIFY2(dialog->property("opened").toBool(), "the dialog closed itself while the test ran");
        QVERIFY(server.commands.contains(QByteArray("AUTHENTICATE")));
        QTRY_VERIFY(primary->isEnabled());
        QCOMPARE(primary->property("text").toString(), QStringLiteral("Save"));
        QindaOffice::Test::saveGrab(window, QStringLiteral("qindamail_app_password_tested_%1").arg(width));

        // Save: the account signs in with the app password from now on.
        click(window, primary);
        QTRY_COMPARE(service->accountStore()->accountById(id).value(QStringLiteral("incoming")).toMap()
                         .value(QStringLiteral("authMechanism")).toString(), QStringLiteral("plain"));
        QTRY_VERIFY(env.secrets->contains(id + QStringLiteral("/imap")));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QSignalSpy finished(service, &MailService::operationFinished);
        QCOMPARE(MailTest::waitState(finished, service->syncAccount(id)).first, QStringLiteral("accepted"));
        QCOMPARE(service->accountById(id).value(QStringLiteral("status")).toString(), QStringLiteral("idle"));
    }
};

MAIL_TEST_MAIN(TestMailAccountDialog)

#include "tst_qindamail_account_dialog.moc"
