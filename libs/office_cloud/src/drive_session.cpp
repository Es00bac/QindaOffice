// SPDX-License-Identifier: GPL-3.0-or-later
#include "drive_session.h"

#include <QTimer>

namespace QindaOffice::Cloud {

namespace {
const QString kDriveResource = QStringLiteral("drive");
}

DriveSession::DriveSession(Mail::MailAccount account, std::shared_ptr<Mail::SecretBackend> backend, QObject *parent)
    : QObject(parent)
    , m_account(std::move(account))
    , m_backend(std::move(backend))
    , m_secrets(m_backend ? std::make_unique<Mail::MailSecrets>(m_backend) : std::make_unique<Mail::MailSecrets>())
    , m_oauth()
{
    m_oauth.setSecrets(m_secrets.get());
    connect(&m_oauth, &Mail::OAuth2Session::tokenFinished, this,
            [this](const QString &requestId, const QVariantMap &result) {
                const auto it = m_waiting.find(requestId);
                if (it == m_waiting.end()) return;
                const Done done = it.value();
                m_waiting.erase(it);
                finish(fromResult(result), done);
            });
    connect(&m_oauth, &Mail::OAuth2Session::authorizeFinished, this,
            [this](const QString &requestId, const QVariantMap &result) {
                const auto it = m_waiting.find(requestId);
                if (it == m_waiting.end()) return;
                const Done done = it.value();
                m_waiting.erase(it);
                if (!result.value(QStringLiteral("ok")).toBool()) {
                    const bool cancelled = result.value(QStringLiteral("cancelled")).toBool();
                    finish({State::SignInRequired,
                            cancelled ? QStringLiteral("Sign-in was cancelled.")
                                      : result.value(QStringLiteral("error")).toString()},
                           done);
                    return;
                }
                requestToken(false, done);   // checks the Drive scope was granted
            });
}

QString DriveSession::label() const
{
    return m_account.emailAddress.isEmpty() ? m_account.displayName : m_account.emailAddress;
}

bool DriveSession::configureOnce(Outcome *failure)
{
    if (m_configured) return true;
    const QVariantMap configured = m_oauth.configure(m_account.toVariantMap());
    if (!configured.value(QStringLiteral("ok")).toBool()) {
        *failure = {State::NoClient, configured.value(QStringLiteral("error")).toString()};
        return false;
    }
    m_configured = true;
    return true;
}

DriveSession::Outcome DriveSession::fromResult(const QVariantMap &result) const
{
    const QString error = result.value(QStringLiteral("error")).toString();
    if (result.value(QStringLiteral("ok")).toBool()) return {State::Ready, {}};
    if (result.value(QStringLiteral("consentRequired")).toBool()) {
        return {State::ConsentRequired,
                error.isEmpty() ? QStringLiteral("Google sign-in did not allow Google Drive. Sign in again and leave "
                                                 "Google Drive ticked on Google's page.")
                                : error};
    }
    if (result.value(QStringLiteral("state")).toString() == QLatin1String("offline")
        || result.value(QStringLiteral("retryable")).toBool()) {
        return {State::Offline, error.isEmpty() ? QStringLiteral("Google could not be reached.") : error};
    }
    return {State::SignInRequired, error.isEmpty() ? QStringLiteral("Sign in to Google to use Drive.") : error};
}

void DriveSession::finish(const Outcome &outcome, const Done &done)
{
    const bool changed = outcome.state != m_state;
    m_state = outcome.state;
    m_message = outcome.message;
    if (changed) emit stateChanged();
    if (done) done(outcome);
}

void DriveSession::requestToken(bool force, Done done)
{
    Outcome failure;
    if (!configureOnce(&failure)) {
        QTimer::singleShot(0, this, [this, failure, done] { finish(failure, done); });
        return;
    }
    const QString id = QStringLiteral("drive-%1").arg(m_nextId++);
    m_waiting.insert(id, std::move(done));
    if (force) m_oauth.refresh(id, kDriveResource);
    else m_oauth.ensureToken(id, kDriveResource);
}

void DriveSession::ensureToken(Done done) { requestToken(false, std::move(done)); }

void DriveSession::refreshToken(Done done) { requestToken(true, std::move(done)); }

void DriveSession::authorize(Done done)
{
    Outcome failure;
    if (!configureOnce(&failure)) {
        QTimer::singleShot(0, this, [this, failure, done] { finish(failure, done); });
        return;
    }
    const QString id = QStringLiteral("drive-auth-%1").arg(m_nextId++);
    m_waiting.insert(id, std::move(done));
    m_oauth.authorize(id);
}

void DriveSession::cancelAuthorize() { m_oauth.cancel(); }

QString DriveSession::accessToken() const
{
    return m_state == State::Ready ? m_oauth.accessToken(kDriveResource) : QString();
}

} // namespace QindaOffice::Cloud
