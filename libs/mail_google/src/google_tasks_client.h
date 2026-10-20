// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// One Google Tasks REST dialogue on a worker thread: JSON requests over
// HttpTransport with Google's error vocabulary folded into the transport's
// Failure classes.
//
// AGENT-CONTRACT (account_runtime.h AGENT-CONTRACT, docs/mail.md):
//   401                              -> authRejected (the host refreshes the token, retries once)
//   403 insufficientPermissions /
//       ACCESS_TOKEN_SCOPE_INSUFFICIENT -> consentRequired, Rejected, NOT authRejected: the
//                                       token works but the user did not allow Google Tasks
//   403 rate/quota reasons, 429, 5xx -> Offline (retryable)
//   403 otherwise (API disabled, ...) -> Rejected with Google's message, not authRejected
// Everything below 500 that is not one of these comes back to the caller as
// a status (404/410 gone, 412 precondition failed, 400 ...).
// AGENT-GUARD: the bearer token lives in the transport only; every error text
// is redacted by HttpTransport::fail().

#include "http_transport.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QUrlQuery>

namespace QindaOffice::Mail::GoogleTasks {

struct Config {
    QUrl baseUrl;                   // https://tasks.googleapis.com/tasks/v1
    QString secret;                 // OAuth access token
    int timeoutMs = 15000;
    bool allowInsecureAuth = false;
};

struct Reply {
    int status = 0;
    QJsonObject json;
    QString message;                // Google's error.message, when it sent one
};

class Client {
public:
    explicit Client(const Config &config);

    // False when the dialogue failed as a whole (see transport()); otherwise
    // `reply` holds the status and the parsed JSON object (empty for 204).
    bool call(const QByteArray &method, const QString &path, const QUrlQuery &query, const QJsonObject *body,
              const QByteArray &ifMatch, Reply *reply);
    // GET with the pageToken loop: every page's `items` appended to `items`.
    bool getAll(const QString &path, QUrlQuery query, QJsonArray *items);

    HttpTransport &transport() { return m_transport; }
    [[nodiscard]] bool consentRequired() const { return m_consent; }
    [[nodiscard]] static QString encode(const QString &id);

private:
    HttpTransport m_transport;
    QUrl m_base;
    bool m_consent = false;
};

} // namespace QindaOffice::Mail::GoogleTasks
