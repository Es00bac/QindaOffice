// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Where Drive files live while a window edits them, and what remembers which
// Drive file a local path is.
//
//   $XDG_CACHE_HOME/qindaoffice/drive/<accountId>/<fileId>/<name>
//   $XDG_CACHE_HOME/qindaoffice/drive/<accountId>/<fileId>/binding.json
//   $XDG_CACHE_HOME/qindaoffice/drive/<accountId>/_new-<uuid>/…   (a file
//       saved "to Google Drive…" whose upload has not finished yet; its
//       binding has an empty fileId and is promoted to <fileId>/ on success)
//
// The sidecar is the binding: opening a cached path later (Open Recent, a
// crash-recovery restore) finds it again with bindingFor(path). It holds
// ids, names and versions only — never a token (docs/drive.md).
//
// AGENT-GUARD: prune() never removes an entry holding a path in
// `protectedPaths` (windows open now, files with a crash-recovery journal
// entry, anything touched in the last day: another Office process may have it
// open). A stale protection list loses a user's unsaved work; callers build
// it from the live application (AppServices::protectedPaths).

#include <QDateTime>
#include <QSet>
#include <QString>

#include <optional>

namespace QindaOffice::Cloud {

struct DriveBinding {
    QString accountId;
    QString fileId;          // empty: created locally, not uploaded yet
    QString name;            // the file's name in Drive
    QString mimeType;        // Drive's mimeType for the file (native type for Docs)
    QString googleType;      // the native type the cached bytes were exported from, else empty
    QString version;
    QString headRevisionId;
    QString modifiedTime;
    QString parentId;
    QString path;            // the local file; derived from the sidecar's place, not stored
    // The cached bytes were saved after the last upload (a failed or unfinished
    // upload): opening the file again must not replace them with Drive's copy.
    bool pendingUpload = false;

    [[nodiscard]] bool isNew() const { return fileId.isEmpty(); }
    [[nodiscard]] bool isNative() const { return !googleType.isEmpty(); }
};

class DriveCache {
public:
    static constexpr qint64 kMaxBytes = qint64(2) * 1024 * 1024 * 1024;
    static constexpr int kMaxAgeDays = 30;
    static constexpr int kGraceHours = 24;

    explicit DriveCache(QString root = {});
    [[nodiscard]] static QString defaultRoot();
    [[nodiscard]] QString root() const { return m_root; }

    // A file name that is safe inside a cache directory: separators and
    // control characters replaced, no leading dot, at most 120 bytes with the
    // suffix kept. `ensureSuffix` ("docx") is appended when missing.
    [[nodiscard]] static QString safeName(const QString &driveName, const QString &ensureSuffix = {});

    // <root>/<account>/<fileId>/<safeName>; the directory is created.
    [[nodiscard]] QString entryPath(const QString &accountId, const QString &fileId, const QString &localName,
                                    QString *error = nullptr) const;
    // A fresh <root>/<account>/_new-<uuid>/<safeName>; the directory is created.
    [[nodiscard]] QString stagingPath(const QString &accountId, const QString &localName,
                                      QString *error = nullptr) const;

    // Writes binding.json next to binding.path (atomic).
    [[nodiscard]] bool writeBinding(const DriveBinding &binding, QString *error = nullptr) const;
    // The binding of a cached file, or nullopt for any other path (outside
    // the cache, no sidecar, name mismatch, unreadable).
    [[nodiscard]] std::optional<DriveBinding> bindingFor(const QString &path) const;
    [[nodiscard]] bool isInCache(const QString &path) const;
    // Marks the entry of `path` as just used (LRU, and the prune grace).
    void touch(const QString &path) const;
    // Moves a staging entry to <fileId>/ once the upload gave the file an id;
    // returns the new path of the document, empty on failure.
    [[nodiscard]] QString promoteStaging(const DriveBinding &uploaded, const QString &stagingFile,
                                         QString *error = nullptr) const;

    struct PruneReport {
        int removed = 0;
        qint64 bytesFreed = 0;
        qint64 bytesKept = 0;
    };
    PruneReport prune(const QSet<QString> &protectedPaths, const QDateTime &now = QDateTime::currentDateTimeUtc(),
                      qint64 maxBytes = kMaxBytes, int maxAgeDays = kMaxAgeDays) const;

private:
    [[nodiscard]] QString sidecarFor(const QString &path) const;
    QString m_root;
};

} // namespace QindaOffice::Cloud
