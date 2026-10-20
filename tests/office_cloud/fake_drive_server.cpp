// SPDX-License-Identifier: GPL-3.0-or-later
#include "fake_drive_server.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTcpSocket>
#include <QUrlQuery>

#include <algorithm>
#include <memory>

namespace QindaOffice::Cloud::Test {

namespace {
const QString kFolder = QStringLiteral("application/vnd.google-apps.folder");

QString unescapeQuoted(QString s)
{
    s.replace(QStringLiteral("\\'"), QStringLiteral("'"));
    s.replace(QStringLiteral("\\\\"), QStringLiteral("\\"));
    return s;
}
}

QString FakeDriveServer::Request::arg(const QString &key) const
{
    return QUrlQuery(target).queryItemValue(key, QUrl::FullyDecoded);
}

FakeDriveServer::FakeDriveServer(QObject *parent)
    : QTcpServer(parent)
{
    listen(QHostAddress::LocalHost, 0);
}

QUrl FakeDriveServer::base(const QString &path) const
{
    return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(serverPort()).arg(path));
}

QString FakeDriveServer::newId() { return QStringLiteral("id%1").arg(m_nextId++, 4, 10, QLatin1Char('0')); }

QString FakeDriveServer::addFile(const QString &name, const QString &mime, const QByteArray &bytes, const QString &parent)
{
    FakeFile f;
    f.id = newId();
    f.name = name;
    f.mime = mime;
    f.bytes = bytes;
    f.parent = parent;
    m_files.insert(f.id, f);
    return f.id;
}

QString FakeDriveServer::addFolder(const QString &name, const QString &parent) { return addFile(name, kFolder, {}, parent); }

QString FakeDriveServer::addNative(const QString &name, const QString &nativeMime, const QByteArray &exportBytes, const QString &parent)
{
    const QString id = addFile(name, nativeMime, {}, parent);
    m_files[id].exportBytes = exportBytes;
    return id;
}

FakeFile *FakeDriveServer::file(const QString &id)
{
    const auto it = m_files.find(id);
    return it == m_files.end() ? nullptr : &it.value();
}

QString FakeDriveServer::findByName(const QString &name) const
{
    for (const FakeFile &f : m_files) {
        if (f.name == name && !f.trashed) return f.id;
    }
    return {};
}

void FakeDriveServer::editRemotely(const QString &id, const QByteArray &bytes)
{
    FakeFile &f = m_files[id];
    (f.isNative() ? f.exportBytes : f.bytes) = bytes;
    ++f.version;
}

void FakeDriveServer::failNext(const QString &pathPart, int status, const QByteArray &body, int times)
{
    m_failures.append({pathPart, status, body, times});
}

void FakeDriveServer::revokeAccessToken() { ++m_tokenGeneration; }

QString FakeDriveServer::accessToken() const { return QStringLiteral("AT-drive-%1-c41f0a").arg(m_tokenGeneration); }

QList<LoggedRequest> FakeDriveServer::requestsTo(const QString &pathPart, const QByteArray &method) const
{
    QList<LoggedRequest> out;
    for (const LoggedRequest &r : log) {
        if (r.path.contains(pathPart) && (method.isEmpty() || r.method == method)) out.append(r);
    }
    return out;
}

void FakeDriveServer::incomingConnection(qintptr handle)
{
    auto *socket = new QTcpSocket(this);
    socket->setSocketDescriptor(handle);
    auto buffer = std::make_shared<QByteArray>();
    connect(socket, &QTcpSocket::readyRead, this, [this, socket, buffer] {
        buffer->append(socket->readAll());
        serve(socket, buffer.get());
    });
    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
}

void FakeDriveServer::serve(QTcpSocket *socket, QByteArray *buffer)
{
    const qsizetype headerEnd = buffer->indexOf("\r\n\r\n");
    if (headerEnd < 0) return;
    Request request;
    const QList<QByteArray> lines = buffer->left(headerEnd).split('\n');
    const QList<QByteArray> requestLine = lines.value(0).trimmed().split(' ');
    request.method = requestLine.value(0);
    request.target = QUrl(QString::fromLatin1(requestLine.value(1)));
    request.path = request.target.path();
    for (qsizetype i = 1; i < lines.size(); ++i) {
        const qsizetype colon = lines.at(i).indexOf(':');
        if (colon > 0) request.headers.insert(lines.at(i).left(colon).trimmed().toLower(), lines.at(i).mid(colon + 1).trimmed());
    }
    const qsizetype length = request.headers.value("content-length").toLongLong();
    if (buffer->size() < headerEnd + 4 + length) return;
    request.body = buffer->mid(headerEnd + 4, length);
    buffer->clear();

    LoggedRequest logged;
    logged.method = request.method;
    logged.path = request.path;
    logged.query = QUrlQuery(request.target).toString(QUrl::FullyDecoded);
    logged.authorization = request.headers.value("authorization");
    logged.contentRange = request.headers.value("content-range");
    logged.bodySize = request.body.size();
    log.append(logged);

    Reply reply = handle(request);
    if (reply.hang) return;   // accepted, never answered
    QByteArray out = "HTTP/1.1 " + QByteArray::number(reply.status) + " X\r\n";
    out += "Content-Type: " + reply.contentType + "\r\n";
    for (const auto &h : std::as_const(reply.headers)) out += h.first + ": " + h.second + "\r\n";
    out += "Content-Length: " + QByteArray::number(reply.body.size()) + "\r\nConnection: close\r\n\r\n" + reply.body;
    socket->write(out);
    socket->disconnectFromHost();
}

FakeDriveServer::Reply FakeDriveServer::error(int status, const QString &reason, const QString &message)
{
    QJsonObject e{{QStringLiteral("code"), status},
                  {QStringLiteral("message"), message},
                  {QStringLiteral("errors"), QJsonArray{QJsonObject{{QStringLiteral("reason"), reason}}}}};
    Reply r;
    r.status = status;
    r.body = QJsonDocument(QJsonObject{{QStringLiteral("error"), e}}).toJson(QJsonDocument::Compact);
    return r;
}

FakeDriveServer::Reply FakeDriveServer::handle(const Request &request)
{
    if (request.path == QLatin1String("/token")) return handleToken(request);
    for (Failure &f : m_failures) {
        if (f.times > 0 && request.path.contains(f.pathPart)) {
            --f.times;
            Reply r;
            r.status = f.status;
            r.body = f.body;
            return r;
        }
    }
    if (request.headers.value("authorization") != "Bearer " + accessToken().toUtf8()) {
        return error(401, QStringLiteral("authError"), QStringLiteral("Invalid Credentials"));
    }
    static const QRegularExpression fileRe(QStringLiteral("^/drive/v3/files/([^/]+)(/export)?$"));
    static const QRegularExpression upRe(QStringLiteral("^/upload/drive/v3/files(?:/([^/]+))?$"));
    static const QRegularExpression sessionRe(QStringLiteral("^/upload/session/([^/]+)$"));
    static const QRegularExpression dlRe(QStringLiteral("^/dl/([^/]+)$"));
    QRegularExpressionMatch m;
    if (request.path == QLatin1String("/drive/v3/files") && request.method == "GET") return handleList(request);
    if ((m = fileRe.match(request.path)).hasMatch()) return handleFile(request, m.captured(1), !m.captured(2).isEmpty());
    if ((m = upRe.match(request.path)).hasMatch()) return handleUpload(request, m.captured(1));
    if ((m = sessionRe.match(request.path)).hasMatch()) return handleSession(request, m.captured(1));
    if ((m = dlRe.match(request.path)).hasMatch()) {
        const FakeFile *f = file(m.captured(1));
        Reply r;
        r.contentType = "application/octet-stream";
        r.body = f != nullptr ? f->bytes : QByteArray();
        r.status = f != nullptr ? 200 : 404;
        return r;
    }
    return error(404, QStringLiteral("notFound"), QStringLiteral("no such route"));
}

FakeDriveServer::Reply FakeDriveServer::handleToken(const Request &request)
{
    ++tokenGrants;
    const QUrlQuery form(QString::fromLatin1(request.body));
    if (form.queryItemValue(QStringLiteral("grant_type")) == QLatin1String("authorization_code")
        && form.queryItemValue(QStringLiteral("code"), QUrl::FullyDecoded) == kAuthCode) {
        Reply ok;
        ok.body = QJsonDocument(QJsonObject{{QStringLiteral("access_token"), accessToken()},
                                            {QStringLiteral("token_type"), QStringLiteral("Bearer")},
                                            {QStringLiteral("expires_in"), 3600},
                                            {QStringLiteral("refresh_token"), kRefreshToken},
                                            {QStringLiteral("scope"), tokenScope}})
                      .toJson(QJsonDocument::Compact);
        return ok;
    }
    if (form.queryItemValue(QStringLiteral("grant_type")) != QLatin1String("refresh_token")
        || form.queryItemValue(QStringLiteral("refresh_token"), QUrl::FullyDecoded) != kRefreshToken) {
        Reply r;
        r.status = 400;
        r.body = R"({"error":"invalid_grant"})";
        return r;
    }
    Reply r;
    r.body = QJsonDocument(QJsonObject{{QStringLiteral("access_token"), accessToken()},
                                       {QStringLiteral("token_type"), QStringLiteral("Bearer")},
                                       {QStringLiteral("expires_in"), 3600},
                                       {QStringLiteral("scope"), tokenScope}})
                 .toJson(QJsonDocument::Compact);
    return r;
}

QByteArray FakeDriveServer::fileJson(const FakeFile &f) const
{
    QJsonObject o{{QStringLiteral("id"), f.id},
                  {QStringLiteral("name"), f.name},
                  {QStringLiteral("mimeType"), f.mime},
                  {QStringLiteral("modifiedTime"), QStringLiteral("2026-10-19T12:00:%1Z").arg(f.version % 60, 2, 10, QLatin1Char('0'))},
                  {QStringLiteral("parents"), QJsonArray{f.parent}},
                  {QStringLiteral("version"), QString::number(f.version)},
                  {QStringLiteral("ownedByMe"), !f.shared},
                  {QStringLiteral("capabilities"), QJsonObject{{QStringLiteral("canEdit"), f.canEdit}}}};
    if (!f.isNative() && f.mime != kFolder) {
        o.insert(QStringLiteral("size"), QString::number(f.bytes.size()));
        o.insert(QStringLiteral("headRevisionId"), QStringLiteral("rev%1").arg(f.version));
    }
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

FakeDriveServer::Reply FakeDriveServer::handleList(const Request &request)
{
    const QString q = request.arg(QStringLiteral("q"));
    static const QRegularExpression parentRe(QStringLiteral("'((?:\\\\.|[^'\\\\])*)' in parents"));
    static const QRegularExpression nameRe(QStringLiteral("name contains '((?:\\\\.|[^'\\\\])*)'"));
    QList<FakeFile> hits;
    for (const FakeFile &f : std::as_const(m_files)) {
        if (q.contains(QStringLiteral("trashed=false")) && f.trashed) continue;
        if (const auto m = parentRe.match(q); m.hasMatch() && f.parent != unescapeQuoted(m.captured(1))) continue;
        if (q.contains(QStringLiteral("sharedWithMe=true")) && !f.shared) continue;
        if (q.contains(QStringLiteral("starred=true")) && !f.starred) continue;
        if (q.contains(QStringLiteral("mimeType != ")) && f.mime == kFolder) continue;
        if (const auto m = nameRe.match(q); m.hasMatch()
            && !f.name.contains(unescapeQuoted(m.captured(1)), Qt::CaseInsensitive)) continue;
        hits.append(f);
    }
    if (request.arg(QStringLiteral("orderBy")).startsWith(QLatin1String("recency"))) {
        std::reverse(hits.begin(), hits.end());
    } else {
        std::stable_sort(hits.begin(), hits.end(), [](const FakeFile &a, const FakeFile &b) {
            if ((a.mime == kFolder) != (b.mime == kFolder)) return a.mime == kFolder;
            return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
        });
    }
    const int start = request.arg(QStringLiteral("pageToken")).toInt();
    const int size = std::max(1, request.arg(QStringLiteral("pageSize")).toInt());
    QJsonArray page;
    for (int i = start; i < std::min<int>(hits.size(), start + size); ++i)
        page.append(QJsonDocument::fromJson(fileJson(hits.at(i))).object());
    QJsonObject out{{QStringLiteral("files"), page}};
    if (start + size < hits.size()) out.insert(QStringLiteral("nextPageToken"), QString::number(start + size));
    Reply r;
    r.body = QJsonDocument(out).toJson(QJsonDocument::Compact);
    return r;
}

FakeDriveServer::Reply FakeDriveServer::handleFile(const Request &request, const QString &id, bool exporting)
{
    FakeFile *f = file(id);
    if (f == nullptr || f->trashed) return error(404, QStringLiteral("notFound"), QStringLiteral("File not found: ") + id);
    if (exporting) {
        if (!f->isNative()) return error(403, QStringLiteral("fileNotExportable"), QStringLiteral("Export only supports Docs Editors files."));
        if (f->exportBytes.size() > exportLimit)
            return error(403, QStringLiteral("exportSizeLimitExceeded"), QStringLiteral("This file is too large to be exported."));
        Reply r;
        r.contentType = request.arg(QStringLiteral("mimeType")).toUtf8();
        r.body = f->exportBytes;
        return r;
    }
    if (request.arg(QStringLiteral("alt")) == QLatin1String("media")) {
        if (f->isNative()) return error(403, QStringLiteral("fileNotDownloadable"), QStringLiteral("Only files with binary content can be downloaded."));
        Reply r;
        if (holdDownloads) {
            r.hang = true;
            return r;
        }
        if (redirectDownloads) {
            r.status = 302;
            r.headers.append({"Location", base(QStringLiteral("/dl/") + id).toString().toUtf8()});
            return r;
        }
        r.contentType = "application/octet-stream";
        r.body = f->bytes;
        return r;
    }
    Reply r;
    r.body = fileJson(*f);
    return r;
}

FakeDriveServer::Reply FakeDriveServer::finishUpload(const QString &fileId, const QByteArray &metadata,
                                                     const QString &contentMime, const QByteArray &bytes)
{
    const QJsonObject meta = QJsonDocument::fromJson(metadata).object();
    const QString metaMime = meta.value(QLatin1String("mimeType")).toString();
    const bool toNative = metaMime.startsWith(QStringLiteral("application/vnd.google-apps.")) && metaMime != kFolder;
    FakeFile *existing = fileId.isEmpty() ? nullptr : file(fileId);
    if (!fileId.isEmpty() && existing == nullptr)
        return error(404, QStringLiteral("notFound"), QStringLiteral("File not found: ") + fileId);
    Reply r;
    if (existing != nullptr) {
        if (!existing->canEdit) return error(403, QStringLiteral("insufficientFilePermissions"), QStringLiteral("The user does not have sufficient permissions for this file."));
        if (existing->isNative()) {
            if (nativeUpdate == NativeUpdate::Refuse || !toNative)
                return error(403, QStringLiteral("cannotModifyContent"), QStringLiteral("Content cannot be updated on a Google document."));
            existing->exportBytes = bytes;
        } else {
            existing->bytes = bytes;
        }
        ++existing->version;
        r.body = fileJson(*existing);
        return r;
    }
    FakeFile f;
    f.id = newId();
    f.name = meta.value(QLatin1String("name")).toString();
    f.parent = meta.value(QLatin1String("parents")).toArray().first().toString(QStringLiteral("root"));
    f.mime = toNative ? metaMime : (metaMime.isEmpty() ? contentMime : metaMime);
    (toNative ? f.exportBytes : f.bytes) = bytes;
    m_files.insert(f.id, f);
    r.status = 200;
    r.body = fileJson(f);
    return r;
}

FakeDriveServer::Reply FakeDriveServer::handleUpload(const Request &request, const QString &id)
{
    const QString type = request.arg(QStringLiteral("uploadType"));
    if (type == QLatin1String("multipart")) {
        const QByteArray contentType = request.headers.value("content-type");
        const qsizetype b = contentType.indexOf("boundary=");
        if (b < 0) return error(400, QStringLiteral("badRequest"), QStringLiteral("no boundary"));
        const QByteArray delimiter = "--" + contentType.mid(b + 9);
        QList<QByteArray> sections;
        qsizetype pos = request.body.indexOf(delimiter);
        while (pos >= 0) {
            const qsizetype next = request.body.indexOf(delimiter, pos + delimiter.size());
            if (next < 0) break;
            sections.append(request.body.mid(pos + delimiter.size(), next - pos - delimiter.size()));
            pos = next;
        }
        if (sections.size() != 2) return error(400, QStringLiteral("badRequest"), QStringLiteral("expected two parts"));
        const auto split = [](QByteArray section, QByteArray *headers) {
            if (section.startsWith("\r\n")) section.remove(0, 2);
            const qsizetype end = section.indexOf("\r\n\r\n");
            *headers = section.left(end);
            QByteArray body = section.mid(end + 4);
            if (body.endsWith("\r\n")) body.chop(2);
            return body;
        };
        QByteArray metaHeaders, mediaHeaders;
        const QByteArray meta = split(sections.at(0), &metaHeaders);
        const QByteArray media = split(sections.at(1), &mediaHeaders);
        const qsizetype ct = mediaHeaders.toLower().indexOf("content-type:");
        const QString mediaMime = QString::fromLatin1(mediaHeaders.mid(ct + 13).split('\r').value(0).trimmed());
        return finishUpload(id, meta, mediaMime, media);
    }
    if (type == QLatin1String("resumable")) {
        Session s;
        s.fileId = id;
        s.metadata = request.body;
        s.contentMime = QString::fromLatin1(request.headers.value("x-upload-content-type"));
        s.total = request.headers.value("x-upload-content-length").toLongLong();
        const QString sid = newId();
        m_sessions.insert(sid, s);
        Reply r;
        r.headers.append({"Location", base(QStringLiteral("/upload/session/") + sid).toString().toUtf8()});
        return r;
    }
    return error(400, QStringLiteral("badRequest"), QStringLiteral("unknown uploadType"));
}

FakeDriveServer::Reply FakeDriveServer::handleSession(const Request &request, const QString &sessionId)
{
    const auto it = m_sessions.find(sessionId);
    if (it == m_sessions.end()) return error(404, QStringLiteral("notFound"), QStringLiteral("no session"));
    Session &s = it.value();
    static const QRegularExpression rangeRe(QStringLiteral("bytes (\\d+)-(\\d+)/(\\d+)"));
    const auto m = rangeRe.match(QString::fromLatin1(request.headers.value("content-range")));
    if (!m.hasMatch() || m.captured(1).toLongLong() != s.received.size())
        return error(400, QStringLiteral("badRequest"), QStringLiteral("bad Content-Range"));
    s.received += request.body;
    if (s.received.size() < s.total) {
        Reply r;
        r.status = 308;
        r.headers.append({"Range", "bytes=0-" + QByteArray::number(s.received.size() - 1)});
        return r;
    }
    const Session done = s;
    m_sessions.erase(it);
    return finishUpload(done.fileId, done.metadata, done.contentMime, done.received);
}

} // namespace QindaOffice::Cloud::Test
