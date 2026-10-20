// SPDX-License-Identifier: GPL-3.0-or-later
#include "drive_cache.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>

namespace QindaOffice::Cloud {

namespace {

const QString kSidecarName = QStringLiteral("binding.json");
const QString kSchema = QStringLiteral("qindaoffice.drive.binding/1");
constexpr int kMaxNameBytes = 120;

// An id or account id used as a directory name: no separators, no dots at
// the start. Drive ids are already [A-Za-z0-9_-]; this is for hostile files.
QString dirSafe(const QString &id)
{
    QString out;
    for (const QChar c : id) out += (c.isLetterOrNumber() || c == QLatin1Char('-') || c == QLatin1Char('_')) ? c : QLatin1Char('_');
    return out.isEmpty() ? QStringLiteral("_") : out.left(100);
}

qint64 sizeOf(const QString &dir)
{
    qint64 total = 0;
    QDirIterator it(dir, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        total += it.fileInfo().size();
    }
    return total;
}

} // namespace

DriveCache::DriveCache(QString root)
    : m_root(root.isEmpty() ? defaultRoot() : std::move(root))
{
}

QString DriveCache::defaultRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/qindaoffice/drive");
}

QString DriveCache::safeName(const QString &driveName, const QString &ensureSuffix)
{
    QString name;
    for (const QChar c : driveName) {
        const bool bad = c.unicode() < 0x20 || c == QLatin1Char('/') || c == QLatin1Char('\\') || c == QLatin1Char(':')
            || c == QLatin1Char('*') || c == QLatin1Char('?') || c == QLatin1Char('"') || c == QLatin1Char('<')
            || c == QLatin1Char('>') || c == QLatin1Char('|');
        name += bad ? QLatin1Char('_') : c;
    }
    name = name.trimmed();
    while (name.startsWith(QLatin1Char('.'))) name[0] = QLatin1Char('_');
    if (name.isEmpty()) name = QStringLiteral("Untitled");
    if (!ensureSuffix.isEmpty()
        && !name.endsWith(QLatin1Char('.') + ensureSuffix, Qt::CaseInsensitive)) {
        name += QLatin1Char('.') + ensureSuffix;
    }
    // Cap by UTF-8 bytes, keeping the suffix (the engines dispatch on it).
    if (name.toUtf8().size() > kMaxNameBytes) {
        const QString suffix = QFileInfo(name).suffix();
        const QString tail = suffix.isEmpty() || suffix.size() > 12 ? QString() : QLatin1Char('.') + suffix;
        QString base = name.chopped(tail.size());
        while (!base.isEmpty() && (base + tail).toUtf8().size() > kMaxNameBytes) base.chop(1);
        name = base + tail;
    }
    return name;
}

QString DriveCache::entryPath(const QString &accountId, const QString &fileId, const QString &localName,
                              QString *error) const
{
    const QString dir = m_root + QLatin1Char('/') + dirSafe(accountId) + QLatin1Char('/') + dirSafe(fileId);
    if (!QDir().mkpath(dir)) {
        if (error != nullptr) *error = QStringLiteral("Cannot create %1").arg(dir);
        return {};
    }
    return dir + QLatin1Char('/') + localName;
}

QString DriveCache::stagingPath(const QString &accountId, const QString &localName, QString *error) const
{
    return entryPath(accountId, QStringLiteral("_new-") + QUuid::createUuid().toString(QUuid::Id128), localName, error);
}

QString DriveCache::sidecarFor(const QString &path) const
{
    return QFileInfo(path).absolutePath() + QLatin1Char('/') + kSidecarName;
}

bool DriveCache::isInCache(const QString &path) const
{
    const QString root = QFileInfo(m_root).canonicalFilePath();
    const QString file = QFileInfo(path).canonicalFilePath();
    return !root.isEmpty() && !file.isEmpty() && file.startsWith(root + QLatin1Char('/'));
}

bool DriveCache::writeBinding(const DriveBinding &b, QString *error) const
{
    QJsonObject o{{QStringLiteral("schema"), kSchema},
                  {QStringLiteral("accountId"), b.accountId},
                  {QStringLiteral("fileId"), b.fileId},
                  {QStringLiteral("name"), b.name},
                  {QStringLiteral("mimeType"), b.mimeType},
                  {QStringLiteral("googleType"), b.googleType},
                  {QStringLiteral("version"), b.version},
                  {QStringLiteral("headRevisionId"), b.headRevisionId},
                  {QStringLiteral("modifiedTime"), b.modifiedTime},
                  {QStringLiteral("parentId"), b.parentId},
                  {QStringLiteral("pendingUpload"), b.pendingUpload},
                  {QStringLiteral("localName"), QFileInfo(b.path).fileName()}};
    QSaveFile out(sidecarFor(b.path));
    if (!out.open(QIODevice::WriteOnly)) {
        if (error != nullptr) *error = QStringLiteral("Cannot write the Drive binding: %1").arg(out.errorString());
        return false;
    }
    out.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    if (!out.commit()) {
        if (error != nullptr) *error = QStringLiteral("Cannot write the Drive binding: %1").arg(out.errorString());
        return false;
    }
    return true;
}

std::optional<DriveBinding> DriveCache::bindingFor(const QString &path) const
{
    if (!isInCache(path)) return std::nullopt;
    QFile in(sidecarFor(QFileInfo(path).canonicalFilePath()));
    if (!in.open(QIODevice::ReadOnly)) return std::nullopt;
    const QJsonObject o = QJsonDocument::fromJson(in.readAll()).object();
    if (o.value(QLatin1String("schema")).toString() != kSchema) return std::nullopt;
    const QString localName = QFileInfo(path).fileName();
    if (o.value(QLatin1String("localName")).toString() != localName) return std::nullopt;
    DriveBinding b;
    b.accountId = o.value(QLatin1String("accountId")).toString();
    b.fileId = o.value(QLatin1String("fileId")).toString();
    b.name = o.value(QLatin1String("name")).toString();
    b.mimeType = o.value(QLatin1String("mimeType")).toString();
    b.googleType = o.value(QLatin1String("googleType")).toString();
    b.version = o.value(QLatin1String("version")).toString();
    b.headRevisionId = o.value(QLatin1String("headRevisionId")).toString();
    b.modifiedTime = o.value(QLatin1String("modifiedTime")).toString();
    b.parentId = o.value(QLatin1String("parentId")).toString();
    b.pendingUpload = o.value(QLatin1String("pendingUpload")).toBool();
    b.path = QFileInfo(path).canonicalFilePath();
    if (b.accountId.isEmpty()) return std::nullopt;
    return b;
}

void DriveCache::touch(const QString &path) const
{
    QFile sidecar(sidecarFor(path));
    if (sidecar.exists() && sidecar.open(QIODevice::ReadWrite)) {
        sidecar.setFileTime(QDateTime::currentDateTimeUtc(), QFileDevice::FileModificationTime);
    }
}

QString DriveCache::promoteStaging(const DriveBinding &uploaded, const QString &stagingFile, QString *error) const
{
    const QFileInfo staged(stagingFile);
    const QString target = entryPath(uploaded.accountId, uploaded.fileId, staged.fileName(), error);
    if (target.isEmpty()) return {};
    QFile::remove(target);
    if (!QFile::rename(stagingFile, target)) {
        if (error != nullptr) *error = QStringLiteral("Cannot move %1 into the Drive cache").arg(staged.fileName());
        return {};
    }
    DriveBinding moved = uploaded;
    moved.path = target;
    if (!writeBinding(moved, error)) return {};
    QFile::remove(staged.absolutePath() + QLatin1Char('/') + kSidecarName);
    QDir().rmdir(staged.absolutePath());
    return target;
}

DriveCache::PruneReport DriveCache::prune(const QSet<QString> &protectedPaths, const QDateTime &now, qint64 maxBytes,
                                          int maxAgeDays) const
{
    struct Entry {
        QString dir;
        QDateTime used;
        qint64 bytes = 0;
        bool keep = false;
    };
    QList<Entry> entries;
    QSet<QString> protectedCanonical;
    for (const QString &p : protectedPaths) {
        const QString canon = QFileInfo(p).canonicalFilePath();
        protectedCanonical.insert(canon.isEmpty() ? p : canon);
    }
    const QString root = QFileInfo(m_root).canonicalFilePath();
    PruneReport report;
    if (root.isEmpty()) return report;
    for (const QFileInfo &account : QDir(root).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        for (const QFileInfo &dir : QDir(account.absoluteFilePath()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            Entry e;
            e.dir = dir.canonicalFilePath();
            const QFileInfo sidecar(e.dir + QLatin1Char('/') + kSidecarName);
            e.used = sidecar.exists() ? sidecar.lastModified().toUTC() : dir.lastModified().toUTC();
            e.bytes = sizeOf(e.dir);
            e.keep = e.used > now.addSecs(-qint64(kGraceHours) * 3600);
            for (const QString &p : std::as_const(protectedCanonical)) {
                if (p.startsWith(e.dir + QLatin1Char('/'))) e.keep = true;
            }
            entries.append(e);
        }
    }
    const auto remove = [&report](Entry &e) {
        if (QDir(e.dir).removeRecursively()) {
            ++report.removed;
            report.bytesFreed += e.bytes;
            e.bytes = 0;
        } else {
            e.keep = true;   // could not remove it; count it as kept
        }
    };
    const QDateTime oldest = now.addDays(-maxAgeDays);
    for (Entry &e : entries) {
        if (!e.keep && e.used < oldest) remove(e);
    }
    qint64 total = 0;
    for (const Entry &e : std::as_const(entries)) total += e.bytes;
    std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) { return a.used < b.used; });
    for (Entry &e : entries) {
        if (total <= maxBytes) break;
        if (e.keep || e.bytes == 0) continue;
        const qint64 before = e.bytes;
        remove(e);
        if (e.bytes == 0) total -= before;
    }
    report.bytesKept = total;
    return report;
}

} // namespace QindaOffice::Cloud
