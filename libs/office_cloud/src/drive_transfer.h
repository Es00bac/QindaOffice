// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// One HTTP exchange for the Drive client, with the limits office_mail's
// BoundedHttp has (https only, loopback http for tests/bridges, redirects
// re-checked against the same rule) but built for FILES: the response can
// stream straight into a file (never held in memory), the size cap counts
// the bytes actually received, and the deadline is an IDLE timeout that
// restarts on every byte moved in either direction — a 900 MB download on a
// slow link is fine, a stalled one is not.
//
// AGENT-GUARD: the Authorization header lives only in `TransferRequest::
// headers`; it is dropped when a redirect leaves the original host, and no
// result, message or log line carries a header, a URL query or a body.
// Threading: GUI thread, QNetworkAccessManager's own.

#include <QByteArray>
#include <QFile>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QUrl>

#include <memory>
#include <utility>

class QFile;
class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

namespace QindaOffice::Cloud {

struct TransferRequest {
    QByteArray verb = "GET";
    QUrl url;
    QList<std::pair<QByteArray, QByteArray>> headers;
    QByteArray body;
    // 2xx response bodies stream into this file (via "<file>.part", renamed on
    // success); empty = keep them in memory. Error bodies are always memory.
    QString sinkFile;
    qint64 maxBytes = 4 * 1024 * 1024;
    int idleTimeoutMs = 30000;
    bool followRedirects = false;   // GET only, at most 5
};

inline void addHeader(TransferRequest &request, const QByteArray &name, const QByteArray &value)
{
    request.headers.push_back({name, value});
}

struct TransferResult {
    enum class Kind { Ok, HttpError, Network, Timeout, TooLarge, Refused, DiskError, Aborted };
    Kind kind = Kind::Network;
    int status = 0;
    QByteArray body;                         // memory sink, or an error body (capped at 256 KiB)
    QHash<QByteArray, QByteArray> headers;   // lower-case names
    QString error;                           // never a URL query, header or body
    qint64 bytes = 0;                        // response bytes received
};

class DriveTransfer : public QObject {
    Q_OBJECT
public:
    // Starts at once; `finished` fires exactly once, never synchronously, and
    // the object deletes itself afterwards. Parent it to whoever should
    // cancel it by dying.
    static DriveTransfer *run(QNetworkAccessManager *manager, TransferRequest request, QObject *parent);

    // finished() then reports Kind::Aborted.
    void abort();
    [[nodiscard]] bool isFinished() const { return m_done; }

signals:
    void progress(qint64 done, qint64 total);   // response bytes, or request bytes while uploading
    void finished(const QindaOffice::Cloud::TransferResult &result);

private:
    DriveTransfer(QNetworkAccessManager *manager, TransferRequest request, QObject *parent);
    void begin(const QUrl &url, bool withAuthorization);
    void onReadyRead();
    void onFinished();
    void force(TransferResult::Kind kind, const QString &error);
    void conclude(TransferResult result);
    void touch();
    void dropPartFile();

    QNetworkAccessManager *m_manager;
    TransferRequest m_request;
    QPointer<QNetworkReply> m_reply;
    QTimer *m_idle;
    std::unique_ptr<QFile> m_file;
    TransferResult m_result;
    QString m_forcedError;
    TransferResult::Kind m_forced = TransferResult::Kind::Ok;
    bool m_forcedSet = false;
    bool m_decided = false;
    bool m_toFile = false;
    bool m_done = false;
    int m_redirects = 0;
    QString m_originHost;
};

} // namespace QindaOffice::Cloud

Q_DECLARE_METATYPE(QindaOffice::Cloud::TransferResult)
