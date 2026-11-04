// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_test_support.h"
#include "calc_m78_support.h"
#include "qindacalc/src/calc_edit_access.h"
#include "qindacalc/src/calc_edit_ranges.h"
#include "qindacalc/src/calc_windows_identity.h"
#include <QFutureWatcher>
#include <QSemaphore>
#include <QTimer>
#include <QUndoStack>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace App = QindaOffice::Apps::QindaCalc;
namespace {
const QString user = QStringLiteral("S-1-5-21-1-2-3-1001"), group = QStringLiteral("S-1-5-21-1-2-3-513");
App::WindowsIdentityResult identity() { return {{{user, group, QStringLiteral("S-1-1-0"), QStringLiteral("S-1-5-11")}, {}, {}}, user, {}}; }
void install(App::SpreadsheetDocument &doc, const QString &descriptor)
{
    Calc::ProtectedRange range;
    range.name = QStringLiteral("Regional inputs"); range.areas = {{{1, 0}, {3, 1}}}; range.securityDescriptor = descriptor;
    range.sourceXml = QByteArrayLiteral("<protectedRange xmlns='http://schemas.openxmlformats.org/spreadsheetml/2006/main'><securityDescriptor>opaque child, not authority</securityDescriptor></protectedRange>");
    Calc::setProtectedRangePassword(&range, QStringLiteral("secret"));
    doc.editWorkbook(QStringLiteral("Define range"), [&](Calc::Workbook &book, qint32 *) { book.sheetAt(0).setProtectedRanges({range}); return QString(); }, false);
}
}
class CalcRangePermissionsUiTest : public QObject {
    Q_OBJECT
private slots:
    void winbindProtocolUsesUidAndCompleteToken()
    {
        QStringList calls;
        const App::WindowsIdentityQuery query = [&](const QStringList &args) -> App::WindowsIdentityReply {
            calls += args;
            if (args == QStringList{QStringLiteral("--uid-to-sid=1234")}) return {true, user.toLatin1() + '\n'};
            if (args == QStringList{QStringLiteral("--sid-to-uid=") + user}) return {true, QByteArrayLiteral("1234\n")};
            if (args == QStringList{QStringLiteral("--user-sids=") + user}) return {true, user.toLatin1() + '\n' + group.toLatin1() + '\n'};
            return {};
        };
        const auto result = App::queryWindowsIdentity(1234, query);
        QVERIFY(result.error.isEmpty()); QCOMPARE(result.userSid, user); QVERIFY(result.identity.enabled.contains(group));
        QVERIFY(result.identity.enabled.contains(QStringLiteral("S-1-1-0")));
        QCOMPARE(calls.size(), 3);
        for (const auto &output : {QByteArray(), group.toLatin1(), user.toLatin1() + "\nnot a SID", QByteArrayLiteral("S-1-22-1-1234")}) {
            const auto bad = App::queryWindowsIdentity(1234, [&](const QStringList &args) -> App::WindowsIdentityReply {
                if (args.first().startsWith(QLatin1String("--user-sids="))) return {true, output};
                return query(args);
            });
            QVERIFY(!bad.error.isEmpty()); QVERIFY(bad.identity.enabled.isEmpty());
        }
        QVERIFY(!App::queryWindowsIdentity(1234, [](const QStringList &) { return App::WindowsIdentityReply{}; }).error.isEmpty());
        QVERIFY(!App::queryWindowsIdentity(1234, [&](const QStringList &) { return App::WindowsIdentityReply{true, QByteArrayLiteral("S-1-22-1-1234")}; }).error.isEmpty());
        const auto sid = App::resolveWindowsPrincipal(QStringLiteral("DOMAIN\\Alice"), [&](const QStringList &args) {
            calls += args; return App::WindowsIdentityReply{true, user.toLatin1() + " SID_USER (1)\n"};
        });
        QCOMPARE(sid, user); QCOMPARE(calls.last(), QStringLiteral("--name-to-sid=DOMAIN\\Alice"));
        QCOMPARE(App::resolveWindowsPrincipal(user, {}), user); // literal SID needs no domain service
        QVERIFY(App::resolveWindowsPrincipal(QStringLiteral("Bad\nName"), {}).isEmpty());
        QVERIFY(App::resolveWindowsPrincipal(QStringLiteral("Deleted"), [&](const QStringList &) { return App::WindowsIdentityReply{true, user.toLatin1() + " SID_DELETED (6)"}; }).isEmpty());
        QCOMPARE(App::windowsPrincipalName(user, [&](const QStringList &args) {
            calls += args; return App::WindowsIdentityReply{true, QByteArrayLiteral("DOMAIN\\Alice Smith 1\n")};
        }), QStringLiteral("DOMAIN\\Alice Smith"));
        QCOMPARE(calls.last(), QStringLiteral("--sid-to-name=") + user);
        QVERIFY(App::windowsPrincipalName(user, [](const QStringList &) { return App::WindowsIdentityReply{true, QByteArrayLiteral("Deleted 6\n")}; }).isEmpty());
    }
    void domainAccessIsIndependentOfPasswordsAndRecovery()
    {
        App::SpreadsheetDocument doc;
        install(doc, QStringLiteral("O:WDG:WDD:(A;;CC;;;") + group + QLatin1Char(')'));
        Calc::SheetProtection p; doc.protectSheet(p, {});
        auto *access = doc.editAccess(); auto *account = access->windowsIdentity();
        int lookups = 0; account->setLookup([&] { ++lookups; return identity(); });
        access->setPrompt([](qint32, Calc::CellAddr, const QList<int> &) { return false; });
        const auto snapshot = doc.recoverySnapshot(); const auto steps = doc.undoStack()->count();
        QVERIFY(access->authorize(0, {{1, 0}, {3, 1}}).isEmpty()); QCOMPARE(lookups, 1);
        QVERIFY(access->identityAllows(0, 0)); QVERIFY(access->canEdit(0, {{1, 0}, {3, 1}}));
        QVERIFY(doc.workbook()->isCellLocked(0, {1, 0}));
        QCOMPARE(doc.recoverySnapshot(), snapshot); QCOMPARE(doc.undoStack()->count(), steps);
        access->relock(); QVERIFY(access->canEdit(0, {{1, 0}, {1, 0}})); // password relock does not revoke an account's legitimate permission
        doc.applyInput({1, 0}, QStringLiteral("23")); QCOMPARE(doc.workbook()->cellValue(0, 1, 0), Calc::Value(23.0));
        account->setLookup([] { return App::WindowsIdentityResult{{{user}, {}, {}}, user, {}}; });
        QVERIFY(!access->canEdit(0, {{1, 0}, {1, 0}}));
        QVERIFY(!access->authorize(0, {{1, 0}, {1, 0}}).isEmpty());
        doc.applyInput({1, 0}, QStringLiteral("Denied")); QCOMPARE(doc.workbook()->cellValue(0, 1, 0), Calc::Value(23.0));
        const auto key = Calc::protectedRangeAccessKey(doc.workbook()->sheetAt(0).protectedRanges().first());
        QVERIFY(access->unlock(0, key, QStringLiteral("secret")).isEmpty());
        QVERIFY(access->canEdit(0, {{1, 0}, {1, 0}}));
        App::SpreadsheetDocument recovered; QString why;
        QVERIFY2(recovered.loadRecovery(snapshot, &why), qPrintable(why));
        QVERIFY(!recovered.editAccess()->canEdit(0, {{1, 0}, {1, 0}}));
        QVERIFY(!recovered.editAccess()->windowsIdentity()->valid());
    }
    void denyAndOpaqueChildRulesStillPermitPasswordFallback()
    {
        for (const auto &sddl : {QString(), QStringLiteral("D:(D;;CC;;;") + group + QStringLiteral(")(A;;CC;;;") + user + QLatin1Char(')'),
             QStringLiteral("D:(XA;;CC;;;WD;(@User.foo==1))")}) {
            App::SpreadsheetDocument doc; install(doc, sddl); Calc::SheetProtection p; doc.protectSheet(p, {});
            auto *access = doc.editAccess(); access->windowsIdentity()->setLookup([] { return identity(); });
            access->windowsIdentity()->refresh(true);
            QVERIFY(!access->identityAllows(0, 0)); QVERIFY(!access->canEdit(0, {{1, 0}, {1, 0}}));
            access->setPrompt([&](qint32 s, Calc::CellAddr, const QList<int> &candidates) {
                return access->unlock(s, Calc::protectedRangeAccessKey(doc.workbook()->sheetAt(s).protectedRanges().at(candidates.first())), QStringLiteral("secret")).isEmpty();
            });
            doc.applyInput({1, 0}, QStringLiteral("42")); QCOMPARE(doc.workbook()->cellValue(0, 1, 0), Calc::Value(42.0));
        }
    }
    void failedLookupAndStaleCompletionNeverGrantAccess()
    {
        App::SpreadsheetDocument doc; install(doc, QStringLiteral("D:(A;;CC;;;WD)"));
        Calc::SheetProtection p; doc.protectSheet(p, {});
        auto *access = doc.editAccess(); auto *account = access->windowsIdentity();
        int count = 0;
        account->setLookup([&] { ++count; return App::WindowsIdentityResult{{}, {}, QStringLiteral("Unavailable")}; });
        QVERIFY(!access->authorize(0, {{1, 0}, {1, 0}}).isEmpty());
        QVERIFY(!access->authorize(0, {{1, 0}, {1, 0}}).isEmpty()); QCOMPARE(count, 1); // bounded negative cache
        QSemaphore entered, release;
        account->setLookup([&] { entered.release(); release.acquire(); return identity(); });
        account->refresh(); QVERIFY(entered.tryAcquire(1, 5000));
        account->reset(); release.release();
        QTRY_VERIFY(account->findChildren<QFutureWatcherBase *>().isEmpty());
        QVERIFY(!account->valid()); QVERIFY(!access->canEdit(0, {{1, 0}, {1, 0}}));
        QSemaphore afterOutsideEdit;
        account->setLookup([&] { afterOutsideEdit.acquire(); return identity(); });
        QTimer::singleShot(0, &doc, [&] {
            doc.editWorkbook(QStringLiteral("Outside edit"), [](Calc::Workbook &book, qint32 *) { book.setCellInput(0, {0, 5}, QStringLiteral("Outside")); return QString(); }, false);
            afterOutsideEdit.release();
        });
        QVERIFY(!access->authorize(0, {{1, 0}, {1, 0}}).isEmpty());
        QCOMPARE(doc.workbook()->cellValue(0, 0, 5), Calc::Value(QStringLiteral("Outside")));
        QCOMPARE(doc.workbook()->cellValue(0, 1, 0), Calc::Value());
    }
    void cachedAccountExpiresWithoutChangingTheWorkbook()
    {
        App::SpreadsheetDocument doc; install(doc, QStringLiteral("D:(A;;CC;;;WD)"));
        Calc::SheetProtection p; doc.protectSheet(p, {});
        auto *access = doc.editAccess(); auto *account = access->windowsIdentity();
        account->setLookup([] { return identity(); }); account->refresh(true);
        const auto before = doc.recoverySnapshot();
        QVERIFY(access->canEdit(0, {{1, 0}, {1, 0}}));
        QSignalSpy changes(access, &App::CalcEditAccess::changed);
        QTRY_VERIFY_WITH_TIMEOUT(!account->valid() && changes.count() > 0, 35000);
        QVERIFY(!access->canEdit(0, {{1, 0}, {1, 0}}));
        QCOMPARE(doc.recoverySnapshot(), before);
    }
    void changedGroupMembershipCancelsTheWholePendingInputBatch()
    {
        App::SpreadsheetDocument doc; install(doc, QStringLiteral("D:(A;;CC;;;") + group + QLatin1Char(')'));
        doc.editWorkbook(QStringLiteral("Add manual range"), [](Calc::Workbook &book, qint32 *) {
            auto ranges = book.sheetAt(0).protectedRanges();
            Calc::ProtectedRange range; range.name = QStringLiteral("Manual"); range.areas = {{{1, 4}, {1, 4}}};
            Calc::setProtectedRangePassword(&range, QStringLiteral("manual")); ranges.append(range); book.sheetAt(0).setProtectedRanges(ranges); return QString();
        }, false);
        Calc::SheetProtection p; doc.protectSheet(p, {});
        auto *access = doc.editAccess(); auto *account = access->windowsIdentity();
        account->setLookup([] { return identity(); }); account->refresh(true);
        access->setPrompt([&](qint32 s, Calc::CellAddr, const QList<int> &candidates) {
            account->setLookup([] { return App::WindowsIdentityResult{{{user}, {}, {}}, user, {}}; }); account->refresh(true);
            return access->unlock(s, Calc::protectedRangeAccessKey(doc.workbook()->sheetAt(s).protectedRanges().at(candidates.first())), QStringLiteral("manual")).isEmpty();
        });
        doc.applyInputs({{{1, 0}, QStringLiteral("First")}, {{1, 4}, QStringLiteral("Second")}}, QStringLiteral("Protected batch"));
        QCOMPARE(doc.workbook()->cellValue(0, 1, 0), Calc::Value()); QCOMPARE(doc.workbook()->cellValue(0, 1, 4), Calc::Value());
        QVERIFY(!access->canEdit(0, {{1, 0}, {1, 0}}));
    }
    void permissionDraftsAreUndoableAndCancelledEditsStayOutOfTheWorkbook()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); install(*scene.doc, QStringLiteral("O:WDG:WDD:(A;;CC;;;") + user + QLatin1Char(')'));
        auto *manager = scene.host.review()->editRanges();
        const auto command = [&](const char *id, const QVariantMap &draft = {}) { return manager->runCommand(QString::fromLatin1(id), draft); };
        const auto original = scene.doc->workbook()->sheetAt(0).protectedRanges().first();
        manager->begin(); QVERIFY(command(ActionId::kCalcEditRangeModify).isEmpty());
        QVERIFY(command(ActionId::kCalcEditRangePermissions).isEmpty());
        QVERIFY(command(ActionId::kCalcEditRangePermissionDeny, {{QStringLiteral("principal"), group}}).isEmpty());
        QVERIFY(command(ActionId::kCalcEditRangePermissionsCancel).isEmpty());
        QVERIFY(command(ActionId::kCalcEditRangePermissions).isEmpty());
        QCOMPARE(manager->permissionState().value(QStringLiteral("entries")).toList().size(), 1);
        QVERIFY(command(ActionId::kCalcEditRangePermissionDeny, {{QStringLiteral("principal"), group}}).isEmpty());
        QVERIFY(command(ActionId::kCalcEditRangePermissionsAccept).isEmpty());
        QCOMPARE(scene.doc->workbook()->sheetAt(0).protectedRanges().first(), original);
        QVERIFY(command(ActionId::kCalcEditRangeSave, {{QStringLiteral("title"), original.name}, {QStringLiteral("refs"), QStringLiteral("=$A$2:$B$4")}, {QStringLiteral("passwordMode"), QStringLiteral("keep")}}).isEmpty());
        const auto changed = scene.doc->workbook()->sheetAt(0).protectedRanges().first();
        QCOMPARE(changed.securityDescriptor, QStringLiteral("O:WDG:WDD:(D;;CC;;;") + group + QStringLiteral(")(A;;CC;;;") + user + QLatin1Char(')'));
        QCOMPARE(changed.sourceXml, original.sourceXml); // unsupported child is retained and is not an authentication source
        scene.doc->undoStack()->undo(); QCOMPARE(scene.doc->workbook()->sheetAt(0).protectedRanges().first(), original);
        scene.doc->undoStack()->redo(); QCOMPARE(scene.doc->workbook()->sheetAt(0).protectedRanges().first(), changed);
        QVERIFY(command(ActionId::kCalcEditRangesRefresh).isEmpty());
        QVERIFY(command(ActionId::kCalcEditRangeModify).isEmpty());
        QVERIFY(command(ActionId::kCalcEditRangePermissions).isEmpty());
        QSignalSpy resolved(manager, &App::CalcEditRanges::principalResolved);
        QVERIFY(command(ActionId::kCalcEditRangePermissionResolve, {{QStringLiteral("principal"), QStringLiteral("AU")}}).isEmpty());
        QVERIFY(command(ActionId::kCalcEditRangePermissionsCancel).isEmpty());
        QTRY_VERIFY(manager->findChildren<QFutureWatcherBase *>().isEmpty());
        QCOMPARE(resolved.count(), 0);
    }
    void permissionDialogPixels_data()
    {
        QTest::addColumn<int>("width"); QTest::addColumn<QString>("preset");
        for (const auto &theme : {QStringLiteral("sloom-dark"), QStringLiteral("sloom-light")}) for (int width : {1280, 520})
            QTest::newRow(qPrintable(theme + QString::number(width))) << width << theme;
    }
    void permissionDialogPixels()
    {
        QFETCH(int, width); QFETCH(QString, preset);
        Scene scene(QSize(width, 900)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        auto *theme = scene.engine.singletonInstance<QObject *>(QStringLiteral("QindaTK"), QStringLiteral("Theme")); bool applied = false;
        QVERIFY(QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied), Q_ARG(QString, preset))); QVERIFY(applied);
        install(*scene.doc, QStringLiteral("O:WDG:WDD:(A;;CC;;;") + user + QLatin1Char(')'));
        auto *manager = scene.host.review()->editRanges(); manager->begin();
        QVERIFY(dialogOpened(scene, "editRangesDialog"));
        QVERIFY(manager->runCommand(QString::fromLatin1(ActionId::kCalcEditRangeModify)).isEmpty());
        QVERIFY(manager->runCommand(QString::fromLatin1(ActionId::kCalcEditRangePermissions)).isEmpty());
        QVERIFY(dialogOpened(scene, "editRangePermissionsDialog"));
        QVERIFY(setText(scene, "editRangePermissionPrincipal", group));
        auto *allow = scene.item(QStringLiteral("editRangePermissionAllow")); QVERIFY(allow && allow->isEnabled() && allow->isVisible());
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, allow->mapToScene(QPointF(allow->width()/2, allow->height()/2)).toPoint());
        QTRY_COMPARE(manager->permissionState().value(QStringLiteral("entries")).toList().size(), 2);
        grab(scene, QStringLiteral("M111-range-permissions-%1-%2").arg(preset).arg(width));
        QVERIFY(setText(scene, "editRangePermissionPrincipal", QStringLiteral("not a SID")));
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, allow->mapToScene(QPointF(allow->width()/2, allow->height()/2)).toPoint());
        QVERIFY(!manager->permissionState().value(QStringLiteral("error")).toString().isEmpty());
        grab(scene, QStringLiteral("M111-range-permissions-error-%1-%2").arg(preset).arg(width));
        QTest::keyClick(scene.window, Qt::Key_Escape);
        QVERIFY(dialogClosed(scene, "editRangePermissionsDialog"));
        QVERIFY(!manager->permissionState().value(QStringLiteral("pending")).toBool());
        QCOMPARE(Calc::rangePermissionList(scene.doc->workbook()->sheetAt(0).protectedRanges().first().securityDescriptor).entries.size(), 1);
    }
};
CALC_TEST_MAIN(CalcRangePermissionsUiTest)
#include "tst_calc_range_permissions_ui.moc"
