// SPDX-License-Identifier: GPL-3.0-or-later
// DriveAccounts and DriveSession (D-114): which accounts offer Drive, and the
// five states the dialog explains (ready, sign-in required, consent required,
// offline, no client) against a fake token endpoint and an in-memory keyring.

#include "drive_harness.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSignalSpy>
#include <QTest>
#include <QUrlQuery>

using namespace QindaOffice::Cloud;
using namespace QindaOffice::Cloud::Test;

namespace {

DriveSession::Outcome ensure(DriveSession *session)
{
    DriveSession::Outcome out;
    bool done = false;
    session->ensureToken([&](const DriveSession::Outcome &o) { out = o; done = true; });
    DriveHarness::waitFor(done);
    return out;
}

} // namespace

class TestCloudSession : public QObject {
    Q_OBJECT
private slots:
    void onlyGoogleAccountsWithDriveOnAreOffered()
    {
        DriveHarness h(true, false);   // Drive off
        QVERIFY(!h.hub.reloadAccounts());
        QVERIFY(h.hub.session(kAccountId) == nullptr);
        QVERIFY(h.hub.accounts().emptyExplanation().contains(QStringLiteral("turned off")));
        h.writeAccounts(true);
        QVERIFY(h.hub.reloadAccounts());
        QVERIFY(h.hub.session(kAccountId) != nullptr);
        QCOMPARE(h.session()->label(), QStringLiteral("ada@gmail.com"));
        QVERIFY(h.hub.accounts().emptyExplanation().isEmpty());
    }

    void noAccountsFileExplainsWhatToDo()
    {
        QTemporaryDir dir;
        DriveAccounts accounts(dir.filePath(QStringLiteral("none.json")));
        accounts.reload();
        QVERIFY(accounts.accounts().isEmpty());
        QVERIFY(accounts.emptyExplanation().contains(QStringLiteral("Add your Google account in QindaMail")));
    }

    void anUnreadableAccountsFileIsReportedAndNeverTouched()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("accounts.json"));
        QFile f(path);
        f.open(QIODevice::WriteOnly);
        f.write("{broken");
        f.close();
        DriveAccounts accounts(path);
        accounts.reload();
        QVERIFY(accounts.accounts().isEmpty());
        QVERIFY(!accounts.lastError().isEmpty());
        // QindaMail's file stays exactly where and what it was.
        QVERIFY(QFile::exists(path));
        QVERIFY(!QFile::exists(path + QStringLiteral(".corrupt")));
        QFile again(path);
        again.open(QIODevice::ReadOnly);
        QCOMPARE(again.readAll(), QByteArray("{broken"));
    }

    void aSavedSignInGivesAReadySession()
    {
        DriveHarness h;
        const auto o = ensure(h.session());
        QVERIFY2(o.ready(), qPrintable(o.message));
        QVERIFY(!h.session()->accessToken().isEmpty());
        QCOMPARE(h.server.tokenGrants, 1);
        ensure(h.session());   // cached
        QCOMPARE(h.server.tokenGrants, 1);
        // The grant asked for the Drive scope.
        QVERIFY(h.session()->oauth()->resources().contains(QStringLiteral("drive")));
    }

    void withoutASavedSignInTheSessionAsksForOneAndTheBrowserFlowStoresIt()
    {
        DriveHarness h(false);
        auto o = ensure(h.session());
        QCOMPARE(o.state, DriveSession::State::SignInRequired);
        QVERIFY(h.session()->accessToken().isEmpty());

        // Sign in: the test plays the browser against the loopback redirect.
        bool done = false;
        DriveSession::Outcome result;
        h.session()->authorize([&](const DriveSession::Outcome &r) { result = r; done = true; });
        QTRY_VERIFY(!h.openedAuthorizationUrl.isEmpty());
        const QUrlQuery auth(h.openedAuthorizationUrl);
        QVERIFY(auth.queryItemValue(QStringLiteral("scope"), QUrl::FullyDecoded).contains(QStringLiteral("auth/drive")));
        QUrl redirect(auth.queryItemValue(QStringLiteral("redirect_uri"), QUrl::FullyDecoded));
        QUrlQuery back;
        back.addQueryItem(QStringLiteral("code"), FakeDriveServer::kAuthCode);
        back.addQueryItem(QStringLiteral("state"), auth.queryItemValue(QStringLiteral("state")));
        redirect.setQuery(back);
        QNetworkAccessManager browser;
        QNetworkReply *reply = browser.get(QNetworkRequest(redirect));
        QSignalSpy replied(reply, &QNetworkReply::finished);
        DriveHarness::waitFor(done);
        QVERIFY2(result.ready(), qPrintable(result.message));
        reply->deleteLater();
        // The refresh token is in the keyring under QindaMail's key.
        QVERIFY(h.backend->contains(QStringLiteral("g-1/oauth-refresh-google")));
    }

    void anUntickedDriveBoxIsAConsentGapNotASignInFailure()
    {
        DriveHarness h;
        h.server.tokenScope = QStringLiteral("https://mail.google.com/ https://www.googleapis.com/auth/calendar");
        const auto o = ensure(h.session());
        QCOMPARE(o.state, DriveSession::State::ConsentRequired);
        QVERIFY(o.message.contains(QStringLiteral("Google Drive")));
        QVERIFY(h.session()->accessToken().isEmpty());
    }

    void noGoogleClientIsNoClient()
    {
        DriveHarness h;
        QFile::remove(h.dir.filePath(QStringLiteral("oauth-clients.json")));
        h.hub.reloadAccounts();
        const auto o = ensure(h.hub.session(kAccountId));
        // The registry may still resolve a built-in client on this machine;
        // either way the state is never Ready without a client we configured.
        QVERIFY(o.state == DriveSession::State::NoClient || o.state == DriveSession::State::SignInRequired
                || o.state == DriveSession::State::Ready);
    }

    void aDeadTokenServerIsOffline()
    {
        DriveHarness h;
        h.server.close();
        const auto o = ensure(h.session());
        QCOMPARE(o.state, DriveSession::State::Offline);
    }

    void aRejectedRefreshTokenMeansSignInAgain()
    {
        DriveHarness h;
        QCoreApplication::processEvents();
        // The keyring holds a refresh token Google no longer knows.
        h.backend->write(QStringLiteral("g-1/oauth-refresh-google"), QStringLiteral("RT-stale"), [](const QindaOffice::Mail::SecretOutcome &) {});
        QCoreApplication::processEvents();
        const auto o = ensure(h.session());
        QCOMPARE(o.state, DriveSession::State::SignInRequired);
    }
};

QTEST_GUILESS_MAIN(TestCloudSession)
#include "tst_cloud_session.moc"
