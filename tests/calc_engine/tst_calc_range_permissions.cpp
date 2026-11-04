// SPDX-License-Identifier: GPL-3.0-or-later
#include "range_permissions.h"
#include <QtTest>
using namespace QindaOffice::Calc;
namespace {
const QString user = QStringLiteral("S-1-5-21-2328606873-448790680-2149751550-1003");
const QString group = QStringLiteral("S-1-5-21-2328606873-448790680-2149751550-513");
QString ace(const QString &type, const QString &sid, const QString &rights = QStringLiteral("CC"))
{ return QStringLiteral("(%1;;%2;;;%3)").arg(type, rights, sid); }
RangePermissionResult access(const QString &sddl, const RangeIdentity &identity = {{user, group}, {}, {}})
{ return rangePermissionAccess(sddl, identity); }
}
class CalcRangePermissionsTest : public QObject {
    Q_OBJECT
private slots:
    void excelDescriptorAndOrderedAccess()
    {
        // Excel interoperability fixture: LibreOffice sc/qa/unit/data/xlsx/
        // enhanced-protection.xlsx uses precisely these O:WDG:WD + CC forms.
        QCOMPARE(access(QStringLiteral("O:WDG:WDD:") + ace(QStringLiteral("A"), user)), RangePermissionResult::Allowed);
        QCOMPARE(access(QStringLiteral("O:WDG:WDD:") + ace(QStringLiteral("D"), user)), RangePermissionResult::Denied);
        QCOMPARE(access(QStringLiteral("D:") + ace(QStringLiteral("A"), group)), RangePermissionResult::Allowed);
        const auto allow = ace(QStringLiteral("A"), user), deny = ace(QStringLiteral("D"), group);
        QCOMPARE(access(QStringLiteral("D:") + allow + deny), RangePermissionResult::Allowed);
        QCOMPARE(access(QStringLiteral("D:") + deny + allow), RangePermissionResult::Denied);
        QCOMPARE(access(QStringLiteral("D:") + ace(QStringLiteral("A"), user, QStringLiteral("0x00000001"))), RangePermissionResult::Allowed);
        QCOMPARE(access(QStringLiteral("D:") + ace(QStringLiteral("OA"), user)), RangePermissionResult::Allowed);
        QCOMPARE(access(QStringLiteral("D:") + ace(QStringLiteral("A"), user, QStringLiteral("RPWP"))), RangePermissionResult::Denied);
        QCOMPARE(access(QStringLiteral("D:") + ace(QStringLiteral("A"), user, QStringLiteral("CCRPWP"))), RangePermissionResult::Allowed);
    }
    void tokenAttributesAndRestrictingSets()
    {
        const RangeIdentity identity{{user}, {group}, {}};
        QCOMPARE(access(QStringLiteral("D:") + ace(QStringLiteral("A"), group), identity), RangePermissionResult::Denied);
        QCOMPARE(access(QStringLiteral("D:") + ace(QStringLiteral("D"), group) + ace(QStringLiteral("A"), user), identity), RangePermissionResult::Denied);
        const auto sddl = QStringLiteral("D:") + ace(QStringLiteral("A"), user) + ace(QStringLiteral("A"), group);
        QCOMPARE(access(sddl, {{user}, {}, {{group}}}), RangePermissionResult::Allowed);
        QCOMPARE(access(sddl, {{user}, {}, {{QStringLiteral("S-1-5-32-545")}}}), RangePermissionResult::Denied);
        QCOMPARE(access(QStringLiteral("D:(A;IO;CC;;;") + user + QStringLiteral(")")), RangePermissionResult::Denied);
        QCOMPARE(access(QStringLiteral("D:(A;CIID;CC;;;") + user + QStringLiteral(")")), RangePermissionResult::Allowed);
    }
    void emptyNullAndUnsupportedDescriptors()
    {
        QCOMPARE(access({}), RangePermissionResult::NoDescriptor);
        QCOMPARE(access(QStringLiteral("D:")), RangePermissionResult::Denied);
        QCOMPARE(access(QStringLiteral("O:WDG:WD")), RangePermissionResult::Allowed);
        QCOMPARE(access(QStringLiteral("D:NO_ACCESS_CONTROL")), RangePermissionResult::Allowed);
        QCOMPARE(access(QStringLiteral("D:NO_ACCESS_CONTROL"), {}), RangePermissionResult::Denied);
        for (const auto &sddl : {
            QStringLiteral("D:(A;;CC;;;") + user, QStringLiteral("D:(A;;CC;;;") + user + QStringLiteral("))"),
            QStringLiteral("D:(A;;CC;;;DA)"), QStringLiteral("D:(A;;GA;;;WD)"), QStringLiteral("D:(A;;GW;;;WD)"),
            QStringLiteral("D:(XA;;CC;;;WD;(@User.foo==1))"), QStringLiteral("D:(OA;;CC;some-guid;;WD)"),
            QStringLiteral("D:(A;XX;CC;;;WD)"), QStringLiteral("D:(A;;0x100000000;;;WD)"),
            QStringLiteral("D:(A;;0x10000001;;;WD)"), QStringLiteral("D:(A;;0x+1;;;WD)"),
            QStringLiteral("D:NO_ACCESS_CONTROLNO_ACCESS_CONTROL"), QStringLiteral("D:PP(A;;CC;;;WD)"),
            QStringLiteral("D:NO_ACCESS_CONTROL(A;;CC;;;WD)"), QStringLiteral("D:(A;;CC;;;WD)D:"),
            QStringLiteral("O:garbageD:(A;;CC;;;WD)"), QStringLiteral("D:(A;;CC;;;WD)S:(ML;;NW;;;S-1-16-12288)")})
            QCOMPARE(access(sddl), RangePermissionResult::Unsupported);
    }
    void sidValidationAndAliases()
    {
        QCOMPARE(rangePermissionSid(QStringLiteral("WD")), QStringLiteral("S-1-1-0"));
        QCOMPARE(rangePermissionSid(QStringLiteral("AU")), QStringLiteral("S-1-5-11"));
        QCOMPARE(rangePermissionSid(user), user);
        QCOMPARE(rangePermissionSid(QStringLiteral("S-1-005-00021-12")), QStringLiteral("S-1-5-21-12"));
        for (const auto &sid : {QStringLiteral("DA"), QStringLiteral("DOMAIN\\user"), QStringLiteral("S-2-5-21-1"),
             QStringLiteral("S-1-5-4294967296"), QStringLiteral("S-1-5-+1"), QStringLiteral("S-1-5-"), QStringLiteral("S-1-281474976710656-1")})
            QVERIFY(rangePermissionSid(sid).isEmpty());
    }
    void editingPreservesOtherComponentsAndOrder()
    {
        QString sddl = QStringLiteral("O:WDG:WDD:PAI") + ace(QStringLiteral("A"), user) + ace(QStringLiteral("D"), group)
            + QStringLiteral("S:(AU;SA;CC;;;WD)");
        const auto original = sddl;
        const auto everyone = QStringLiteral("S-1-1-0");
        QVERIFY(setRangePermission(&sddl, everyone, false).isEmpty());
        QCOMPARE(sddl, original.left(original.indexOf(QStringLiteral("S:"))) + ace(QStringLiteral("A"), everyone) + QStringLiteral("S:(AU;SA;CC;;;WD)"));
        QVERIFY(setRangePermission(&sddl, everyone, std::nullopt).isEmpty()); QCOMPARE(sddl, original);
        QVERIFY(setRangePermission(&sddl, group, true).isEmpty());
        QVERIFY(sddl.startsWith(QStringLiteral("O:WDG:WDD:PAI") + ace(QStringLiteral("D"), group)));
        QString fresh;
        QVERIFY(setRangePermission(&fresh, user, false).isEmpty());
        QVERIFY(setRangePermission(&fresh, group, true).isEmpty());
        QCOMPARE(fresh, QStringLiteral("D:") + ace(QStringLiteral("D"), group) + ace(QStringLiteral("A"), user));
        const auto entries = rangePermissionList(fresh);
        QVERIFY(entries.problem.isEmpty()); QCOMPARE(entries.entries.size(), 2); QVERIFY(entries.entries.first().deny);
        for (const auto &opaque : {QStringLiteral("D:(XA;;CC;;;WD;(@User.foo==1))"), QStringLiteral("D:(A;;CCRP;;;WD)"), QStringLiteral("D:NO_ACCESS_CONTROL")}) {
            QString copy = opaque; QVERIFY(!setRangePermission(&copy, user, false).isEmpty()); QCOMPARE(copy, opaque);
        }
    }
};
QTEST_GUILESS_MAIN(CalcRangePermissionsTest)
#include "tst_calc_range_permissions.moc"
