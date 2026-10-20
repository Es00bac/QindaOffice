// SPDX-License-Identifier: GPL-3.0-or-later
// Google Drive Open / Save through the real DocumentHost (D-114) against the
// local fake Drive server: open a Drive file into the cache, edit, Save
// uploads it; the conflict, failure, native-file and detach paths; the
// dialog model's notices. No QML window is needed - the host and its
// DriveBrowser are the contract the window renders.

#include "drive_flow_support.h"
#include "standard_actions.h"

#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QGuiApplication>
#include <QSignalSpy>
#include <QtTest>

using namespace QindaOffice::Quick;
using namespace QindaOffice::Cloud;
using namespace QindaOffice::Cloud::Test;
using namespace QindaOffice::Quick::Test;

class DriveFlowTest final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { qputenv("QQO_MAIL_SECRET_BACKEND", "memory"); }

    void theCommandsOpenTheDialogInTheRightMode()
    {
        DriveHarness h;
        TextHost host;
        host.setDriveHub(&h.hub);
        QVERIFY(host.action(QString::fromLatin1(ActionId::kFileOpenFromDrive))->isEnabled());
        QVERIFY(host.action(QString::fromLatin1(ActionId::kFileSaveToDrive))->isEnabled());
        QSignalSpy dialog(&host, &DocumentHost::driveDialogRequested);
        host.action(QString::fromLatin1(ActionId::kFileOpenFromDrive))->trigger();
        QCOMPARE(dialog.count(), 1);
        QCOMPARE(host.driveBrowser()->mode(), QStringLiteral("open"));
        QCOMPARE(host.driveBrowser()->filters().first(), QStringLiteral("Documents (*.txt *.docx)"));
        host.action(QString::fromLatin1(ActionId::kFileSaveToDrive))->trigger();
        QCOMPARE(dialog.count(), 2);
        QCOMPARE(host.driveBrowser()->mode(), QStringLiteral("save"));
        QCOMPARE(host.driveBrowser()->suggestedName(), host.stub()->displayTitle() + QStringLiteral(".txt"));
    }

    void openEditSaveUploads()
    {
        DriveHarness h;
        const QString folder = h.server.addFolder(QStringLiteral("Work"));
        h.server.addFile(QStringLiteral("notes.txt"), QStringLiteral("text/plain"), "hello", folder);
        h.server.addFile(QStringLiteral("photo.png"), QStringLiteral("image/png"), "png");
        TextHost host;
        host.setDriveHub(&h.hub);

        host.driveBrowser()->begin(QStringLiteral("open"), host.openNameFilters());
        QTRY_VERIFY_WITH_TIMEOUT(!host.driveBrowser()->busy() && !host.driveBrowser()->items().isEmpty(), 10000);
        QVERIFY(rowNamed(host.driveBrowser(), QStringLiteral("photo.png")) < 0);   // not an openable type
        host.driveBrowser()->activate(rowNamed(host.driveBrowser(), QStringLiteral("Work")));
        QTRY_VERIFY_WITH_TIMEOUT(rowNamed(host.driveBrowser(), QStringLiteral("notes.txt")) >= 0, 10000);
        QCOMPARE(host.driveBrowser()->breadcrumb().size(), 2);
        QSignalSpy ready(host.driveBrowser(), &DriveBrowser::fileReady);
        host.driveBrowser()->activate(rowNamed(host.driveBrowser(), QStringLiteral("notes.txt")));
        QVERIFY(ready.wait(10000));
        const QString path = ready.at(0).at(0).toString();
        QVERIFY(path.contains(h.dir.path()));
        QVERIFY(host.loadPath(path));

        QVERIFY(host.driveBinding() != nullptr);
        QCOMPARE(host.driveBinding()->name, QStringLiteral("notes.txt"));
        QCOMPARE(host.stub()->text, QStringLiteral("hello"));
        QCOMPARE(host.title(), QStringLiteral("notes.txt (Google Drive)"));
        const QString version = host.driveBinding()->version;

        host.stub()->edit(QStringLiteral("hello, edited"));
        QSignalSpy saved(&host, &DocumentHost::saveFinished);
        host.save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 1, 10000);
        QVERIFY(saved.at(0).at(0).toBool());
        const FakeFile *f = h.server.file(h.server.findByName(QStringLiteral("notes.txt")));
        QCOMPARE(f->bytes, QByteArray("hello, edited"));
        QVERIFY(host.driveBinding()->version != version);
        QCOMPARE(host.driveBinding()->version, QString::number(f->version));
        QVERIFY(!host.driveUnsynced());
        QVERIFY(!host.isDirty());
        QCOMPARE(bytesOf(path), QByteArray("hello, edited"));
        // The sidecar followed the version.
        QCOMPARE(h.hub.cache().bindingFor(path)->version, QString::number(f->version));
        QVERIFY(!h.hub.cache().bindingFor(path)->pendingUpload);
        // A repeat Save with nothing new still round-trips cleanly.
        host.save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 2, 10000);
        QVERIFY(saved.at(1).at(0).toBool());
    }

    void aChangedDriveFileAsksOverwriteCopyOrCancel()
    {
        DriveHarness h;
        const QString id = h.server.addFile(QStringLiteral("notes.txt"), QStringLiteral("text/plain"), "v1");
        TextHost host;
        host.setDriveHub(&h.hub);
        const QString path = openFromDrive(host, QStringLiteral("notes.txt"));
        QVERIFY(!path.isEmpty());
        h.server.editRemotely(id, "someone else's v2");
        host.stub()->edit(QStringLiteral("my v2"));
        QSignalSpy conflict(&host, &DocumentHost::driveConflictRequested);
        QSignalSpy saved(&host, &DocumentHost::saveFinished);

        // Cancel: local copy kept, Drive untouched, still unsynced.
        host.save();
        QTRY_COMPARE_WITH_TIMEOUT(conflict.count(), 1, 10000);
        QCOMPARE(saved.count(), 0);   // the question is pending
        host.resolveDriveConflict(QStringLiteral("cancel"));
        QCOMPARE(saved.count(), 1);
        QVERIFY(!saved.at(0).at(0).toBool());
        QCOMPARE(h.server.file(id)->bytes, QByteArray("someone else's v2"));
        QVERIFY(host.driveUnsynced());
        QVERIFY(host.isDirty());
        QCOMPARE(bytesOf(path), QByteArray("my v2"));
        QVERIFY(h.hub.cache().bindingFor(path)->pendingUpload);

        // Save a copy: a NEW file in the same folder; the document moves to it.
        host.save();
        QTRY_COMPARE_WITH_TIMEOUT(conflict.count(), 2, 10000);
        host.resolveDriveConflict(QStringLiteral("copy"));
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 2, 10000);
        QVERIFY(saved.at(1).at(0).toBool());
        QCOMPARE(h.server.file(id)->bytes, QByteArray("someone else's v2"));   // theirs is intact
        const QString copyId = h.server.findByName(QStringLiteral("notes (copy).txt"));
        QVERIFY(!copyId.isEmpty());
        QCOMPARE(h.server.file(copyId)->bytes, QByteArray("my v2"));
        QCOMPARE(host.driveBinding()->fileId, copyId);
        QVERIFY(host.document()->canonicalPath().contains(copyId));
        QVERIFY(!host.isDirty());

        // Overwrite: on a fresh conflict, mine replaces theirs.
        h.server.editRemotely(copyId, "remote again");
        host.stub()->edit(QStringLiteral("mine again"));
        host.save();
        QTRY_COMPARE_WITH_TIMEOUT(conflict.count(), 3, 10000);
        host.resolveDriveConflict(QStringLiteral("overwrite"));
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 3, 10000);
        QCOMPARE(h.server.file(copyId)->bytes, QByteArray("mine again"));
        QVERIFY(!host.isDirty());
    }

    void aFailedUploadKeepsTheLocalCopyAndOffersRetry()
    {
        DriveHarness h;
        const QString id = h.server.addFile(QStringLiteral("notes.txt"), QStringLiteral("text/plain"), "v1");
        TextHost host;
        host.setDriveHub(&h.hub);
        const QString path = openFromDrive(host, QStringLiteral("notes.txt"));
        QVERIFY(!path.isEmpty());
        host.stub()->edit(QStringLiteral("v2"));

        h.server.failNext(QStringLiteral("/upload/"), 503, "{}");
        QSignalSpy failure(&host, &DocumentHost::driveFailureRequested);
        QSignalSpy saved(&host, &DocumentHost::saveFinished);
        host.save();
        QTRY_COMPARE_WITH_TIMEOUT(failure.count(), 1, 10000);
        QVERIFY(!saved.at(0).at(0).toBool());
        QVERIFY(failure.at(0).at(1).toString().contains(QStringLiteral("saved on this computer")));
        QCOMPARE(failure.at(0).at(2).toString(), QStringLiteral("Retry"));
        QCOMPARE(bytesOf(path), QByteArray("v2"));
        QCOMPARE(h.server.file(id)->bytes, QByteArray("v1"));
        QVERIFY(host.driveUnsynced());
        // Closing would lose the Drive copy: the host asks first.
        QSignalSpy consent(&host, &DocumentHost::closeConsentRequested);
        QVERIFY(!host.requestClose());
        QCOMPARE(consent.count(), 1);

        host.resolveDriveFailure(true);
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 2, 10000);
        QVERIFY(saved.at(1).at(0).toBool());
        QCOMPARE(h.server.file(id)->bytes, QByteArray("v2"));
        QVERIFY(!host.driveUnsynced());
        QVERIFY(host.requestClose());
    }

    void anUnsentSaveIsNeverReplacedByAFreshDownload()
    {
        DriveHarness h;
        h.server.addFile(QStringLiteral("notes.txt"), QStringLiteral("text/plain"), "v1");
        QString path;
        {
            TextHost host;
            host.setDriveHub(&h.hub);
            path = openFromDrive(host, QStringLiteral("notes.txt"));
            host.stub()->edit(QStringLiteral("unsent work"));
            h.server.failNext(QStringLiteral("/upload/"), 503, "{}");
            QSignalSpy failure(&host, &DocumentHost::driveFailureRequested);
            host.save();
            QTRY_COMPARE_WITH_TIMEOUT(failure.count(), 1, 10000);
        }
        // A new window opens the same Drive file: it gets the saved copy back.
        TextHost again;
        again.setDriveHub(&h.hub);
        again.driveBrowser()->begin(QStringLiteral("open"), again.openNameFilters());
        QTRY_VERIFY_WITH_TIMEOUT(rowNamed(again.driveBrowser(), QStringLiteral("notes.txt")) >= 0, 10000);
        QSignalSpy ready(again.driveBrowser(), &DriveBrowser::fileReady);
        QSignalSpy note(again.driveBrowser(), &DriveBrowser::statusMessage);
        again.driveBrowser()->activate(rowNamed(again.driveBrowser(), QStringLiteral("notes.txt")));
        QVERIFY(!ready.isEmpty());   // answered at once: no download happens
        int downloads = 0;
        for (const LoggedRequest &r : h.server.log) downloads += r.query.contains(QStringLiteral("alt=media")) ? 1 : 0;
        QCOMPARE(downloads, 1);   // only the first window's
        QCOMPARE(bytesOf(path), QByteArray("unsent work"));
        QVERIFY(again.loadPath(path));
        QVERIFY(again.driveUnsynced());   // it still says: not in Drive yet
        QCOMPARE(again.stub()->text, QStringLiteral("unsent work"));
        QCOMPARE(note.count(), 1);
    }

    void saveToGoogleDriveCreatesAFileAndBindsTheDocument()
    {
        DriveHarness h;
        const QString folder = h.server.addFolder(QStringLiteral("Letters"));
        TextHost host;
        host.setDriveHub(&h.hub);
        host.stub()->edit(QStringLiteral("dear Ada"));

        host.action(QString::fromLatin1(ActionId::kFileSaveToDrive))->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(!host.driveBrowser()->busy() && !host.driveBrowser()->items().isEmpty(), 10000);
        QVERIFY(host.driveBrowser()->canSaveHere());   // My Drive root
        host.driveBrowser()->activate(rowNamed(host.driveBrowser(), QStringLiteral("Letters")));
        QTRY_VERIFY_WITH_TIMEOUT(!host.driveBrowser()->busy(), 10000);
        QSignalSpy saved(&host, &DocumentHost::saveFinished);
        host.driveBrowser()->confirmSave(QStringLiteral("ada-letter"));
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 1, 10000);
        QVERIFY(saved.at(0).at(0).toBool());

        const QString id = h.server.findByName(QStringLiteral("ada-letter.txt"));   // the app's save suffix was added
        QVERIFY(!id.isEmpty());
        QCOMPARE(h.server.file(id)->bytes, QByteArray("dear Ada"));
        QCOMPARE(h.server.file(id)->parent, folder);
        QCOMPARE(host.driveBinding()->fileId, id);
        QVERIFY(host.document()->canonicalPath().contains(QStringLiteral("/") + id + QStringLiteral("/")));
        QVERIFY(!host.document()->canonicalPath().contains(QStringLiteral("_new-")));
        QVERIFY(!host.isDirty());
        QCOMPARE(host.title(), QStringLiteral("ada-letter.txt (Google Drive)"));
        // The staging directory is gone.
        const QDir account(h.hub.cache().root() + QStringLiteral("/g-1"));
        for (const QString &entry : account.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) QVERIFY(!entry.startsWith(QStringLiteral("_new-")));

        // The next Save updates that file.
        host.stub()->edit(QStringLiteral("dear Ada, again"));
        host.save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 2, 10000);
        QCOMPARE(h.server.file(id)->bytes, QByteArray("dear Ada, again"));
        QCOMPARE(h.server.requestsTo(QStringLiteral("/upload/drive/v3/files"), "POST").size(), 1);
    }

    void aFailedFirstUploadRetriesAsACreateNotAnUpdate()
    {
        DriveHarness h;
        TextHost host;
        host.setDriveHub(&h.hub);
        host.stub()->edit(QStringLiteral("draft"));
        host.driveBrowser()->begin(QStringLiteral("save"), host.saveNameFilters(), QStringLiteral("draft.txt"));
        QTRY_VERIFY_WITH_TIMEOUT(!host.driveBrowser()->busy() && host.driveBrowser()->canSaveHere(), 10000);
        h.server.failNext(QStringLiteral("/upload/"), 503, "{}");
        QSignalSpy failure(&host, &DocumentHost::driveFailureRequested);
        host.driveBrowser()->confirmSave(QStringLiteral("draft.txt"));
        QTRY_COMPARE_WITH_TIMEOUT(failure.count(), 1, 10000);
        QVERIFY(host.driveUnsynced());
        QVERIFY(host.driveBinding()->isNew());
        QVERIFY(h.server.findByName(QStringLiteral("draft.txt")).isEmpty());
        QSignalSpy saved(&host, &DocumentHost::saveFinished);
        host.resolveDriveFailure(true);
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 1, 10000);
        QVERIFY(saved.at(0).at(0).toBool());
        QVERIFY(!h.server.findByName(QStringLiteral("draft.txt")).isEmpty());
        QVERIFY(!host.driveBinding()->isNew());
    }

    void googleDocsExportOnOpenAndConvertBackOnSave()
    {
        DriveHarness h;
        const QString id = h.server.addNative(QStringLiteral("Plan"), kDocMime, "native v1");
        TextHost host;
        host.setDriveHub(&h.hub);
        const QString path = openFromDrive(host, QStringLiteral("Plan"));
        QVERIFY2(!path.isEmpty(), "a Google Doc must be listed for an app that opens .docx");
        QVERIFY(path.endsWith(QStringLiteral("/Plan.docx")));
        QCOMPARE(host.stub()->text, QStringLiteral("native v1"));
        QVERIFY(host.driveBinding()->isNative());
        QCOMPARE(host.driveBinding()->googleType, kDocMime);
        QCOMPARE(host.title(), QStringLiteral("Plan (Google Drive)"));

        host.stub()->edit(QStringLiteral("native v2"));
        QSignalSpy saved(&host, &DocumentHost::saveFinished);
        host.save();
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 1, 10000);
        QVERIFY(saved.at(0).at(0).toBool());
        QCOMPARE(h.server.file(id)->exportBytes, QByteArray("native v2"));
        QCOMPARE(h.server.file(id)->mime, kDocMime);
        QVERIFY(host.driveBinding()->isNative());
    }

    void aRefusedNativeUpdateOffersANewWordFileInTheSameFolder()
    {
        DriveHarness h;
        h.server.nativeUpdate = FakeDriveServer::NativeUpdate::Refuse;
        const QString folder = h.server.addFolder(QStringLiteral("Plans"));
        const QString id = h.server.addNative(QStringLiteral("Plan"), kDocMime, "native v1", folder);
        TextHost host;
        host.setDriveHub(&h.hub);
        host.driveBrowser()->begin(QStringLiteral("open"), host.openNameFilters());
        QTRY_VERIFY_WITH_TIMEOUT(rowNamed(host.driveBrowser(), QStringLiteral("Plans")) >= 0, 10000);
        host.driveBrowser()->activate(rowNamed(host.driveBrowser(), QStringLiteral("Plans")));
        QTRY_VERIFY_WITH_TIMEOUT(rowNamed(host.driveBrowser(), QStringLiteral("Plan")) >= 0, 10000);
        QSignalSpy ready(host.driveBrowser(), &DriveBrowser::fileReady);
        host.driveBrowser()->activate(rowNamed(host.driveBrowser(), QStringLiteral("Plan")));
        QVERIFY(ready.wait(10000));
        QVERIFY(host.loadPath(ready.at(0).at(0).toString()));

        host.stub()->edit(QStringLiteral("native v2"));
        QSignalSpy fallback(&host, &DocumentHost::driveNativeFallbackRequested);
        QSignalSpy saved(&host, &DocumentHost::saveFinished);
        host.save();
        QTRY_COMPARE_WITH_TIMEOUT(fallback.count(), 1, 10000);
        QCOMPARE(fallback.at(0).at(1).toString(), QStringLiteral("Plan.docx"));
        QCOMPARE(h.server.file(id)->exportBytes, QByteArray("native v1"));   // the Google file is untouched

        host.resolveDriveNativeFallback(true);
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 1, 10000);
        QVERIFY(saved.at(0).at(0).toBool());
        const QString newId = h.server.findByName(QStringLiteral("Plan.docx"));
        QVERIFY(!newId.isEmpty());
        QCOMPARE(h.server.file(newId)->mime, kDocxMime);
        QCOMPARE(h.server.file(newId)->parent, folder);
        QCOMPARE(h.server.file(newId)->bytes, QByteArray("native v2"));
        QVERIFY(!host.driveBinding()->isNative());
        QCOMPARE(host.driveBinding()->fileId, newId);
        QVERIFY(!host.isDirty());
    }

    void saveAsToALocalPathLeavesDriveAlone()
    {
        DriveHarness h;
        const QString id = h.server.addFile(QStringLiteral("notes.txt"), QStringLiteral("text/plain"), "v1");
        TextHost host;
        host.setDriveHub(&h.hub);
        QVERIFY(!openFromDrive(host, QStringLiteral("notes.txt")).isEmpty());
        host.stub()->edit(QStringLiteral("local fork"));
        QTemporaryDir local;
        QSignalSpy saved(&host, &DocumentHost::saveFinished);
        host.saveAs();
        host.saveAsPathChosen(QUrl::fromLocalFile(local.filePath(QStringLiteral("fork.txt"))), QStringLiteral("Text (*.txt)"));
        QCOMPARE(saved.count(), 1);
        QVERIFY(saved.at(0).at(0).toBool());
        QVERIFY(host.driveBinding() == nullptr);
        QCOMPARE(h.server.file(id)->bytes, QByteArray("v1"));
        QCOMPARE(host.title(), QStringLiteral("fork.txt"));
        QVERIFY(h.server.requestsTo(QStringLiteral("/upload/")).isEmpty());
        QVERIFY(!host.isDirty());
    }

    void aWindowOpenedOnACachedPathFindsItsBindingAgain()
    {
        DriveHarness h;
        h.server.addFile(QStringLiteral("notes.txt"), QStringLiteral("text/plain"), "v1");
        QString path;
        {
            TextHost host;
            host.setDriveHub(&h.hub);
            path = openFromDrive(host, QStringLiteral("notes.txt"));
        }
        TextHost reopened;   // e.g. from Open Recent or a crash-recovery restore
        reopened.setDriveHub(&h.hub);
        QVERIFY(reopened.loadPath(path));
        QVERIFY(reopened.driveBinding() != nullptr);
        QCOMPARE(reopened.driveBinding()->fileId, h.server.findByName(QStringLiteral("notes.txt")));
        // A local file is not bound.
        QTemporaryDir local;
        QFile f(local.filePath(QStringLiteral("a.txt")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("x");
        f.close();
        TextHost plain;
        plain.setDriveHub(&h.hub);
        QVERIFY(plain.loadPath(f.fileName()));
        QVERIFY(plain.driveBinding() == nullptr);
    }

    void noticesExplainWhatToDo()
    {
        {   // no Google account with Drive
            DriveHarness h(true, false);
            TextHost host;
            host.setDriveHub(&h.hub);
            host.driveBrowser()->begin(QStringLiteral("open"), host.openNameFilters());
            QCOMPARE(host.driveBrowser()->notice().value(QStringLiteral("kind")).toString(), QStringLiteral("noAccounts"));
            QVERIFY(host.driveBrowser()->notice().value(QStringLiteral("text")).toString().contains(QStringLiteral("turned off")));
            QVERIFY(host.driveBrowser()->accounts().isEmpty());
        }
        {   // no accounts at all
            DriveHarness h;
            QFile::remove(h.accountsPath());
            TextHost host;
            host.setDriveHub(&h.hub);
            host.driveBrowser()->begin(QStringLiteral("open"), host.openNameFilters());
            QCOMPARE(host.driveBrowser()->notice().value(QStringLiteral("text")).toString(),
                     QStringLiteral("Add your Google account in QindaMail with Google Drive turned on."));
        }
        {   // signed out: a sign-in button, and it starts the browser flow
            DriveHarness h(false);
            TextHost host;
            host.setDriveHub(&h.hub);
            host.driveBrowser()->begin(QStringLiteral("open"), host.openNameFilters());
            QTRY_COMPARE_WITH_TIMEOUT(host.driveBrowser()->notice().value(QStringLiteral("kind")).toString(), QStringLiteral("signIn"), 10000);
            QCOMPARE(host.driveBrowser()->notice().value(QStringLiteral("action")).toString(), QStringLiteral("signIn"));
            host.driveBrowser()->runNoticeAction();
            QTRY_VERIFY_WITH_TIMEOUT(!h.openedAuthorizationUrl.isEmpty(), 10000);
            host.driveBrowser()->end();
            h.session()->cancelAuthorize();
        }
        {   // Drive not ticked on Google's page
            DriveHarness h;
            h.server.tokenScope = QStringLiteral("https://mail.google.com/ https://www.googleapis.com/auth/calendar");
            TextHost host;
            host.setDriveHub(&h.hub);
            host.driveBrowser()->begin(QStringLiteral("open"), host.openNameFilters());
            QTRY_COMPARE_WITH_TIMEOUT(host.driveBrowser()->notice().value(QStringLiteral("kind")).toString(), QStringLiteral("consent"), 10000);
            QCOMPARE(host.driveBrowser()->notice().value(QStringLiteral("actionLabel")).toString(), QStringLiteral("Sign in again"));
        }
        {   // unreachable
            DriveHarness h;
            h.server.close();
            TextHost host;
            host.setDriveHub(&h.hub);
            host.driveBrowser()->begin(QStringLiteral("open"), host.openNameFilters());
            QTRY_COMPARE_WITH_TIMEOUT(host.driveBrowser()->notice().value(QStringLiteral("kind")).toString(), QStringLiteral("offline"), 10000);
            QCOMPARE(host.driveBrowser()->notice().value(QStringLiteral("action")).toString(), QStringLiteral("retry"));
        }
    }

    void pagingSearchAndPlacesFeedTheList()
    {
        DriveHarness h;
        for (int i = 0; i < 130; ++i)
            h.server.addFile(QStringLiteral("doc%1.txt").arg(i, 3, 10, QLatin1Char('0')), QStringLiteral("text/plain"), "x");
        h.server.addFile(QStringLiteral("budget 2026.txt"), QStringLiteral("text/plain"), "x");
        for (int i = 0; i < 30; ++i) h.server.addFile(QStringLiteral("img%1.png").arg(i), QStringLiteral("image/png"), "x");
        TextHost host;
        host.setDriveHub(&h.hub);
        host.driveBrowser()->begin(QStringLiteral("open"), host.openNameFilters());
        QTRY_VERIFY_WITH_TIMEOUT(!host.driveBrowser()->busy() && host.driveBrowser()->items().size() >= 20, 10000);
        QVERIFY(host.driveBrowser()->hasMore() || host.driveBrowser()->items().size() >= 100);
        while (host.driveBrowser()->hasMore()) {
            host.driveBrowser()->loadMore();
            QTRY_VERIFY_WITH_TIMEOUT(!host.driveBrowser()->busy(), 10000);
        }
        QCOMPARE(host.driveBrowser()->items().size(), 131);   // the PNGs are filtered out
        host.driveBrowser()->setFilterIndex(1);               // All files
        QCOMPARE(host.driveBrowser()->items().size(), 161);
        host.driveBrowser()->setFilterIndex(0);
        host.driveBrowser()->search(QStringLiteral("budget"));
        QTRY_COMPARE_WITH_TIMEOUT(host.driveBrowser()->items().size(), 1, 10000);
        host.driveBrowser()->selectPlace(QStringLiteral("starred"));
        QTRY_VERIFY_WITH_TIMEOUT(!host.driveBrowser()->busy(), 10000);
        QCOMPARE(host.driveBrowser()->items().size(), 0);
        QVERIFY(!host.driveBrowser()->emptyText().isEmpty());
    }

    void noTokenReachesTheLog()
    {
        // The fixture's tokens are distinctive; a leak anywhere in this run
        // would also show in the harness's request log, never in a status.
        DriveHarness h;
        h.server.addFile(QStringLiteral("a.txt"), QStringLiteral("text/plain"), "x");
        TextHost host;
        host.setDriveHub(&h.hub);
        host.driveBrowser()->begin(QStringLiteral("open"), host.openNameFilters());
        QTRY_VERIFY_WITH_TIMEOUT(!host.driveBrowser()->items().isEmpty(), 10000);
        const QString dump = QString::fromLatin1(QJsonDocument::fromVariant(host.driveBrowser()->notice()).toJson())
            + host.statusMessage() + host.driveBrowser()->transferText();
        QVERIFY(!dump.contains(QStringLiteral("AT-drive-")));
    }
};

QTEST_MAIN(DriveFlowTest)
#include "tst_drive_flow.moc"
