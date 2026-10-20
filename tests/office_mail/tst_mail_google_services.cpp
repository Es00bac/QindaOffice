// SPDX-License-Identifier: GPL-3.0-or-later
// D-114: Google Tasks and Drive on a Google sign-in — the account fields,
// their scopes, a consent the user narrowed on Google's page, and the
// client file Google Cloud Console downloads.
#include "mail_account.h"
#include "oauth_client_registry.h"
#include "oauth_harness.h"

#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

using namespace QindaOffice::Mail;
using namespace QindaOffice::Mail::Test;

namespace {

const QString kDrive = QStringLiteral("https://www.googleapis.com/auth/drive");
const QString kTasks = QStringLiteral("https://www.googleapis.com/auth/tasks");

QVariantMap gmail(bool tasks, bool drive, const QString &mechanism = QStringLiteral("xoauth2"))
{
    return {{QStringLiteral("id"), QStringLiteral("g-1")},
            {QStringLiteral("kind"), QStringLiteral("gmail")},
            {QStringLiteral("emailAddress"), QStringLiteral("ada@gmail.com")},
            {QStringLiteral("incoming"), QVariantMap{{QStringLiteral("protocol"), QStringLiteral("imap")},
                                                     {QStringLiteral("host"), QStringLiteral("imap.gmail.com")},
                                                     {QStringLiteral("authMechanism"), mechanism}}},
            {QStringLiteral("oauth"), QVariantMap{{QStringLiteral("provider"), QStringLiteral("google")}}},
            {QStringLiteral("google"), QVariantMap{{QStringLiteral("tasks"), tasks}, {QStringLiteral("drive"), drive}}}};
}

bool writeFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

} // namespace

class TestMailGoogleServices : public QObject {
    Q_OBJECT
private slots:
    void accountFieldsRoundTrip()
    {
        MailAccount account = MailAccount::fromVariantMap(gmail(true, false));
        QVERIFY(account.hasGoogleTasks());
        QVERIFY(!account.hasGoogleDrive());
        QCOMPARE(MailAccount::fromJson(account.toJson()).google.tasks, true);
        // Older files without the block round-trip without gaining one.
        QVariantMap plain = gmail(false, false);
        plain.remove(QStringLiteral("google"));
        QVERIFY(!MailAccount::fromVariantMap(plain).toJson().contains(QStringLiteral("google")));
        // An app-password Gmail account signs in to nothing else (D-112).
        QVERIFY(!MailAccount::fromVariantMap(gmail(true, true, QStringLiteral("plain"))).hasGoogleDrive());
        // Tasks and Drive need Google sign-in.
        QVariantMap imap = gmail(true, true);
        imap.insert(QStringLiteral("kind"), QStringLiteral("imap"));
        imap.insert(QStringLiteral("oauth"), QVariantMap{});
        QVERIFY(MailAccount::fromVariantMap(imap).validate().join(QLatin1Char('\n')).contains(QStringLiteral("google:")));
    }

    void tasksAndDriveJoinTheOneConsent()
    {
        QTemporaryDir dir;
        OAuthClientRegistry registry;
        registry.setUserPath(dir.filePath(QStringLiteral("oauth-clients.json")));
        registry.setSystemPath(dir.filePath(QStringLiteral("none.json")));
        QVERIFY(writeFile(registry.userPath(), R"({"google":{"clientId":"1-x.apps.googleusercontent.com","clientSecret":"s"}})"));
        OAuth2Session session;
        session.setRegistry(registry);
        QVERIFY(session.configure(gmail(true, true)).value(QStringLiteral("ok")).toBool());
        QCOMPARE(session.resources(), (QStringList{QStringLiteral("mail"), QStringLiteral("tasks"), QStringLiteral("drive")}));
        QVERIFY(session.configure(gmail(false, false)).value(QStringLiteral("ok")).toBool());
        QCOMPARE(session.resources(), QStringList{QStringLiteral("mail")});

        Harness h(QStringLiteral("google"));
        h.session.setResources({QStringLiteral("mail"), QStringLiteral("calendar"), QStringLiteral("tasks"),
                                QStringLiteral("drive")});
        QVERIFY(h.signIn().value(QStringLiteral("ok")).toBool());
        const QString scope = h.openedParam(QStringLiteral("scope"));
        QVERIFY(scope.contains(kTasks));
        QVERIFY(scope.contains(kDrive));
        QCOMPARE(h.session.accessToken(QStringLiteral("drive")), kMailToken);   // one Google token
    }

    void untickedDriveIsAConsentGap()
    {
        // Google's consent page lets the user untick any box: the token then
        // lacks that scope. Mail and calendar go on; Drive asks for consent.
        Harness h(QStringLiteral("google"));
        h.session.setResources({QStringLiteral("mail"), QStringLiteral("calendar"), QStringLiteral("drive")});
        h.session.setRefreshToken(kRefreshToken);
        h.refreshAnswer = [](const FakeRequest &) {
            return json({{QStringLiteral("access_token"), kMailToken}, {QStringLiteral("token_type"), QStringLiteral("Bearer")},
                         {QStringLiteral("expires_in"), 3600},
                         {QStringLiteral("scope"), QStringLiteral("https://www.googleapis.com/auth/calendar https://mail.google.com/")}});
        };
        QVariantMap result = h.token(QStringLiteral("d"), QStringLiteral("drive"));
        QVERIFY(!result.value(QStringLiteral("ok")).toBool());
        QVERIFY(result.value(QStringLiteral("consentRequired")).toBool());
        QVERIFY(!result.value(QStringLiteral("reauthorizeRequired")).toBool());
        QVERIFY(result.value(QStringLiteral("error")).toString().contains(QStringLiteral("Google Drive")));
        QVERIFY(h.session.lastError().isEmpty());
        QVERIFY(h.session.hasRefreshToken());
        // The same token serves mail and calendar, cached.
        result = h.token(QStringLiteral("c"), QStringLiteral("calendar"));
        QVERIFY2(result.value(QStringLiteral("ok")).toBool(), qPrintable(result.value(QStringLiteral("error")).toString()));
        QVERIFY(result.value(QStringLiteral("cached")).toBool());
        // A cached token with the gap still answers the gap, without a grant.
        const qsizetype grants = h.tokenRequests().size();
        result = h.token(QStringLiteral("d2"), QStringLiteral("drive"));
        QVERIFY(result.value(QStringLiteral("consentRequired")).toBool());
        QCOMPARE(h.tokenRequests().size(), grants);
    }

    void untickedCalendarLeavesDriveWorking()
    {
        // Each Google resource checks only its own scope.
        Harness h(QStringLiteral("google"));
        h.session.setResources({QStringLiteral("mail"), QStringLiteral("calendar"), QStringLiteral("drive")});
        h.session.setRefreshToken(kRefreshToken);
        h.refreshAnswer = [](const FakeRequest &) {
            return json({{QStringLiteral("access_token"), kMailToken}, {QStringLiteral("token_type"), QStringLiteral("Bearer")},
                         {QStringLiteral("expires_in"), 3600},
                         {QStringLiteral("scope"), QStringLiteral("https://mail.google.com/ https://www.googleapis.com/auth/drive")}});
        };
        QVariantMap result = h.token(QStringLiteral("d"), QStringLiteral("drive"));
        QVERIFY2(result.value(QStringLiteral("ok")).toBool(), qPrintable(result.value(QStringLiteral("error")).toString()));
        QVERIFY(h.token(QStringLiteral("m"), QStringLiteral("mail")).value(QStringLiteral("ok")).toBool());
        result = h.token(QStringLiteral("c"), QStringLiteral("calendar"));
        QVERIFY(result.value(QStringLiteral("consentRequired")).toBool());
        QVERIFY(result.value(QStringLiteral("error")).toString().contains(QStringLiteral("Google Calendar")));
    }

    void importsGoogleClientFile()
    {
        QTemporaryDir dir;
        OAuthClientRegistry registry;
        registry.setUserPath(dir.filePath(QStringLiteral("mail/oauth-clients.json")));
        registry.setSystemPath(dir.filePath(QStringLiteral("none.json")));
        const QString download = dir.filePath(QStringLiteral("client_secret_1.json"));

        QVERIFY(writeFile(download, R"({"web":{"client_id":"1-w.apps.googleusercontent.com","client_secret":"w"}})"));
        OAuthClientRegistry::Resolution r = registry.importGoogleClientFile(download);
        QVERIFY(!r.ok);
        QVERIFY(r.error.contains(QStringLiteral("Desktop app")));
        QVERIFY(!QFile::exists(registry.userPath()));

        QVERIFY(writeFile(download, R"({"installed":{"client_id":"1-x.example.com","client_secret":"GOCSPX-s"}})"));
        r = registry.importGoogleClientFile(download);
        QVERIFY(!r.ok);
        QVERIFY(!r.error.contains(QStringLiteral("GOCSPX-s")));

        // A Microsoft entry already there is kept.
        QDir().mkpath(dir.filePath(QStringLiteral("mail")));
        QVERIFY(writeFile(registry.userPath(), R"({"microsoft":{"clientId":"m-1"},"note":"mine"})"));
        QVERIFY(writeFile(download, QByteArray("{\"installed\":{\"client_id\":\"1-x.apps.googleusercontent.com\",\"project_id\":\"p\","
                       "\"client_secret\":\"GOCSPX-s\",\"redirect_uris\":[\"http://localhost\"]}}")));
        r = registry.importGoogleClientFile(download);
        QVERIFY2(r.ok, qPrintable(r.error));
        QCOMPARE(r.client.source, QStringLiteral("user"));
        const OAuthClientRegistry::Resolution google = registry.resolve(QStringLiteral("google"));
        QVERIFY(google.ok);
        QCOMPARE(google.client.clientId, QStringLiteral("1-x.apps.googleusercontent.com"));
        QCOMPARE(google.client.clientSecret, QStringLiteral("GOCSPX-s"));
        QCOMPARE(registry.resolve(QStringLiteral("microsoft")).client.clientId, QStringLiteral("m-1"));
        QFile written(registry.userPath());
        QVERIFY(written.open(QIODevice::ReadOnly));
        QCOMPARE(QJsonDocument::fromJson(written.readAll()).object().value(QStringLiteral("note")).toString(),
                 QStringLiteral("mine"));
        QCOMPARE(written.permissions() & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());

        // An unreadable user file is an error, never replaced.
        QVERIFY(writeFile(registry.userPath(), "{not json"));
        QVERIFY(!registry.importGoogleClientFile(download).ok);
    }
};

QTEST_GUILESS_MAIN(TestMailGoogleServices)
#include "tst_mail_google_services.moc"
