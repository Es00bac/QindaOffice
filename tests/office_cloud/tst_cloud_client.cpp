// SPDX-License-Identifier: GPL-3.0-or-later
// DriveClient against the local fake Drive server (D-114): listing, paging
// and query escaping, download streaming and its cap, export, multipart and
// resumable upload, update (binary and native), the 401 retry, and every
// error mapping. A message handler greps the whole run for the tokens.

#include "drive_harness.h"

#include <QFile>
#include <QTest>

using namespace QindaOffice::Cloud;
using namespace QindaOffice::Cloud::Test;

namespace {

QStringList capturedLog;
QtMessageHandler previousHandler = nullptr;

void captureMessage(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    capturedLog.append(message);
    if (previousHandler) previousHandler(type, context, message);
}

QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

bool writeFile(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
}

QByteArray pattern(qsizetype size)
{
    QByteArray b(size, 0);
    for (qsizetype i = 0; i < size; ++i) b[i] = char((i * 31 + i / 251) & 0xff);
    return b;
}

} // namespace

class TestCloudClient : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { previousHandler = qInstallMessageHandler(captureMessage); }
    void cleanupTestCase()
    {
        qInstallMessageHandler(previousHandler);
        // AGENT-GUARD: nothing the client logged may contain a token.
        for (const QString &line : std::as_const(capturedLog)) {
            QVERIFY2(!line.contains(QStringLiteral("AT-drive-")), "an access token reached the log");
            QVERIFY2(!line.contains(FakeDriveServer::kRefreshToken), "a refresh token reached the log");
        }
    }

    void listsMyDriveFoldersFirstAndPages()
    {
        DriveHarness h;
        const QString folder = h.server.addFolder(QStringLiteral("Reports"));
        for (int i = 0; i < 250; ++i)
            h.server.addFile(QStringLiteral("file%1.docx").arg(i, 3, 10, QLatin1Char('0')), kDocxMime, "x");
        DriveListQuery q;   // My Drive
        auto page = h.list(q);
        QVERIFY2(page.status.ok(), qPrintable(page.status.message));
        QCOMPARE(page.page.files.size(), 100);
        QCOMPARE(page.page.files.first().id, folder);   // folders first
        QVERIFY(page.page.files.first().isFolder());
        QVERIFY(!page.page.nextPageToken.isEmpty());
        QCOMPARE(page.page.files.at(1).parentId, QStringLiteral("root"));
        QVERIFY(page.page.files.at(1).size == 1);
        QVERIFY(!page.page.files.at(1).version.isEmpty());
        QVERIFY(!page.page.files.at(1).headRevisionId.isEmpty());
        int total = page.page.files.size();
        QString token = page.page.nextPageToken;
        while (!token.isEmpty()) {
            page = h.list(q, token);
            QVERIFY(page.status.ok());
            total += page.page.files.size();
            token = page.page.nextPageToken;
        }
        QCOMPARE(total, 251);
        // The request carried the contract's parameters.
        const LoggedRequest r = h.server.requestsTo(QStringLiteral("/drive/v3/files"), "GET").first();
        QVERIFY(r.query.contains(QStringLiteral("supportsAllDrives=true")));
        QVERIFY(r.query.contains(QStringLiteral("includeItemsFromAllDrives=true")));
        QVERIFY(r.query.contains(QStringLiteral("'root' in parents and trashed=false")));
        QVERIFY(r.query.contains(QStringLiteral("nextPageToken,files(id,name,mimeType,modifiedTime,size,parents,version,headRevisionId,capabilities/canEdit,ownedByMe)")));
    }

    void placesFolderAndSearchQueries()
    {
        DriveHarness h;
        const QString folder = h.server.addFolder(QStringLiteral("Taxes"));
        h.server.addFile(QStringLiteral("inside.docx"), kDocxMime, "x", folder);
        const QString shared = h.server.addFile(QStringLiteral("theirs.docx"), kDocxMime, "x");
        h.server.file(shared)->shared = true;
        const QString star = h.server.addFile(QStringLiteral("fav.xlsx"), kXlsxMime, "x");
        h.server.file(star)->starred = true;

        DriveListQuery q;
        q.folderId = folder;
        QCOMPARE(h.list(q).page.files.size(), 1);
        q = {};
        q.place = DrivePlace::SharedWithMe;
        auto r = h.list(q);
        QCOMPARE(r.page.files.size(), 1);
        QVERIFY(!r.page.files.first().ownedByMe);
        q.place = DrivePlace::Starred;
        QCOMPARE(h.list(q).page.files.first().name, QStringLiteral("fav.xlsx"));
        q.place = DrivePlace::Recent;
        r = h.list(q);
        QVERIFY(r.status.ok());
        for (const DriveFile &f : r.page.files) QVERIFY(!f.isFolder());
        QVERIFY(h.server.requestsTo(QStringLiteral("/files"), "GET").last().query.contains(QStringLiteral("recency desc")));

        // Search escapes quotes and backslashes (Drive's q string syntax).
        QCOMPARE(DriveClient::quoted(QStringLiteral("it's a \\ test")), QStringLiteral("'it\\'s a \\\\ test'"));
        h.server.addFile(QStringLiteral("Bob's budget.xlsx"), kXlsxMime, "x");
        q = {};
        q.search = QStringLiteral("Bob's");
        r = h.list(q);
        QVERIFY2(r.status.ok(), qPrintable(r.status.message));
        QCOMPARE(r.page.files.size(), 1);
        const QString sent = h.server.requestsTo(QStringLiteral("/files"), "GET").last().query;
        QVERIFY(sent.contains(QStringLiteral("name contains 'Bob\\'s'")));
        QVERIFY(sent.contains(QStringLiteral("trashed=false")));
        // An injection attempt stays inside the string literal.
        q.search = QStringLiteral("x' or name contains '");
        QVERIFY(DriveClient::queryFor(q).contains(QStringLiteral("'x\\' or name contains \\''")));
    }

    void downloadStreamsToAFileAndHonoursTheCap()
    {
        DriveHarness h;
        const QByteArray body = pattern(3 * 1024 * 1024 + 17);
        const QString id = h.server.addFile(QStringLiteral("big.docx"), kDocxMime, body);
        const QString dest = h.dir.filePath(QStringLiteral("out/big.docx"));
        QDir().mkpath(h.dir.filePath(QStringLiteral("out")));
        const DriveStatus ok = h.download(id, dest);
        QVERIFY2(ok.ok(), qPrintable(ok.message));
        QCOMPARE(readAll(dest), body);
        QVERIFY(!QFile::exists(dest + QStringLiteral(".part")));

        // Over the cap: refused, nothing left behind, an existing file kept.
        h.client()->setMaxTransfer(1024 * 1024);
        const QString dest2 = h.dir.filePath(QStringLiteral("out/small.docx"));
        QVERIFY(writeFile(dest2, "old"));
        const DriveStatus big = h.download(id, dest2);
        QCOMPARE(big.kind, DriveStatus::Kind::TooLarge);
        QCOMPARE(readAll(dest2), QByteArray("old"));
        QVERIFY(!QFile::exists(dest2 + QStringLiteral(".part")));
    }

    void downloadFollowsAHttpRedirectWithoutLeakingTheToken()
    {
        DriveHarness h;
        h.server.redirectDownloads = true;
        const QString id = h.server.addFile(QStringLiteral("r.docx"), kDocxMime, "redirected");
        const QString dest = h.dir.filePath(QStringLiteral("r.docx"));
        QVERIFY(h.download(id, dest).ok());
        QCOMPARE(readAll(dest), QByteArray("redirected"));
        QCOMPARE(h.server.requestsTo(QStringLiteral("/dl/")).size(), 1);
    }

    void exportTurnsNativeFilesIntoOoxmlAndReportsTheGoogleLimit()
    {
        DriveHarness h;
        const QString doc = h.server.addNative(QStringLiteral("Plan"), kDocMime, "DOCX-BYTES");
        const QString dest = h.dir.filePath(QStringLiteral("Plan.docx"));
        DriveStatus st;
        bool done = false;
        h.client()->exportFile(doc, kDocxMime, dest, [&](const DriveStatus &s) { st = s; done = true; });
        DriveHarness::waitFor(done);
        QVERIFY2(st.ok(), qPrintable(st.message));
        QCOMPARE(readAll(dest), QByteArray("DOCX-BYTES"));
        QVERIFY(h.server.requestsTo(QStringLiteral("/export")).first().query.contains(kDocxMime));

        h.server.exportLimit = 4;   // Google's ~10 MB, shrunk
        done = false;
        h.client()->exportFile(doc, kDocxMime, dest + QStringLiteral("2"), [&](const DriveStatus &s) { st = s; done = true; });
        DriveHarness::waitFor(done);
        QCOMPARE(st.kind, DriveStatus::Kind::ExportTooLarge);
        QVERIFY(st.message.contains(QStringLiteral("10 MB")));
        QVERIFY(!QFile::exists(dest + QStringLiteral("2")));
    }

    void smallFilesUploadMultipartAndLargeOnesResumable()
    {
        DriveHarness h;
        const QString local = h.dir.filePath(QStringLiteral("up.docx"));
        UploadSpec spec;
        spec.name = QStringLiteral("Quarterly \"Q3\" report.docx");
        spec.parents = {QStringLiteral("root")};
        spec.contentMime = kDocxMime;
        spec.localPath = local;

        QVERIFY(writeFile(local, pattern(10000)));
        auto created = h.upload(spec);
        QVERIFY2(created.status.ok(), qPrintable(created.status.message));
        QCOMPARE(created.file.name, spec.name);
        QCOMPARE(h.server.file(created.file.id)->bytes, pattern(10000));
        QVERIFY(h.server.requestsTo(QStringLiteral("/upload/"), "POST").first().query.contains(QStringLiteral("uploadType=multipart")));

        // Update the same file: PATCH, version moves.
        QVERIFY(writeFile(local, pattern(12000)));
        spec.fileId = created.file.id;
        const auto updated = h.upload(spec);
        QVERIFY2(updated.status.ok(), qPrintable(updated.status.message));
        QCOMPARE(h.server.file(created.file.id)->bytes, pattern(12000));
        QVERIFY(updated.file.version != created.file.version);
        QCOMPARE(h.server.requestsTo(QStringLiteral("/upload/drive/v3/files/"), "PATCH").size(), 1);

        // Above the multipart limit: resumable, in Content-Range chunks.
        const QByteArray big = pattern(3 * 256 * 1024 + 99);
        QVERIFY(writeFile(local, big));
        spec.fileId.clear();
        spec.name = QStringLiteral("big.docx");
        spec.multipartLimit = 100 * 1024;
        spec.chunkSize = 256 * 1024;
        h.server.log.clear();
        const auto resumable = h.upload(spec);
        QVERIFY2(resumable.status.ok(), qPrintable(resumable.status.message));
        QCOMPARE(h.server.file(resumable.file.id)->bytes, big);
        const auto puts = h.server.requestsTo(QStringLiteral("/upload/session/"), "PUT");
        QCOMPARE(puts.size(), 4);
        QCOMPARE(puts.first().contentRange, QByteArray("bytes 0-262143/786531"));
        QVERIFY(h.server.requestsTo(QStringLiteral("/upload/drive/v3/files"), "POST").first().query.contains(QStringLiteral("uploadType=resumable")));
        // A resumable update.
        spec.fileId = resumable.file.id;
        QVERIFY(h.upload(spec).status.ok());
        QCOMPARE(h.server.requestsTo(QStringLiteral("/upload/drive/v3/files/"), "PATCH").size(), 1);   // log was cleared above
    }

    void aNativeFileTakesOoxmlOrRefusesIt()
    {
        DriveHarness h;
        const QString doc = h.server.addNative(QStringLiteral("Plan"), kDocMime, "OLD");
        const QString local = h.dir.filePath(QStringLiteral("Plan.docx"));
        QVERIFY(writeFile(local, "NEW-DOCX"));
        UploadSpec spec;
        spec.fileId = doc;
        spec.contentMime = kDocxMime;
        spec.targetMime = kDocMime;   // converts on update
        spec.localPath = local;
        auto r = h.upload(spec);
        QVERIFY2(r.status.ok(), qPrintable(r.status.message));
        QCOMPARE(h.server.file(doc)->exportBytes, QByteArray("NEW-DOCX"));
        QCOMPARE(h.server.file(doc)->mime, kDocMime);

        h.server.nativeUpdate = FakeDriveServer::NativeUpdate::Refuse;
        r = h.upload(spec);
        QCOMPARE(r.status.kind, DriveStatus::Kind::Forbidden);
        QCOMPARE(r.status.reason, QStringLiteral("cannotModifyContent"));
        QCOMPARE(h.server.file(doc)->exportBytes, QByteArray("NEW-DOCX"));   // untouched

        // The fallback: a new Word file beside it.
        UploadSpec copy;
        copy.name = QStringLiteral("Plan.docx");
        copy.parents = {QStringLiteral("root")};
        copy.contentMime = kDocxMime;
        copy.localPath = local;
        r = h.upload(copy);
        QVERIFY(r.status.ok());
        QCOMPARE(h.server.file(r.file.id)->mime, kDocxMime);
        // And a conversion on create.
        copy.targetMime = kSheetMime;
        copy.contentMime = kXlsxMime;
        copy.name = QStringLiteral("Sheet");
        r = h.upload(copy);
        QCOMPARE(r.file.mimeType, kSheetMime);
    }

    void a401RefreshesTheTokenOnceAndRetries()
    {
        DriveHarness h;
        const QString id = h.server.addFile(QStringLiteral("a.docx"), kDocxMime, "x");
        QVERIFY(h.get(id).status.ok());
        QCOMPARE(h.server.tokenGrants, 1);
        h.server.revokeAccessToken();   // the cached token is now stale
        const auto r = h.get(id);
        QVERIFY2(r.status.ok(), qPrintable(r.status.message));
        QCOMPARE(h.server.tokenGrants, 2);
        // A 401 that persists is reported after exactly one retry.
        h.server.failNext(QStringLiteral("/files/"), 401, R"({"error":{"code":401,"message":"nope"}})", 2);
        const auto bad = h.get(id);
        QCOMPARE(bad.status.kind, DriveStatus::Kind::SignInRequired);
        QCOMPARE(h.server.tokenGrants, 3);
    }

    void errorsMapToTheStatesTheDialogExplains()
    {
        DriveHarness h;
        const QString id = h.server.addFile(QStringLiteral("a.docx"), kDocxMime, "x");
        const auto fail = [&](int status, const char *json) {
            h.server.failNext(QStringLiteral("/files/"), status, json);
            return h.get(id).status;
        };
        DriveStatus s = fail(403, R"({"error":{"code":403,"message":"m","errors":[{"reason":"insufficientPermissions"}]}})");
        QCOMPARE(s.kind, DriveStatus::Kind::ConsentRequired);
        s = fail(403, R"({"error":{"code":403,"message":"m","details":[{"reason":"ACCESS_TOKEN_SCOPE_INSUFFICIENT"}]}})");
        QCOMPARE(s.kind, DriveStatus::Kind::ConsentRequired);
        s = fail(403, R"({"error":{"code":403,"message":"m","errors":[{"reason":"rateLimitExceeded"}]}})");
        QCOMPARE(s.kind, DriveStatus::Kind::Offline);
        QVERIFY(s.retryable);
        s = fail(429, R"({"error":{"code":429,"message":"slow down"}})");
        QVERIFY(s.retryable);
        s = fail(503, "{}");
        QCOMPARE(s.kind, DriveStatus::Kind::Offline);
        s = fail(403, R"({"error":{"code":403,"message":"The user does not have permission","errors":[{"reason":"forbidden"}]}})");
        QCOMPARE(s.kind, DriveStatus::Kind::Forbidden);
        QVERIFY(s.message.contains(QStringLiteral("does not have permission")));
        s = fail(404, R"({"error":{"code":404,"message":"File not found"}})");
        QCOMPARE(s.kind, DriveStatus::Kind::NotFound);
        QVERIFY(s.message.contains(QStringLiteral("no longer exists")));
        // A real 404 from the store, too.
        QCOMPARE(h.get(QStringLiteral("nope")).status.kind, DriveStatus::Kind::NotFound);
    }

    void aDeadServerIsOfflineAndRetryable()
    {
        DriveHarness h;
        const QString id = h.server.addFile(QStringLiteral("a.docx"), kDocxMime, "x");
        QVERIFY(h.get(id).status.ok());   // token cached
        h.server.close();
        const auto r = h.get(id);
        QCOMPARE(r.status.kind, DriveStatus::Kind::Offline);
        QVERIFY(r.status.retryable);
    }

    void cancelStopsATransfer()
    {
        DriveHarness h;
        const QString id = h.server.addFile(QStringLiteral("a.docx"), kDocxMime, pattern(1024 * 1024));
        DriveStatus st;
        bool done = false;
        auto *job = h.client()->download(id, h.dir.filePath(QStringLiteral("c.docx")), [&](const DriveStatus &s) {
            st = s;
            done = true;
        });
        job->cancel();
        DriveHarness::waitFor(done);
        QVERIFY(done);
        QCOMPARE(st.kind, DriveStatus::Kind::Cancelled);
        QVERIFY(!QFile::exists(h.dir.filePath(QStringLiteral("c.docx"))));
    }

    void nothingIsSentToANonLoopbackPlainHttpHost()
    {
        DriveHarness h;
        h.client()->setEndpoints(QUrl(QStringLiteral("http://example.invalid/drive/v3")), QUrl(QStringLiteral("http://example.invalid/upload")));
        const auto r = h.get(QStringLiteral("x"));
        QCOMPARE(r.status.kind, DriveStatus::Kind::Failed);
        QVERIFY(r.status.message.contains(QStringLiteral("https"), Qt::CaseInsensitive)
                || r.status.message.contains(QStringLiteral("loopback"), Qt::CaseInsensitive));
    }

    void uploadOfAMissingOrHugeFileIsRefusedBeforeTheNetwork()
    {
        DriveHarness h;
        UploadSpec spec;
        spec.name = QStringLiteral("x.docx");
        spec.contentMime = kDocxMime;
        spec.localPath = h.dir.filePath(QStringLiteral("missing.docx"));
        auto r = h.upload(spec);
        QCOMPARE(r.status.kind, DriveStatus::Kind::DiskError);
        QVERIFY(writeFile(spec.localPath, pattern(5000)));
        h.client()->setMaxTransfer(1000);
        r = h.upload(spec);
        QCOMPARE(r.status.kind, DriveStatus::Kind::TooLarge);
        QVERIFY(h.server.requestsTo(QStringLiteral("/upload/")).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestCloudClient)
#include "tst_cloud_client.moc"
