// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A DriveHub wired to a FakeDriveServer: one Google account with Drive on
// (accounts.json in a temp dir), a Google OAuth client in a temp registry, an
// in-memory keyring, the REST and token endpoints on 127.0.0.1 and a cache
// under the temp dir. `signedIn` decides whether the keyring already holds
// the refresh token (QindaMail signed in earlier) — false exercises the
// sign-in-required path.

#include "drive_hub.h"
#include "fake_drive_server.h"
#include "secret_backend.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>

namespace QindaOffice::Cloud::Test {

inline const QString kAccountId = QStringLiteral("g-1");

struct DriveHarness {
    explicit DriveHarness(bool signedIn = true, bool driveOn = true)
        : signedIn(signedIn)
    {
        QDir().mkpath(dir.filePath(QStringLiteral("config")));
        writeAccounts(driveOn);
        QFile registry(dir.filePath(QStringLiteral("oauth-clients.json")));
        registry.open(QIODevice::WriteOnly);
        registry.write(R"({"google":{"clientId":"1-x.apps.googleusercontent.com","clientSecret":"s"}})");
        registry.close();
        hub.setAccountsPath(accountsPath());
        hub.setCacheRoot(dir.filePath(QStringLiteral("cache")));
        hub.setSecretBackend(backend);
        hub.setEndpoints(server.apiUrl(), server.uploadUrl());
        hub.setSessionHook([this](DriveSession *session) {
            Mail::OAuthClientRegistry reg;
            reg.setUserPath(dir.filePath(QStringLiteral("oauth-clients.json")));
            reg.setSystemPath(dir.filePath(QStringLiteral("none.json")));
            session->oauth()->setRegistry(reg);
            session->oauth()->setEndpoints(server.base(QStringLiteral("/authorize")), server.tokenUrl());
            session->oauth()->setBrowserOpener([this](const QUrl &url) {
                openedAuthorizationUrl = url;
                return true;
            });
        });
        if (signedIn) {
            // What QindaMail's sign-in left in the keyring.
            backend->write(Mail::MailSecrets::keyFor(kAccountId, Mail::MailSecrets::refreshServiceFor(QStringLiteral("google"))),
                           FakeDriveServer::kRefreshToken, [](const Mail::SecretOutcome &) {});
            QCoreApplication::processEvents();
        }
        hub.reloadAccounts();
    }

    [[nodiscard]] QString accountsPath() const { return dir.filePath(QStringLiteral("config/accounts.json")); }

    void writeAccounts(bool driveOn)
    {
        const QVariantMap account{
            {QStringLiteral("id"), kAccountId},
            {QStringLiteral("kind"), QStringLiteral("gmail")},
            {QStringLiteral("displayName"), QStringLiteral("Ada")},
            {QStringLiteral("emailAddress"), QStringLiteral("ada@gmail.com")},
            {QStringLiteral("incoming"), QVariantMap{{QStringLiteral("protocol"), QStringLiteral("imap")},
                                                     {QStringLiteral("host"), QStringLiteral("imap.gmail.com")},
                                                     {QStringLiteral("authMechanism"), QStringLiteral("xoauth2")}}},
            {QStringLiteral("oauth"), QVariantMap{{QStringLiteral("provider"), QStringLiteral("google")}}},
            {QStringLiteral("google"), QVariantMap{{QStringLiteral("drive"), driveOn}}}};
        QJsonObject root{{QStringLiteral("schema"), QStringLiteral("qindaoffice.mail.accounts/1")},
                         {QStringLiteral("accounts"), QJsonArray{Mail::MailAccount::fromVariantMap(account).toJson()}}};
        QFile out(accountsPath());
        out.open(QIODevice::WriteOnly);
        out.write(QJsonDocument(root).toJson());
    }

    DriveClient *client() { return hub.client(kAccountId); }
    DriveSession *session() { return hub.session(kAccountId); }

    struct ListResult {
        DriveStatus status;
        DriveListPage page;
    };
    // Blocks (event loop) until the call reports.
    ListResult list(const DriveListQuery &query, const QString &token = {})
    {
        ListResult out;
        bool done = false;
        client()->list(query, token, [&](const DriveStatus &s, const DriveListPage &p) {
            out = {s, p};
            done = true;
        });
        waitFor(done);
        return out;
    }
    DriveStatus download(const QString &id, const QString &dest)
    {
        DriveStatus out;
        bool done = false;
        client()->download(id, dest, [&](const DriveStatus &s) { out = s; done = true; });
        waitFor(done);
        return out;
    }
    struct FileResult {
        DriveStatus status;
        DriveFile file;
    };
    FileResult get(const QString &id)
    {
        FileResult out;
        bool done = false;
        client()->get(id, [&](const DriveStatus &s, const DriveFile &f) { out = {s, f}; done = true; });
        waitFor(done);
        return out;
    }
    FileResult upload(const UploadSpec &spec)
    {
        FileResult out;
        bool done = false;
        client()->upload(spec, [&](const DriveStatus &s, const DriveFile &f) { out = {s, f}; done = true; });
        waitFor(done);
        return out;
    }

    static void waitFor(const bool &flag, int timeoutMs = 15000)
    {
        QElapsedTimer timer;
        timer.start();
        while (!flag && timer.elapsed() < timeoutMs) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }

    QTemporaryDir dir;
    FakeDriveServer server;
    std::shared_ptr<Mail::InMemorySecretBackend> backend = std::make_shared<Mail::InMemorySecretBackend>();
    DriveHub hub;
    QUrl openedAuthorizationUrl;
    bool signedIn;
};

} // namespace QindaOffice::Cloud::Test
