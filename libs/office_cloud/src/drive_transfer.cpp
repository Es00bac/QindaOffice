// SPDX-License-Identifier: GPL-3.0-or-later
#include "drive_transfer.h"

#include "net_policy.h"

#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>

namespace QindaOffice::Cloud {

namespace {
constexpr qint64 kErrorBodyCap = 256 * 1024;
}

DriveTransfer *DriveTransfer::run(QNetworkAccessManager *manager, TransferRequest request, QObject *parent)
{
    auto *transfer = new DriveTransfer(manager, std::move(request), parent);
    return transfer;
}

DriveTransfer::DriveTransfer(QNetworkAccessManager *manager, TransferRequest request, QObject *parent)
    : QObject(parent)
    , m_manager(manager)
    , m_request(std::move(request))
    , m_idle(new QTimer(this))
{
    qRegisterMetaType<QindaOffice::Cloud::TransferResult>();
    m_idle->setSingleShot(true);
    connect(m_idle, &QTimer::timeout, this, [this] {
        force(TransferResult::Kind::Timeout,
              QStringLiteral("No data moved for %1 s.").arg(m_request.idleTimeoutMs / 1000.0));
    });
    m_originHost = m_request.url.host();
    QString why;
    if (!Mail::isSecureOrLoopbackUrl(m_request.url, &why)) {
        QTimer::singleShot(0, this, [this, why] { force(TransferResult::Kind::Refused, why); });
        return;
    }
    // Deferred so the caller can connect before anything can finish.
    QTimer::singleShot(0, this, [this] {
        if (!m_done) begin(m_request.url, true);
    });
}

void DriveTransfer::begin(const QUrl &url, bool withAuthorization)
{
    QNetworkRequest request(url);
    for (const auto &header : std::as_const(m_request.headers)) {
        if (!withAuthorization && header.first.compare("Authorization", Qt::CaseInsensitive) == 0) continue;
        request.setRawHeader(header.first, header.second);
    }
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    request.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    m_decided = false;
    m_reply = m_manager->sendCustomRequest(request, m_request.verb, m_request.body);
    connect(m_reply, &QIODevice::readyRead, this, &DriveTransfer::onReadyRead);
    connect(m_reply, &QNetworkReply::finished, this, &DriveTransfer::onFinished);
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this](qint64 done, qint64 total) {
        touch();
        emit progress(done, total);
    });
    connect(m_reply, &QNetworkReply::uploadProgress, this, [this](qint64 done, qint64 total) {
        touch();
        if (!m_decided) emit progress(done, total);
    });
    connect(m_reply, &QNetworkReply::metaDataChanged, this, [this] {
        if (!m_reply || m_forcedSet) return;
        const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const qint64 length = m_reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
        if (status >= 200 && status < 300 && length > m_request.maxBytes) {
            force(TransferResult::Kind::TooLarge, QStringLiteral("The file is larger than the %1 MiB limit.")
                                                      .arg(m_request.maxBytes / (1024 * 1024)));
        }
    });
    touch();
}

void DriveTransfer::touch()
{
    if (!m_done) m_idle->start(m_request.idleTimeoutMs);
}

void DriveTransfer::onReadyRead()
{
    if (!m_reply || m_forcedSet) return;
    touch();
    if (!m_decided) {
        m_decided = true;
        const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        m_toFile = !m_request.sinkFile.isEmpty() && status >= 200 && status < 300;
        if (m_toFile) {
            m_file = std::make_unique<QFile>(m_request.sinkFile + QStringLiteral(".part"));
            if (!m_file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                force(TransferResult::Kind::DiskError,
                      QStringLiteral("Cannot write %1: %2").arg(m_request.sinkFile, m_file->errorString()));
                return;
            }
        }
    }
    const QByteArray chunk = m_reply->readAll();
    const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const bool success = status >= 200 && status < 300;
    if (m_toFile) {
        m_result.bytes += chunk.size();
        if (m_result.bytes > m_request.maxBytes) {
            force(TransferResult::Kind::TooLarge, QStringLiteral("The file is larger than the %1 MiB limit.")
                                                      .arg(m_request.maxBytes / (1024 * 1024)));
            return;
        }
        if (m_file->write(chunk) != chunk.size()) {
            force(TransferResult::Kind::DiskError, QStringLiteral("Cannot write %1: %2")
                                                       .arg(m_request.sinkFile, m_file->errorString()));
        }
        return;
    }
    const qint64 cap = success ? m_request.maxBytes : kErrorBodyCap;
    m_result.bytes += chunk.size();
    if (m_result.body.size() + chunk.size() > cap) {
        if (success) {
            force(TransferResult::Kind::TooLarge, QStringLiteral("The response is larger than %1 bytes.").arg(cap));
        }   // an oversized error body is simply truncated
        return;
    }
    m_result.body += chunk;
}

void DriveTransfer::onFinished()
{
    if (m_done || !m_reply) return;
    QNetworkReply *reply = m_reply;
    if (!m_forcedSet) onReadyRead();   // anything still buffered
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    // Manual redirects, GET only: re-check the target, drop the credential
    // when the host changes.
    if (!m_forcedSet && m_request.followRedirects && m_request.verb == "GET" && status >= 300 && status < 400
        && reply->hasRawHeader("Location")) {
        const QUrl target = reply->url().resolved(QUrl(QString::fromUtf8(reply->rawHeader("Location"))));
        QString why;
        if (++m_redirects > 5) {
            reply->deleteLater();
            m_reply.clear();
            return force(TransferResult::Kind::Refused, QStringLiteral("Too many redirects."));
        }
        if (!Mail::isSecureOrLoopbackUrl(target, &why)) {
            reply->deleteLater();
            m_reply.clear();
            return force(TransferResult::Kind::Refused, QStringLiteral("Redirect refused: ") + why);
        }
        m_result = TransferResult();
        reply->deleteLater();
        m_reply.clear();
        begin(target, target.host() == m_originHost);
        return;
    }

    TransferResult result = m_result;
    result.status = status;
    for (const QByteArray &name : {QByteArray("location"), QByteArray("range"), QByteArray("content-type")}) {
        if (reply->hasRawHeader(name)) result.headers.insert(name, reply->rawHeader(name));
    }
    if (m_forcedSet) {
        result.kind = m_forced;
        result.error = m_forcedError;
    } else if (status >= 200 && status < 300) {
        result.kind = TransferResult::Kind::Ok;
        if (m_file) {
            m_file->close();
            QFile::remove(m_request.sinkFile);
            if (!m_file->rename(m_request.sinkFile)) {
                result.kind = TransferResult::Kind::DiskError;
                result.error = QStringLiteral("Cannot write %1: %2").arg(m_request.sinkFile, m_file->errorString());
            }
            m_file.reset();
        }
    } else if (status > 0) {
        result.kind = TransferResult::Kind::HttpError;
        result.error = QStringLiteral("HTTP %1").arg(status);
    } else {
        result.kind = TransferResult::Kind::Network;
        result.error = reply->errorString();
    }
    reply->deleteLater();
    m_reply.clear();
    conclude(result);
}

void DriveTransfer::force(TransferResult::Kind kind, const QString &error)
{
    if (m_done || m_forcedSet) return;
    m_forcedSet = true;
    m_forced = kind;
    m_forcedError = error;
    if (m_reply) {
        m_reply->abort();   // finished() follows and reports `kind`
        return;
    }
    TransferResult result = m_result;
    result.kind = kind;
    result.error = error;
    conclude(result);
}

void DriveTransfer::abort()
{
    force(TransferResult::Kind::Aborted, QStringLiteral("Cancelled."));
}

void DriveTransfer::dropPartFile()
{
    if (m_file) {
        const QString part = m_file->fileName();
        m_file->close();
        m_file.reset();
        QFile::remove(part);
    }
}

void DriveTransfer::conclude(TransferResult result)
{
    if (m_done) return;
    m_done = true;
    m_idle->stop();
    if (result.kind != TransferResult::Kind::Ok) dropPartFile();
    emit finished(result);
    deleteLater();
}

} // namespace QindaOffice::Cloud
