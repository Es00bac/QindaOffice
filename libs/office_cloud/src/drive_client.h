// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The Drive v3 REST calls the Office apps need, asynchronous on the GUI
// thread: list/search, get, download, export (Google Docs/Sheets/Slides to
// OOXML), create and update with multipart (<= 5 MiB) or resumable uploads.
// Every call returns a Job (cancel(), progress) and reports once through its
// callback with a DriveStatus; nothing here blocks.
//
// Error mapping (docs/drive.md): a 401 refreshes the token once and
// retries; 403 insufficientPermissions / ACCESS_TOKEN_SCOPE_INSUFFICIENT is
// ConsentRequired; rateLimit / 429 / 5xx / no connection is Offline
// (retryable); 404 is NotFound; Google's export limit (~10 MB) is
// ExportTooLarge, reported as such.
//
// AGENT-GUARD: the bearer token is read from DriveSession per request and
// goes only into the Authorization header of a TransferRequest; no
// DriveStatus message or Job signal carries it.

#include "drive_session.h"
#include "drive_transfer.h"
#include "drive_types.h"

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QUrl>

#include <functional>

class QNetworkAccessManager;

namespace QindaOffice::Cloud {

class DriveTransfer;
struct TransferResult;

enum class DrivePlace { MyDrive, SharedWithMe, Recent, Starred };

struct DriveListQuery {
    DrivePlace place = DrivePlace::MyDrive;
    QString folderId;   // non-empty: that folder's children (place ignored)
    QString search;     // non-empty: files whose name or text contains it
};

struct UploadSpec {
    QString fileId;                  // empty: create a new file
    QString name;                    // create: the file's name
    QStringList parents;             // create: folder ids
    QString contentMime;             // MIME type of the local bytes
    // Metadata mimeType. For a native Google file it makes Drive convert the
    // OOXML bytes into that native type (create and update alike).
    QString targetMime;
    QString localPath;
    qint64 multipartLimit = 5 * 1024 * 1024;   // above this: resumable
    qint64 chunkSize = 8 * 1024 * 1024;        // multiple of 256 KiB
};

// A running Drive call. Deleted after its callback returned.
class DriveJob : public QObject {
    Q_OBJECT
public:
    void cancel();
    [[nodiscard]] bool cancelled() const { return m_cancelled; }
signals:
    void progress(qint64 done, qint64 total);
private:
    friend class DriveClient;
    explicit DriveJob(QObject *parent) : QObject(parent) {}
    QPointer<DriveTransfer> m_current;
    qint64 m_base = 0;    // bytes of earlier upload chunks
    qint64 m_total = 0;   // whole upload size; 0 = the transfer's own
    bool m_cancelled = false;
};

class DriveClient : public QObject {
    Q_OBJECT
public:
    static constexpr qint64 kMaxTransfer = qint64(1024) * 1024 * 1024;   // 1 GiB
    static constexpr int kPageSize = 100;

    using Job = DriveJob;

    using ListDone = std::function<void(const DriveStatus &, const DriveListPage &)>;
    using FileDone = std::function<void(const DriveStatus &, const DriveFile &)>;
    using StatusDone = std::function<void(const DriveStatus &)>;

    // `manager` null: the client owns one.
    explicit DriveClient(DriveSession *session, QNetworkAccessManager *manager = nullptr, QObject *parent = nullptr);

    [[nodiscard]] DriveSession *session() const { return m_session; }
    // Tests point both at a loopback fake server; the defaults are Google's.
    void setEndpoints(const QUrl &api, const QUrl &upload);
    // The per-transfer size cap (default 1 GiB); tests lower it.
    void setMaxTransfer(qint64 bytes) { m_maxTransfer = bytes; }

    Job *list(const DriveListQuery &query, const QString &pageToken, ListDone done);
    Job *get(const QString &fileId, FileDone done);
    // Streams the bytes into `destPath` (replaced on success only).
    Job *download(const QString &fileId, const QString &destPath, StatusDone done);
    Job *exportFile(const QString &fileId, const QString &mimeType, const QString &destPath, StatusDone done);
    // Create (spec.fileId empty) or update; `done` gets the stored file.
    Job *upload(const UploadSpec &spec, FileDone done);

    // The `q` value for a listing (public for tests).
    [[nodiscard]] static QString queryFor(const DriveListQuery &query);
    // Drive's single-quoted string literal: backslash and quote escaped.
    [[nodiscard]] static QString quoted(const QString &text);
    [[nodiscard]] static DriveFile fileFromJson(const QJsonObject &object);
    [[nodiscard]] static DriveStatus statusFor(const TransferResult &result);

private:
    using Build = std::function<TransferRequest()>;
    using RawDone = std::function<void(const DriveStatus &, const TransferResult &)>;
    Job *newJob();
    void finishJob(Job *job);
    // Token, build, send, 401-retry, map. `done` runs once.
    void send(Job *job, const Build &build, const RawDone &done, bool retried = false);
    [[nodiscard]] QUrl apiUrl(const QString &path, const QList<std::pair<QString, QString>> &query) const;
    [[nodiscard]] QUrl uploadUrl(const QString &path, const QList<std::pair<QString, QString>> &query) const;
    void uploadMultipart(Job *job, const UploadSpec &spec, const FileDone &done);
    void uploadResumable(Job *job, const UploadSpec &spec, qint64 total, const FileDone &done);
    void sendChunk(Job *job, const UploadSpec &spec, const QUrl &session, qint64 offset, qint64 total,
                   const FileDone &done);
    [[nodiscard]] static QByteArray metadataJson(const UploadSpec &spec);
    void completeFile(Job *job, const DriveStatus &status, const TransferResult &raw, const FileDone &done);

    DriveSession *m_session;
    QNetworkAccessManager *m_manager;
    QUrl m_api;
    QUrl m_upload;
    qint64 m_maxTransfer = kMaxTransfer;
};

} // namespace QindaOffice::Cloud
