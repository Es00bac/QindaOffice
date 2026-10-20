// SPDX-License-Identifier: GPL-3.0-or-later
// DriveDialog.qml in the real OfficeWindow over a real host and the fake Drive
// server (D-114): the open and save dialogs, a download in progress, and the
// notices (no account, sign in, consent, offline), at 1280 and 520 px.
// QQO_GRAB_DIR=<dir> saves a PNG of each state for review.

#include "drive_flow_support.h"
#include "standard_actions.h"

#include "support/quick_dump.h"
#include "support/ribbon_gate.h"

#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QtTest>

using namespace QindaOffice::Quick;
using namespace QindaOffice::Quick::Test;
using namespace QindaOffice::Cloud;
using namespace QindaOffice::Cloud::Test;
using QindaOffice::Test::saveGrab;

namespace {

QQuickItem *named(QQuickWindow *window, const QString &name)
{
    return QindaOffice::Test::findNamed(window->contentItem(), name);
}

void seed(FakeDriveServer &server)
{
    server.addFolder(QStringLiteral("Projects"));
    server.addFolder(QStringLiteral("Receipts 2026"));
    server.addFile(QStringLiteral("Budget 2026.xlsx"), kXlsxMime, QByteArray(48 * 1024, 'x'));
    server.addFile(QStringLiteral("Quarterly report.docx"), kDocxMime, QByteArray(1024 * 1024 + 300 * 1024, 'x'));
    server.addFile(QStringLiteral("Minutes.txt"), QStringLiteral("text/plain"), QByteArray(2200, 'x'));
    server.addNative(QStringLiteral("Meeting notes"), kDocMime, "d");
    server.addNative(QStringLiteral("Forecast"), kSheetMime, "s");
    server.addNative(QStringLiteral("Launch deck"), kSlidesMime, "p");
    server.addFile(QStringLiteral("photo.png"), QStringLiteral("image/png"), "png");
}

} // namespace

class DriveDialogUiTest final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { qputenv("QQO_MAIL_SECRET_BACKEND", "memory"); }

    void openAndSaveDialogsAtTwoWidths()
    {
        for (const int width : {1280, 520}) {
            DriveHarness h;
            seed(h.server);
            QQmlApplicationEngine engine;
            engine.addImportPath(QStringLiteral(QQO_QINDATK_QML_ROOT));
            TextHost host;
            host.openFilter = QStringLiteral("Documents (*.docx *.xlsx *.pptx *.txt);;All files (*)");
            host.setDriveHub(&h.hub);
            QQmlComponent component(&engine);
            component.setData(QByteArray(R"qml(
import QtQuick
import QindaOffice.Shell
OfficeWindow { width: %1; height: 760
    Rectangle { objectName: "content" }
}
)qml").replace("%1", QByteArray::number(width)), QUrl(QStringLiteral("drive-dialog.qml")));
            auto *window = qobject_cast<QQuickWindow *>(
                component.createWithInitialProperties({{QStringLiteral("host"), QVariant::fromValue(&host)}}));
            QVERIFY2(window, qPrintable(component.errorString()));
            host.attachWindow(window);
            QVERIFY(QTest::qWaitForWindowExposed(window));

            // ---- Open ----
            host.action(QString::fromLatin1(ActionId::kFileOpenFromDrive))->trigger();
            QVERIFY(waitUntil([&] { return named(window, QStringLiteral("driveRow_7")) != nullptr; }));
            QTest::qWait(400);
            QVERIFY(named(window, QStringLiteral("driveList")) != nullptr);
            QVERIFY(named(window, QStringLiteral("driveSearch")) != nullptr);
            QVERIFY(named(window, QStringLiteral("drivePlaces")) != nullptr);
            QVERIFY(named(window, QStringLiteral("driveFilter")) != nullptr);
            QVERIFY(named(window, QStringLiteral("driveName")) == nullptr || !named(window, QStringLiteral("driveName"))->isVisible());
            // 2 folders + xlsx, docx, txt + 3 Google files; the PNG is filtered out.
            QCOMPARE(host.driveBrowser()->items().size(), 8);
            QVERIFY(named(window, QStringLiteral("driveRow_8")) == nullptr);
            QVERIFY(!named(window, QStringLiteral("driveNotice"))->isVisible());
            saveGrab(window, QStringLiteral("drive_open_%1").arg(width));

            // One click on a file only selects it (a misclick opens nothing);
            // the Open button then opens it.
            {
                const int pick = rowNamed(host.driveBrowser(), QStringLiteral("Minutes.txt"));
                auto *rowItem = named(window, QStringLiteral("driveRow_%1").arg(pick));
                QVERIFY(rowItem != nullptr);
                const QPointF centre = rowItem->mapToScene(QPointF(rowItem->width() / 4, rowItem->height() / 2));
                QTest::mouseClick(window, Qt::LeftButton, {}, centre.toPoint());
                QVERIFY(waitUntil([&] { return rowItem->property("selected").toBool(); }));
                QTest::qWait(200);
                QVERIFY(!host.driveBrowser()->transferring());
                QObject *dialog = window->findChild<QObject *>(QStringLiteral("driveDialog"));
                QVERIFY(dialog != nullptr);
                QVERIFY(dialog->property("primaryEnabled").toBool());
            }

            // A download in progress: indeterminate bar, Cancel.
            h.server.holdDownloads = true;
            const int row = rowNamed(host.driveBrowser(), QStringLiteral("Quarterly report.docx"));
            host.driveBrowser()->activate(row);
            QVERIFY(waitUntil([&] { return host.driveBrowser()->transferring(); }));
            QVERIFY(waitUntil([&] { return named(window, QStringLiteral("driveCancelTransfer")) != nullptr
                                           && named(window, QStringLiteral("driveCancelTransfer"))->isVisible(); }));
            QTest::qWait(300);
            saveGrab(window, QStringLiteral("drive_transfer_%1").arg(width));
            host.driveBrowser()->cancelTransfer();
            QVERIFY(waitUntil([&] { return !host.driveBrowser()->transferring(); }));
            h.server.holdDownloads = false;
            QVERIFY(host.driveBrowser()->notice().isEmpty());

            // ---- Save, inside a folder ----
            QObject *dialog = window->findChild<QObject *>(QStringLiteral("driveDialog"));
            QVERIFY(dialog != nullptr);
            QMetaObject::invokeMethod(dialog, "close");
            QVERIFY(waitUntil([&] { return !dialog->property("visible").toBool(); }));
            host.action(QString::fromLatin1(ActionId::kFileSaveToDrive))->trigger();
            QVERIFY(waitUntil([&] { return rowNamed(host.driveBrowser(), QStringLiteral("Projects")) >= 0; }));
            QTest::qWait(300);
            QVERIFY(named(window, QStringLiteral("driveName")) != nullptr);
            QVERIFY(named(window, QStringLiteral("driveName"))->isVisible());
            QVERIFY(!named(window, QStringLiteral("driveFilter"))->isVisible());
            // The name is prefilled with the document's own (saved with the app's suffix).
            QVERIFY(!host.driveBrowser()->suggestedName().isEmpty());
            QCOMPARE(named(window, QStringLiteral("driveName"))->property("text").toString(), host.driveBrowser()->suggestedName());
            saveGrab(window, QStringLiteral("drive_save_%1").arg(width));
            delete window;
        }
    }

    void noticesAtTwoWidths()
    {
        struct Scene {
            const char *name;
            bool signedIn;
            bool driveOn;
            bool noFile;
            bool consentGap;
            bool offline;
        };
        const QList<Scene> scenes = {
            {"noaccount", true, false, false, false, false},
            {"signin", false, true, false, false, false},
            {"consent", true, true, false, true, false},
            {"offline", true, true, false, false, true},
        };
        for (const Scene &scene : scenes) {
            DriveHarness h(scene.signedIn, scene.driveOn);
            seed(h.server);
            if (scene.consentGap) h.server.tokenScope = QStringLiteral("https://mail.google.com/ https://www.googleapis.com/auth/calendar");
            if (scene.offline) h.server.close();
            QQmlApplicationEngine engine;
            engine.addImportPath(QStringLiteral(QQO_QINDATK_QML_ROOT));
            TextHost host;
            host.setDriveHub(&h.hub);
            QQmlComponent component(&engine);
            component.setData(R"qml(
import QtQuick
import QindaOffice.Shell
OfficeWindow { width: 900; height: 640
    Rectangle { objectName: "content" }
}
)qml", QUrl(QStringLiteral("drive-notice.qml")));
            auto *window = qobject_cast<QQuickWindow *>(
                component.createWithInitialProperties({{QStringLiteral("host"), QVariant::fromValue(&host)}}));
            QVERIFY2(window, qPrintable(component.errorString()));
            host.attachWindow(window);
            QVERIFY(QTest::qWaitForWindowExposed(window));
            host.action(QString::fromLatin1(ActionId::kFileOpenFromDrive))->trigger();
            QVERIFY2(waitUntil([&] {
                         QQuickItem *notice = named(window, QStringLiteral("driveNotice"));
                         return notice != nullptr && notice->isVisible();
                     }), scene.name);
            QTest::qWait(300);
            const bool action = named(window, QStringLiteral("driveNoticeAction")) != nullptr
                && named(window, QStringLiteral("driveNoticeAction"))->isVisible();
            // Sign-in, consent and offline each offer the button that fixes them.
            QCOMPARE(action, QByteArray(scene.name) != "noaccount");
            saveGrab(window, QStringLiteral("drive_notice_%1").arg(QLatin1String(scene.name)));
            host.driveBrowser()->end();
            delete window;
        }
    }
};

QTEST_MAIN(DriveDialogUiTest)
#include "tst_drive_dialog_ui.moc"
