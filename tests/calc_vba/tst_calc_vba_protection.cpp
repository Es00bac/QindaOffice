// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_vba_fixture.h"
#include "protected_range.h"
#include "range_permissions.h"
#include <QJsonDocument>
using namespace CalcVbaTest;
class CalcVbaProtectionTest : public QObject {
    Q_OBJECT
private slots:
    void collectionsNamesPasswordsAndLiveIdentity()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim ranges, r, alias, item\nSet ranges = ActiveSheet.Protection.AllowEditRanges\n"
            "Set r = ranges.Add(Title:=\"Inputs\", Range:=Range(\"A2:B4\"), Password:=\"old\")\n"
            "Set alias = ranges(\"inputs\")\nDebug.Print ranges.Count; r.Title; r.Range.Address\n"
            "r.Title = \"Renamed\"\nDebug.Print alias.Title; ranges.Item(Index:=1).Title\n"
            "r.ChangePassword Password:=\"new\"\nFor Each item In ranges\nDebug.Print item.Title\nNext\n"
            "ActiveSheet.Protect\nr.Unprotect Password:=\"new\"\nRange(\"A2\") = 42\n"
            "Debug.Print ActiveSheet.ProtectContents; Range(\"A2\").Locked\n"
            "On Error Resume Next\nRange(\"D2\") = 99\nDebug.Print Err.Number\nErr.Clear\n"
            "r.Title = \"Refused\"\nDebug.Print Err.Number\nOn Error GoTo 0\n"
            "ActiveSheet.Unprotect\nr.Delete\nranges.Add \"Renamed\", Range(\"D2\")\n"
            "On Error Resume Next\nDebug.Print alias.Title\nDebug.Print Err.Number\nOn Error GoTo 0\n"
            "Debug.Print ranges(1).Range.Address"))));
        const auto out = f.run();
        QCOMPARE(out, (QStringList{QStringLiteral(" 1 Inputs$A$2:$B$4"), QStringLiteral("RenamedRenamed"), QStringLiteral("Renamed"),
            QStringLiteral("TrueTrue"), QStringLiteral(" 1004 "), QStringLiteral(" 1004 "), QStringLiteral(" 424 "), QStringLiteral("$D$2")}));
        QCOMPARE(f.cell(1, 0), Calc::Value(42.0)); QCOMPARE(f.cell(1, 3), Calc::Value()); QCOMPARE(f.changes, 1);
        QVERIFY(f.wb.sheetAt(0).protectedRanges().first().identity != QUuid());
    }
    void userListsResolveNamesAndKeepAliases()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim r, u, alias, p\nSet r = ActiveSheet.Protection.AllowEditRanges.Add(\"Inputs\", Range(\"A1\"), \"secret\")\n"
            "Set u = r.Users.Add(Name:=\"S-1-5-21-1-2-3-1001\", AllowEdit:=True)\nSet alias = r.Users(1)\n"
            "Debug.Print r.Users.Count; u.Name; u.AllowEdit\n"
            "u.AllowEdit = False\nDebug.Print alias.AllowEdit\nu.Name = \"S-1-5-21-1-2-3-1002\"\nDebug.Print alias.Name\n"
            "r.Users.Add \"AU\", True\nFor Each p In r.Users\nDebug.Print p.AllowEdit\nNext\n"
            "u.Delete\nr.Users.Add \"S-1-5-21-1-2-3-1002\", True\n"
            "On Error Resume Next\nDebug.Print alias.Name\nDebug.Print Err.Number\nOn Error GoTo 0\n"
            "r.Users.DeleteAll\nDebug.Print r.Users.Count"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral(" 1 S-1-5-21-1-2-3-1001True"), QStringLiteral("False"),
            QStringLiteral("S-1-5-21-1-2-3-1002"), QStringLiteral("False"), QStringLiteral("True"), QStringLiteral(" 424 "), QStringLiteral(" 0 ")}));
        QVERIFY(Calc::rangePermissionList(f.wb.sheetAt(0).protectedRanges().first().securityDescriptor).entries.isEmpty());
        QCOMPARE(f.changes, 1);
    }
    void wrongOmittedAndChangedPasswordsNeverPersistSessionAccess()
    {
        Fixture f;
        f.inputs = {QStringLiteral("secret")};
        QVERIFY(f.load(QStringLiteral(
            "Sub Main()\nDim r\nSet r = ActiveSheet.Protection.AllowEditRanges.Add(\"Inputs\", Range(\"A1\"), \"secret\")\n"
            "ActiveSheet.Protect\nOn Error Resume Next\nr.Unprotect \"wrong\"\nDebug.Print Err.Number\nErr.Clear\n"
            "Range(\"A1\") = 1\nDebug.Print Err.Number\nOn Error GoTo 0\n"
            "r.Unprotect\nRange(\"A1\") = 2\nEnd Sub\n"
            "Sub Cycle()\nActiveSheet.Unprotect\nActiveSheet.Protect\nRange(\"A1\") = 3\nEnd Sub\n")));
        QCOMPARE(f.run(), (QStringList{QStringLiteral(" 1004 "), QStringLiteral(" 1004 ")}));
        QCOMPARE(f.cell(0, 0), Calc::Value(2.0));
        QVERIFY(f.run(QStringLiteral("Cycle")).last().startsWith(QLatin1String("ERROR 1004:")));
        const auto range = f.wb.sheetAt(0).protectedRanges().first();
        QVERIFY(Calc::protectedRangePasswordMatches(range, QStringLiteral("secret")));
        const auto encoded = QJsonDocument(Calc::protectedRangesToJson({range})).toJson();
        QVERIFY(!encoded.contains("secret")); QVERIFY(!encoded.contains("grant"));
        QCOMPARE(Calc::protectedRangesFromJson(Calc::protectedRangesToJson({range})).first().identity, range.identity);
    }
    void invalidRequestsLeaveDefinitionsAndHistoryUntouched()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim r\nSet r = ActiveSheet.Protection.AllowEditRanges.Add(\"Inputs\", Range(\"A1\"))\n"
            "On Error Resume Next\nActiveSheet.Protection.AllowEditRanges.Add \"inputs\", Range(\"B1\")\nDebug.Print Err.Number\nErr.Clear\n"
            "r.Title = \"2Invalid\"\nDebug.Print Err.Number\nErr.Clear\n"
            "r.Users.Add \"DOMAIN\\Missing\", True\nDebug.Print Err.Number\nErr.Clear\n"
            "Debug.Print r.Users.Count; ActiveSheet.Protection.AllowEditRanges.Count\n"
            "ActiveSheet.Protect\nr.Users.Add \"AU\", True\nDebug.Print Err.Number\nOn Error GoTo 0"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral(" 1004 "), QStringLiteral(" 1004 "), QStringLiteral(" 1004 "), QStringLiteral(" 0  1 "), QStringLiteral(" 1004 ")}));
        QCOMPARE(f.wb.sheetAt(0).protectedRanges().size(), 1);
        QVERIFY(f.wb.sheetAt(0).protectedRanges().first().securityDescriptor.isEmpty());
    }
    void hostOwnsExplicitUnlockAndAccountResolution()
    {
        Fixture f; bool granted = false; QList<std::optional<QString>> requests;
        f.authorizeCells = [&](qint32, const Calc::CellRange &) { return granted; };
        f.unlockEditRange = [&](qint32 s, const QByteArray &key, const std::optional<QString> &password) {
            requests.append(password);
            if (s != 0 || key != Calc::protectedRangeAccessKey(f.wb.sheetAt(0).protectedRanges().first())) return false;
            granted = !password || *password == QLatin1String("secret"); return granted;
        };
        f.resolveWindowsPrincipal = [](const QString &name) { return name.compare(QStringLiteral("DOMAIN\\Alice"), Qt::CaseInsensitive) == 0 ? QStringLiteral("S-1-5-21-1-2-3-1001") : QString(); };
        f.windowsPrincipalName = [](const QString &) { return QStringLiteral("DOMAIN\\Alice"); };
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim r\nSet r = ActiveSheet.Protection.AllowEditRanges.Add(\"Inputs\", Range(\"A1\"), \"secret\")\n"
            "r.Users.Add \"DOMAIN\\Alice\", True\nDebug.Print r.Users(\"DOMAIN\\Alice\").Name\n"
            "ActiveSheet.Protect\nr.Unprotect \"secret\"\nRange(\"A1\") = 7\nr.Unprotect\n"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("DOMAIN\\Alice")}));
        QCOMPARE(requests.size(), 2); QVERIFY(requests.at(0).has_value()); QCOMPARE(*requests.at(0), QStringLiteral("secret"));
        QVERIFY(!requests.at(1).has_value()); QCOMPARE(f.cell(0, 0), Calc::Value(7.0));
    }
    void liveRangeFollowsStructureAndCollectionIndexChanges()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim earlier, r\nSet earlier = ActiveSheet.Protection.AllowEditRanges.Add(\"Earlier\", Range(\"A1\"))\n"
            "Set r = ActiveSheet.Protection.AllowEditRanges.Add(\"Later\", Range(\"C4\"))\n"
            "earlier.Delete\nRows(1).Insert\nDebug.Print r.Title; r.Range.Address\n"
            "Debug.Print ActiveSheet.Protection.AllowEditRanges(1).Title"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("Later$C$5"), QStringLiteral("Later")}));
    }
    void protectionPropertiesAreInvertedFileFlagsAndReadOnly()
    {
        Fixture f; Calc::SheetProtection p; p.enabled = true; p.formatCells = false; p.autoFilter = false;
        f.wb.sheetAt(0).setProtection(p);
        QVERIFY(f.load(macro(QStringLiteral(
            "With ActiveSheet.Protection\nDebug.Print .AllowFormattingCells; .AllowFiltering; .AllowSorting; .AllowUsingPivotTables\n"
            "On Error Resume Next\n.AllowSorting = True\nDebug.Print Err.Number\nEnd With"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("TrueTrueFalseFalse"), QStringLiteral(" 438 ")}));
        QCOMPARE(f.wb.sheetAt(0).protection(), p); QCOMPARE(f.changes, 0);
    }
    void worksheetFunctionsCannotMutateOrUnlockDefinitions()
    {
        Fixture f; Calc::ProtectedRange range; range.name = QStringLiteral("Inputs"); range.areas = {{{0, 0}, {0, 0}}};
        Calc::setProtectedRangePassword(&range, QStringLiteral("secret")); f.wb.sheetAt(0).setProtectedRanges({range});
        int unlocks = 0;
        f.unlockEditRange = [&](qint32, const QByteArray &, const std::optional<QString> &) { ++unlocks; return true; };
        QVERIFY(f.load(QStringLiteral(
            "Function FAdd()\nActiveSheet.Protection.AllowEditRanges.Add \"Other\", Range(\"B1\")\nFAdd = 1\nEnd Function\n"
            "Function FRename()\nActiveSheet.Protection.AllowEditRanges(1).Title = \"Changed\"\nFRename = 1\nEnd Function\n"
            "Function FUsers()\nActiveSheet.Protection.AllowEditRanges(1).Users.Add \"AU\", True\nFUsers = 1\nEnd Function\n"
            "Function FUnlock()\nActiveSheet.Protection.AllowEditRanges(1).Unprotect \"secret\"\nFUnlock = 1\nEnd Function\n")));
        f.wb.setUserFunctions(f.session->userFunctions(300));
        int col = 3;
        for (const auto &function : {QStringLiteral("FAdd"), QStringLiteral("FRename"), QStringLiteral("FUsers"), QStringLiteral("FUnlock")}) {
            f.wb.setCellInput(0, {0, col}, QLatin1Char('=') + function + QStringLiteral("()"));
            QVERIFY(std::holds_alternative<Calc::Err>(f.cell(0, col))); ++col;
        }
        QCOMPARE(f.wb.sheetAt(0).protectedRanges(), (QList<Calc::ProtectedRange>{range}));
        QCOMPARE(unlocks, 0); QCOMPARE(f.changes, 0); f.wb.setUserFunctions(nullptr);
    }
    void protectNamedOptionsDefaultsAndExistingPassword()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "ActiveSheet.Protect Password:=\"sheet\", DrawingObjects:=False, Contents:=False, Scenarios:=True, "
            "AllowFormattingCells:=True, AllowFormattingColumns:=True, AllowFormattingRows:=True, "
            "AllowInsertingColumns:=True, AllowInsertingRows:=True, AllowInsertingHyperlinks:=True, "
            "AllowDeletingColumns:=True, AllowDeletingRows:=True, AllowSorting:=True, AllowFiltering:=True, AllowUsingPivotTables:=True\n"
            "Debug.Print ActiveSheet.ProtectContents; ActiveSheet.ProtectDrawingObjects; ActiveSheet.ProtectScenarios\n"
            "Debug.Print ActiveSheet.Protection.AllowFormattingCells; ActiveSheet.Protection.AllowUsingPivotTables\n"
            "On Error Resume Next\nActiveSheet.Protect Password:=\"wrong\", UserInterfaceOnly:=True\nDebug.Print Err.Number\nErr.Clear\n"
            "ActiveSheet.Protect UserInterfaceOnly:=True\nDebug.Print Err.Number\nOn Error GoTo 0\n"
            "ActiveSheet.Unprotect \"sheet\"\nActiveSheet.Protect\nDebug.Print ActiveSheet.ProtectContents; "
            "ActiveSheet.ProtectDrawingObjects; ActiveSheet.ProtectScenarios; ActiveSheet.Protection.AllowFormattingCells"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("FalseFalseTrue"), QStringLiteral("TrueTrue"), QStringLiteral(" 1004 "),
            QStringLiteral(" 1004 "), QStringLiteral("TrueTrueTrueFalse")}));
        QVERIFY(f.wb.sheetAt(0).protection().isProtected()); QVERIFY(!f.wb.sheetAt(0).protection().hasPassword());
    }
    void interfaceOnlyIsSessionStateAndExpiresAfterExternalProtectionChanges()
    {
        Fixture f;
        QVERIFY(f.load(QStringLiteral(
            "Sub Main()\nActiveSheet.Protect Password:=\"sheet\", UserInterfaceOnly:=True\n"
            "Range(\"A1\") = 7\nRange(\"A1\").Font.Bold = True\nRange(\"A1\").Locked = False\n"
            "Rows(1).Insert\nDebug.Print ActiveSheet.ProtectionMode; ActiveSheet.ProtectContents; Range(\"A2\").Value\nEnd Sub\n"
            "Sub WriteAgain()\nDebug.Print ActiveSheet.ProtectionMode\nRange(\"B1\") = 8\nEnd Sub\n"
            "Sub Reapply()\nActiveSheet.Protect Password:=\"sheet\", UserInterfaceOnly:=True\nEnd Sub\n")));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("TrueTrue 7 ")}));
        const auto protectedState = f.wb.sheetAt(0).protection();
        QCOMPARE(f.run(QStringLiteral("WriteAgain")), (QStringList{QStringLiteral("True")}));
        QList<Vba::CompileError> errors; QVERIFY(f.session->loadProject(&errors));
        QCOMPARE(f.run(QStringLiteral("WriteAgain")), (QStringList{QStringLiteral("True")})); // code reload does not revoke the worksheet's mode
        const int changes = f.changes;
        QVERIFY(f.run(QStringLiteral("Reapply")).isEmpty()); QCOMPARE(f.changes, changes); // mode-only reapply has no workbook mutation
        f.wb.sheetAt(0).setProtection({}); f.session->refreshProtectionState();
        f.wb.sheetAt(0).setProtection(protectedState); f.session->refreshProtectionState();
        const auto refused = f.run(QStringLiteral("WriteAgain"));
        QCOMPARE(refused.first(), QStringLiteral("False")); QVERIFY(refused.last().startsWith(QLatin1String("ERROR 1004:")));
        QVERIFY(f.load(macro(QStringLiteral("Debug.Print ActiveSheet.ProtectionMode"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("False")}));
    }
    void protectionOptionsGuardUnlockedFormattingAndAllowRangeSorting()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Range(\"A1\") = 3\nRange(\"A2\") = 1\nRange(\"A3\") = 2\nRange(\"D1\").Locked = False\n"
            "Dim r\nSet r = ActiveSheet.Protection.AllowEditRanges.Add(\"SortInputs\", Range(\"A1:A3\"), \"range\")\n"
            "ActiveSheet.Protect AllowSorting:=True, AllowInsertingRows:=True\n"
            "On Error Resume Next\nRange(\"D1\").Font.Bold = True\nDebug.Print Err.Number\nErr.Clear\n"
            "Range(\"A1\").ColumnWidth = 22\nDebug.Print Err.Number\nOn Error GoTo 0\n"
            "r.Unprotect \"range\"\nRange(\"A1:A3\").Sort Key1:=Range(\"A1\"), Header:=xlNo\n"
            "Debug.Print Range(\"A1\") & Range(\"A2\") & Range(\"A3\")\nRows(1).Insert\nDebug.Print Range(\"A2\").Value"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral(" 1004 "), QStringLiteral(" 1004 "), QStringLiteral("123"), QStringLiteral(" 1 ")}));
    }
    void workbookProtectionOptionsVerifyBeforeChangingAnything()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "ThisWorkbook.Protect Password:=\"unused\"\nDebug.Print ThisWorkbook.ProtectStructure; ThisWorkbook.ProtectWindows\n"
            "ThisWorkbook.Protect Password:=\"book\", Structure:=True, Windows:=True\n"
            "Debug.Print ThisWorkbook.ProtectStructure; ThisWorkbook.ProtectWindows\n"
            "On Error Resume Next\nThisWorkbook.Protect Password:=\"wrong\", Structure:=False\nDebug.Print Err.Number\nErr.Clear\n"
            "ThisWorkbook.Unprotect \"wrong\"\nDebug.Print Err.Number\nOn Error GoTo 0\n"
            "ThisWorkbook.Unprotect \"book\"\nDebug.Print ThisWorkbook.ProtectStructure; ThisWorkbook.ProtectWindows"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("FalseFalse"), QStringLiteral("TrueTrue"), QStringLiteral(" 1004 "), QStringLiteral(" 1004 "), QStringLiteral("FalseFalse")}));
        QVERIFY(!f.wb.protection.hasPassword());
    }
};
QTEST_GUILESS_MAIN(CalcVbaProtectionTest)
#include "tst_calc_vba_protection.moc"
