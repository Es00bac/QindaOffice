// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A local stand-in for Google's OAuth token endpoint and Drive v3 REST API
// (files.list/get/export, multipart and resumable uploads, update), on
// 127.0.0.1. No test touches the real network. It keeps a small file store
// with versions, enforces the bearer token (so a revoked token gives a real
// 401 → refresh → retry), and can be told to refuse, throttle or cut
// requests. Used by the office_cloud tests and the office_quick Drive test.

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QMap>
#include <QStringList>
#include <QTcpServer>
#include <QUrl>

namespace QindaOffice::Cloud::Test {

struct FakeFile {
    QString id;
    QString name;
    QString mime;
    QString parent = QStringLiteral("root");
    QByteArray bytes;          // binary files
    QByteArray exportBytes;    // native Google files: what export returns
    int version = 1;
    bool trashed = false;
    bool starred = false;
    bool shared = false;
    bool canEdit = true;
    [[nodiscard]] bool isNative() const { return mime.startsWith(QStringLiteral("application/vnd.google-apps.")) && !mime.endsWith(QStringLiteral(".folder")); }
};

struct LoggedRequest {
    QByteArray method;
    QString path;
    QString query;           // decoded
    QByteArray authorization;
    QByteArray contentRange;
    qint64 bodySize = 0;
};

class FakeDriveServer final : public QTcpServer {
    Q_OBJECT
public:
    enum class NativeUpdate { Convert, Refuse };
    static inline const QString kAuthCode = QStringLiteral("code-drive-91ab");
    static inline const QString kRefreshToken = QStringLiteral("RT-drive-4b7d19c2e8");

    explicit FakeDriveServer(QObject *parent = nullptr);

    [[nodiscard]] QUrl base(const QString &path = {}) const;
    [[nodiscard]] QUrl apiUrl() const { return base(QStringLiteral("/drive/v3")); }
    [[nodiscard]] QUrl uploadUrl() const { return base(QStringLiteral("/upload/drive/v3")); }
    [[nodiscard]] QUrl tokenUrl() const { return base(QStringLiteral("/token")); }

    // --- the store -----------------------------------------------------
    QString addFile(const QString &name, const QString &mime, const QByteArray &bytes,
                    const QString &parent = QStringLiteral("root"));
    QString addFolder(const QString &name, const QString &parent = QStringLiteral("root"));
    QString addNative(const QString &name, const QString &nativeMime, const QByteArray &exportBytes,
                      const QString &parent = QStringLiteral("root"));
    FakeFile *file(const QString &id);
    [[nodiscard]] QList<FakeFile> files() const { return m_files.values(); }
    [[nodiscard]] QString findByName(const QString &name) const;
    // Somebody else saved a new version.
    void editRemotely(const QString &id, const QByteArray &bytes);

    // --- behaviour -------------------------------------------------------
    NativeUpdate nativeUpdate = NativeUpdate::Convert;
    qint64 exportLimit = 10 * 1024 * 1024;
    bool holdDownloads = false;            // alt=media never answers (a transfer stays in progress)
    bool redirectDownloads = false;        // alt=media answers 302 to /dl/<id>
    QString tokenScope = QStringLiteral("https://mail.google.com/ https://www.googleapis.com/auth/calendar https://www.googleapis.com/auth/drive");
    // The next `times` requests whose path contains `pathPart` get this answer.
    void failNext(const QString &pathPart, int status, const QByteArray &body, int times = 1);
    // Invalidate the current access token (the next token grant issues a new one).
    void revokeAccessToken();
    [[nodiscard]] QString accessToken() const;

    // --- observation -----------------------------------------------------
    QList<LoggedRequest> log;
    int tokenGrants = 0;
    [[nodiscard]] QList<LoggedRequest> requestsTo(const QString &pathPart, const QByteArray &method = {}) const;

protected:
    void incomingConnection(qintptr handle) override;

private:
    struct Reply {
        int status = 200;
        QByteArray body;
        QByteArray contentType = "application/json";
        QList<QPair<QByteArray, QByteArray>> headers;
        bool hang = false;
    };
    struct Request {
        QByteArray method;
        QString path;
        QUrl target;
        QHash<QByteArray, QByteArray> headers;
        QByteArray body;
        [[nodiscard]] QString arg(const QString &key) const;
    };
    struct Session {
        QString fileId;     // empty: create
        QByteArray metadata;
        QString contentMime;
        qint64 total = 0;
        QByteArray received;
    };
    void serve(class QTcpSocket *socket, QByteArray *buffer);
    Reply handle(const Request &request);
    Reply handleToken(const Request &request);
    Reply handleList(const Request &request);
    Reply handleFile(const Request &request, const QString &id, bool exporting);
    Reply handleUpload(const Request &request, const QString &id);
    Reply handleSession(const Request &request, const QString &sessionId);
    Reply finishUpload(const QString &fileId, const QByteArray &metadata, const QString &contentMime, const QByteArray &bytes);
    [[nodiscard]] QByteArray fileJson(const FakeFile &f) const;
    [[nodiscard]] static Reply error(int status, const QString &reason, const QString &message);
    QString newId();

    QMap<QString, FakeFile> m_files;
    QHash<QString, Session> m_sessions;
    struct Failure {
        QString pathPart;
        int status;
        QByteArray body;
        int times;
    };
    QList<Failure> m_failures;
    int m_nextId = 1;
    int m_tokenGeneration = 1;
};

} // namespace QindaOffice::Cloud::Test
