// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// One Google account's access to Drive: an OAuth2Session configured from
// the account (resource "drive" = scope .../auth/drive) with the refresh
// token in the desktop keyring exactly as QindaMail stores it
// (docs/mail.md#secrets). Maps every outcome onto the five states the
// Drive dialog explains.
//
// AGENT-GUARD: access tokens stay in C++ (accessToken() is for DriveClient
// only); nothing here logs or returns one, and a result message is built
// from OAuth2Session's own sentences, which never hold a token.
// Threading: GUI thread only.

#include "mail_account.h"
#include "mail_secrets.h"
#include "oauth2_session.h"

#include <QHash>
#include <QObject>

#include <functional>
#include <memory>

namespace QindaOffice::Cloud {

class DriveSession : public QObject {
    Q_OBJECT
public:
    enum class State {
        Unknown,
        Ready,            // a valid Drive token is in memory
        SignInRequired,   // no saved sign-in (or it died): authorize()
        ConsentRequired,  // signed in without the Drive box ticked
        Offline,          // the token server could not be reached
        NoClient,         // no Google OAuth client configured
    };
    struct Outcome {
        State state = State::Unknown;
        QString message;
        [[nodiscard]] bool ready() const { return state == State::Ready; }
    };
    using Done = std::function<void(const Outcome &)>;

    // `backend` null = the desktop keyring (defaultSecretBackend()).
    explicit DriveSession(Mail::MailAccount account, std::shared_ptr<Mail::SecretBackend> backend = {},
                          QObject *parent = nullptr);

    [[nodiscard]] const Mail::MailAccount &account() const { return m_account; }
    [[nodiscard]] QString accountId() const { return m_account.id; }
    // "ada@gmail.com" or the account's display name, for the chooser.
    [[nodiscard]] QString label() const;
    [[nodiscard]] State state() const { return m_state; }
    [[nodiscard]] QString lastMessage() const { return m_message; }
    // Tests: endpoints, registry, browser opener, refresh token.
    [[nodiscard]] Mail::OAuth2Session *oauth() { return &m_oauth; }

    // Calls `done` exactly once (never synchronously).
    void ensureToken(Done done);
    // A refresh-token grant now (a 401 said the cached token is bad).
    void refreshToken(Done done);
    // Browser sign-in (loopback + PKCE), then a token check.
    void authorize(Done done);
    void cancelAuthorize();
    [[nodiscard]] bool authorizing() const { return m_oauth.authorizing(); }

    // C++ only. Empty unless the last outcome was Ready.
    [[nodiscard]] QString accessToken() const;

signals:
    void stateChanged();

private:
    bool configureOnce(Outcome *failure);
    void requestToken(bool force, Done done);
    void finish(const Outcome &outcome, const Done &done);
    [[nodiscard]] Outcome fromResult(const QVariantMap &result) const;

    Mail::MailAccount m_account;
    std::shared_ptr<Mail::SecretBackend> m_backend;
    std::unique_ptr<Mail::MailSecrets> m_secrets;
    Mail::OAuth2Session m_oauth;
    QHash<QString, Done> m_waiting;
    quint64 m_nextId = 1;
    State m_state = State::Unknown;
    QString m_message;
    bool m_configured = false;
};

} // namespace QindaOffice::Cloud
