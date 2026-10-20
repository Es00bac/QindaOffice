// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Plain values shared by the Drive client, the cache and the dialog.

#include <QList>
#include <QString>

namespace QindaOffice::Cloud {

inline const QString kFolderMime = QStringLiteral("application/vnd.google-apps.folder");
inline const QString kDocMime = QStringLiteral("application/vnd.google-apps.document");
inline const QString kSheetMime = QStringLiteral("application/vnd.google-apps.spreadsheet");
inline const QString kSlidesMime = QStringLiteral("application/vnd.google-apps.presentation");
inline const QString kDocxMime =
    QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document");
inline const QString kXlsxMime = QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet");
inline const QString kPptxMime =
    QStringLiteral("application/vnd.openxmlformats-officedocument.presentationml.presentation");

// One Drive file or folder, as `files.list` / `files.get` report it.
struct DriveFile {
    QString id;
    QString name;
    QString mimeType;
    QString modifiedTime;   // RFC 3339 as Drive sends it
    QString version;        // monotonically increasing per file
    QString headRevisionId; // binary files only
    QString parentId;
    qint64 size = -1;       // -1: unknown (native Google files have none)
    bool canEdit = true;
    bool ownedByMe = true;

    [[nodiscard]] bool isFolder() const { return mimeType == kFolderMime; }
    // A Google Doc / Sheet / Slides: no bytes of its own, only export.
    [[nodiscard]] bool isNative() const;
    [[nodiscard]] bool isGoogleApp() const { return mimeType.startsWith(QStringLiteral("application/vnd.google-apps.")); }
};

struct DriveListPage {
    QList<DriveFile> files;
    QString nextPageToken;
};

// What a Drive call ended with. `message` is a sentence for the user and
// never carries a token, a URL query or a request body.
struct DriveStatus {
    enum class Kind {
        Ok,
        SignInRequired,   // no refresh token / it is dead: authorize()
        ConsentRequired,  // signed in, but without the Drive scope
        Offline,          // unreachable, 429, 5xx: retry later
        NoClient,         // no Google OAuth client configured
        NotFound,         // 404: the file no longer exists
        Forbidden,        // 403 other than scope/rate limit (read-only file, ...)
        BadRequest,       // 400 and other 4xx
        TooLarge,         // over the transfer cap
        ExportTooLarge,   // Google refuses to export a file this big (~10 MB)
        Cancelled,
        DiskError,        // the local file could not be written/read
        Failed,
    };
    Kind kind = Kind::Ok;
    QString message;
    QString reason;       // Drive's error reason ("insufficientFilePermissions", ...)
    int http = 0;
    bool retryable = false;

    [[nodiscard]] bool ok() const { return kind == Kind::Ok; }
    [[nodiscard]] static DriveStatus success() { return {}; }
};

// The Office format a native Google file exports to; empty when the type
// has none (Forms, Drawings, ...).
[[nodiscard]] QString exportMimeFor(const QString &nativeMime);
// "docx" / "xlsx" / "pptx" for the export mime types above, else empty.
[[nodiscard]] QString suffixForMime(const QString &mime);
// The native type the OOXML mime converts to on upload; empty otherwise.
[[nodiscard]] QString nativeMimeFor(const QString &ooxmlMime);
// A guess from the file name's suffix for uploads; falls back to
// application/octet-stream.
[[nodiscard]] QString mimeForFileName(const QString &name);

} // namespace QindaOffice::Cloud
