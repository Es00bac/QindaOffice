// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Everything one Office window needs to talk to Drive, built lazily: the
// accounts file (re-read on demand), one DriveSession + DriveClient per
// account over a shared QNetworkAccessManager, and the DriveCache. Nothing
// is created, read or contacted until the first Drive command runs, so an
// Office app with no Google account costs nothing (rule 9).
//
// Tests inject the accounts path, the cache root, the keyring backend, the
// REST endpoints and a hook that points each session's OAuth endpoints at a
// loopback server.

#include "drive_accounts.h"
#include "drive_cache.h"
#include "drive_client.h"
#include "drive_session.h"

#include <QHash>
#include <QObject>
#include <QUrl>

#include <functional>
#include <memory>

class QNetworkAccessManager;

namespace QindaOffice::Cloud {

class DriveHub : public QObject {
    Q_OBJECT
public:
    explicit DriveHub(QObject *parent = nullptr);

    // --- injection (tests) -----------------------------------------------
    void setAccountsPath(const QString &path);
    void setCacheRoot(const QString &root);
    void setSecretBackend(std::shared_ptr<Mail::SecretBackend> backend) { m_backend = std::move(backend); }
    void setEndpoints(const QUrl &api, const QUrl &upload);
    // Runs on every new session before its first use.
    void setSessionHook(std::function<void(DriveSession *)> hook) { m_hook = std::move(hook); }

    // --- use ---------------------------------------------------------------
    // Re-reads accounts.json; true when at least one account has Drive on.
    bool reloadAccounts();
    [[nodiscard]] const DriveAccounts &accounts() const { return m_accounts; }
    // Null when the account is unknown or has Drive off.
    [[nodiscard]] DriveSession *session(const QString &accountId);
    [[nodiscard]] DriveClient *client(const QString &accountId);
    [[nodiscard]] const DriveCache &cache() const { return m_cache; }
    [[nodiscard]] QNetworkAccessManager *network() const { return m_network; }

private:
    struct Slot {
        QByteArray fingerprint;
        DriveSession *session = nullptr;
        DriveClient *client = nullptr;
    };
    Slot *slotFor(const QString &accountId);

    DriveAccounts m_accounts;
    DriveCache m_cache;
    QNetworkAccessManager *m_network;
    std::shared_ptr<Mail::SecretBackend> m_backend;
    QHash<QString, Slot> m_slots;
    QUrl m_api;
    QUrl m_upload;
    bool m_loaded = false;
    std::function<void(DriveSession *)> m_hook;
};

} // namespace QindaOffice::Cloud
