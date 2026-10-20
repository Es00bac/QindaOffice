// SPDX-License-Identifier: GPL-3.0-or-later
// DriveCache (D-114): names, the binding sidecar, staging promotion, and the
// LRU / age pruning that must never touch a path a window or a recovery
// journal still needs.
#include "drive_cache.h"
#include "drive_types.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace QindaOffice::Cloud;

namespace {

QString makeEntry(const DriveCache &cache, const QString &account, const QString &fileId, const QString &name,
                  qint64 bytes, const QDateTime &used)
{
    QString error;
    const QString path = cache.entryPath(account, fileId, name, &error);
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    f.write(QByteArray(bytes, 'x'));
    f.close();
    DriveBinding b;
    b.accountId = account;
    b.fileId = fileId;
    b.name = name;
    b.path = path;
    b.version = QStringLiteral("3");
    if (!cache.writeBinding(b, &error)) qFatal("%s", qPrintable(error));
    QFile sidecar(QFileInfo(path).absolutePath() + QStringLiteral("/binding.json"));
    sidecar.open(QIODevice::ReadWrite);
    sidecar.setFileTime(used, QFileDevice::FileModificationTime);
    return path;
}

} // namespace

class TestCloudCache : public QObject {
    Q_OBJECT
private slots:
    void namesAreSafeAndKeepTheirSuffix()
    {
        QCOMPARE(DriveCache::safeName(QStringLiteral("a/b\\c:d.docx")), QStringLiteral("a_b_c_d.docx"));
        QCOMPARE(DriveCache::safeName(QStringLiteral("..hidden")), QStringLiteral("_.hidden"));
        QCOMPARE(DriveCache::safeName(QString()), QStringLiteral("Untitled"));
        QCOMPARE(DriveCache::safeName(QStringLiteral("Plan"), QStringLiteral("docx")), QStringLiteral("Plan.docx"));
        QCOMPARE(DriveCache::safeName(QStringLiteral("Plan.DOCX"), QStringLiteral("docx")), QStringLiteral("Plan.DOCX"));
        const QString longName = QString(300, QLatin1Char('n')) + QStringLiteral(".xlsx");
        const QString cut = DriveCache::safeName(longName);
        QVERIFY(cut.toUtf8().size() <= 120);
        QVERIFY(cut.endsWith(QStringLiteral(".xlsx")));
        // The sidecar's own name can never be a document name.
        QVERIFY(!DriveCache::safeName(QStringLiteral(".binding.json")).startsWith(QLatin1Char('.')));
    }

    void aBindingIsFoundAgainByItsPath()
    {
        QTemporaryDir dir;
        DriveCache cache(dir.filePath(QStringLiteral("drive")));
        const QString path = makeEntry(cache, QStringLiteral("acc"), QStringLiteral("F1"), QStringLiteral("Plan.docx"), 10,
                                       QDateTime::currentDateTimeUtc());
        const auto b = cache.bindingFor(path);
        QVERIFY(b.has_value());
        QCOMPARE(b->fileId, QStringLiteral("F1"));
        QCOMPARE(b->version, QStringLiteral("3"));
        QVERIFY(cache.isInCache(path));
        QVERIFY(!b->isNew());
        // Other files: none.
        QFile other(dir.filePath(QStringLiteral("elsewhere.docx")));
        other.open(QIODevice::WriteOnly);
        other.close();
        QVERIFY(!cache.bindingFor(other.fileName()).has_value());
        // A different file sitting in the entry's directory is not the bound one.
        QFile stray(QFileInfo(path).absolutePath() + QStringLiteral("/Other.docx"));
        stray.open(QIODevice::WriteOnly);
        stray.close();
        QVERIFY(!cache.bindingFor(stray.fileName()).has_value());
        // A corrupt sidecar is no binding, not a crash.
        QFile sidecar(QFileInfo(path).absolutePath() + QStringLiteral("/binding.json"));
        sidecar.open(QIODevice::WriteOnly | QIODevice::Truncate);
        sidecar.write("{not json");
        sidecar.close();
        QVERIFY(!cache.bindingFor(path).has_value());
    }

    void stagingIsPromotedOnceTheUploadGaveAnId()
    {
        QTemporaryDir dir;
        DriveCache cache(dir.filePath(QStringLiteral("drive")));
        const QString staged = cache.stagingPath(QStringLiteral("acc"), QStringLiteral("New.docx"));
        QFile f(staged);
        f.open(QIODevice::WriteOnly);
        f.write("bytes");
        f.close();
        DriveBinding b;
        b.accountId = QStringLiteral("acc");
        b.name = QStringLiteral("New.docx");
        b.path = staged;
        QVERIFY(cache.writeBinding(b));
        QVERIFY(cache.bindingFor(staged)->isNew());

        b.fileId = QStringLiteral("NEWID");
        const QString moved = cache.promoteStaging(b, staged);
        QVERIFY(!moved.isEmpty());
        QVERIFY(moved.contains(QStringLiteral("/NEWID/")));
        QVERIFY(!QFile::exists(staged));
        QCOMPARE(cache.bindingFor(moved)->fileId, QStringLiteral("NEWID"));
        QVERIFY(!QDir(QFileInfo(staged).absolutePath()).exists());
    }

    void pruneDropsOldAndOversizedEntriesButNeverProtectedOnes()
    {
        QTemporaryDir dir;
        DriveCache cache(dir.filePath(QStringLiteral("drive")));
        const QDateTime now = QDateTime::currentDateTimeUtc();
        const QString old = makeEntry(cache, QStringLiteral("acc"), QStringLiteral("OLD"), QStringLiteral("old.docx"), 100, now.addDays(-45));
        const QString oldOpen = makeEntry(cache, QStringLiteral("acc"), QStringLiteral("OPEN"), QStringLiteral("open.docx"), 100, now.addDays(-90));
        const QString a = makeEntry(cache, QStringLiteral("acc"), QStringLiteral("A"), QStringLiteral("a.docx"), 1000, now.addDays(-5));
        const QString b = makeEntry(cache, QStringLiteral("acc"), QStringLiteral("B"), QStringLiteral("b.docx"), 1000, now.addDays(-3));
        const QString c = makeEntry(cache, QStringLiteral("acc"), QStringLiteral("C"), QStringLiteral("c.docx"), 1000, now.addDays(-2));
        const QString fresh = makeEntry(cache, QStringLiteral("acc"), QStringLiteral("FRESH"), QStringLiteral("fresh.docx"), 5000, now.addSecs(-60));

        // Age: only the old unprotected entry goes (budget is ample).
        auto report = cache.prune({oldOpen}, now, 1'000'000, 30);
        QCOMPARE(report.removed, 1);
        QVERIFY(!QFile::exists(old));
        QVERIFY(QFile::exists(oldOpen));   // protected: a window has it open

        // Size: over budget removes the least recently used first; the
        // protected one and the one used a minute ago (grace) stay.
        report = cache.prune({oldOpen}, now, 2000, 30);
        QVERIFY(!QFile::exists(a));
        QVERIFY(!QFile::exists(b));
        QVERIFY(QFile::exists(oldOpen));
        QVERIFY(QFile::exists(fresh));
        QVERIFY(report.removed >= 2);

        // Nothing protected may be removed, whatever the budget.
        const QString c2 = makeEntry(cache, QStringLiteral("acc"), QStringLiteral("C2"), QStringLiteral("c2.docx"), 1000, now.addDays(-2));
        report = cache.prune({oldOpen, fresh, c2}, now, 1, 0);
        QVERIFY(QFile::exists(oldOpen));
        QVERIFY(QFile::exists(fresh));
        QVERIFY(QFile::exists(c2));
        QVERIFY(report.bytesKept > 0);
    }

    void touchRefreshesTheLruTime()
    {
        QTemporaryDir dir;
        DriveCache cache(dir.filePath(QStringLiteral("drive")));
        const QDateTime now = QDateTime::currentDateTimeUtc();
        const QString p = makeEntry(cache, QStringLiteral("acc"), QStringLiteral("T"), QStringLiteral("t.docx"), 10, now.addDays(-60));
        cache.touch(p);
        const auto report = cache.prune({}, now, 1'000'000, 30);
        QCOMPARE(report.removed, 0);
        QVERIFY(QFile::exists(p));
    }

    void ooxmlTypeTable()
    {
        QCOMPARE(exportMimeFor(kDocMime), kDocxMime);
        QCOMPARE(exportMimeFor(kSheetMime), kXlsxMime);
        QCOMPARE(exportMimeFor(kSlidesMime), kPptxMime);
        QVERIFY(exportMimeFor(QStringLiteral("application/vnd.google-apps.form")).isEmpty());
        QCOMPARE(nativeMimeFor(kXlsxMime), kSheetMime);
        QCOMPARE(suffixForMime(kPptxMime), QStringLiteral("pptx"));
        QCOMPARE(mimeForFileName(QStringLiteral("a.DOCX")), kDocxMime);
    }
};

QTEST_GUILESS_MAIN(TestCloudCache)
#include "tst_cloud_cache.moc"
