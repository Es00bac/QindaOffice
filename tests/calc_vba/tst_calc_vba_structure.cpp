// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_vba_fixture.h"
#include "parser.h"
#include "range_revision.h"
#include "structure.h"
#include "structure_cells.h"
using namespace CalcVbaTest;
class CalcVbaStructureTest : public QObject
{
    Q_OBJECT
  private slots:
    void nonadjacentLinesMoveHeldRangesAndRaiseOneChangeEvent()
    {
        Fixture f;
        for (int r=0;r<7;++r) f.wb.setCellValue(0,{r,0},Calc::Value(double(r+1)));
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim held As Range\nSet held=Range(\"A3,A6\")\n"
            "Union(Rows(2),Rows(5)).Delete\nDebug.Print held.Address\n"
            "Union(Columns(2),Columns(4)).Insert CopyOrigin:=xlFormatFromRightOrBelow")),
            QStringLiteral("Private Sub Worksheet_Change(ByVal Target As Range)\nDebug.Print Target.Address;Target.Areas.Count\nEnd Sub")));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("$2:$2,$5:$5 2 "), QStringLiteral("$A$2,$A$4"), QStringLiteral("$B:$B,$D:$D 2 ")}));
        QCOMPARE(f.number(1,0),3.0); QCOMPARE(f.number(3,0),6.0); QCOMPARE(f.changes,1);
    }
    void wholeLineAndWholeSheetFormattingIncludesFutureBlankCells()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Columns(3).Font.Bold=True\nRows(8).Font.Italic=True\nCells.Locked=False\n"
            "Rows(2).NumberFormat=\"0.00\"\nRange(\"XFD2\")=8\n"
            "Debug.Print Range(\"XFD2\").NumberFormat;Range(\"XFD1048576\").Locked\n"
            "Debug.Print Range(\"C8\").Font.Bold;Range(\"C8\").Font.Italic\n"
            "ActiveSheet.Protect AllowDeletingRows:=True\nUnion(Rows(2),Rows(5)).Delete"))));
        QCOMPARE(f.run(),(QStringList{QStringLiteral("0.00False"),QStringLiteral("TrueTrue")}));
        QCOMPARE(f.cell(1,Calc::Sheet::kMaxCols-1),Calc::Value());
        QVERIFY(!f.wb.style(f.wb.sheetAt(0).styleIdAt({800000,15000}))->locked);
    }
    void protectedNonadjacentDeletionPreflightsEveryLineWithoutUndo()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral("Rows(2).Locked=False\nRange(\"A2\")=2\nRange(\"A5\")=5\nActiveSheet.Protect AllowDeletingRows:=True"))));
        QCOMPARE(f.run(),QStringList{});
        f.changes=0;
        QVERIFY(f.load(macro(QStringLiteral("On Error Resume Next\nUnion(Rows(2),Rows(5)).Delete\nDebug.Print Err.Number"))));
        QCOMPARE(f.run(),(QStringList{QStringLiteral(" 1004 ")})); QCOMPARE(f.changes,0);
        QCOMPARE(f.number(1,0),2.0); QCOMPARE(f.number(4,0),5.0);
    }
    void disjointPartialShiftsAndOversizedFormatsFailBeforeUndo()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral("On Error Resume Next\nRange(\"A1,C3\").Insert\nDebug.Print Err.Number\nErr.Clear\n"
            "Range(\"A1:XFC1048575\").Font.Bold=True\nDebug.Print Err.Number"))));
        QCOMPARE(f.run(),(QStringList{QStringLiteral(" 1004 "),QStringLiteral(" 7 ")})); QCOMPARE(f.changes,0);
        QVERIFY(f.wb.sheetAt(0).styleIds().isEmpty());
    }
    void heldRangesAreasAndFormatsFollowEngineEdits()
    {
        Fixture f;
        QVERIFY(f.load(QStringLiteral(
            "Dim held As Range, part As Range, font As Object\n"
            "Sub Main()\nSet held=Range(\"B3:C4,E6\")\nSet part=held.Areas(2)\nSet font=held.Font\nEnd Sub\n"
            "Sub Check()\nDebug.Print held.Address; part.Address\nfont.Bold=True\nheld.Value=12\nEnd Sub\n")));
        QCOMPARE(f.run(), QStringList{});
        // Blank, native sheets have no OOXML source journal.
        QVERIFY(f.wb.sheetAt(0).source().part.isEmpty());
        Calc::applyStructureEdit(f.wb, {Calc::StructureOp::InsertRows, 0, 1, 2});
        Calc::applyStructureEdit(f.wb, {Calc::StructureOp::RemoveColumns, 0, 0, 1});
        QCOMPARE(f.run(QStringLiteral("Check")), (QStringList{QStringLiteral("$A$5:$B$6,$D$8$D$8")}));
        QCOMPARE(f.number(4, 0), 12.0);
        QCOMPARE(f.number(7, 3), 12.0);
        QVERIFY(f.wb.style(f.wb.sheetAt(0).styleIdAt({7, 3}))->bold);
        QCOMPARE(f.cell(2, 1), Calc::Value());
    }
    void heldRangeShrinksAndDeletedAreaNeverRetargets()
    {
        Fixture f;
        QVERIFY(f.load(QStringLiteral("Dim held As Range, gone As Range\nSub Main()\nSet held=Range(\"B2:C5,E3\")\nSet "
                                      "gone=Range(\"E3\")\nEnd Sub\n"
                                      "Sub Check()\nDebug.Print held.Address\nOn Error Resume "
                                      "Next\ngone.Value=99\nDebug.Print Err.Number\nEnd Sub\n")));
        QCOMPARE(f.run(), QStringList{});
        Calc::applyStructureEdit(f.wb, {Calc::StructureOp::RemoveRows, 0, 2, 2});
        QCOMPARE(f.run(QStringLiteral("Check")), (QStringList{QStringLiteral("$B$2:$C$3"), QStringLiteral(" 1004 ")}));
        QCOMPARE(f.cell(2, 4), Calc::Value());
    }
    void shiftsAndCutMoveHeldReferences()
    {
        Fixture f;
        QVERIFY(f.load(QStringLiteral("Dim held As Range\nSub Main()\nSet held=Range(\"B2:C3\")\nheld=4\nEnd Sub\n"
                                      "Sub Check()\nDebug.Print held.Address\nEnd Sub\n"
                                      "Sub Move()\nheld.Cut Range(\"G7\")\nDebug.Print held.Address\nEnd Sub\n")));
        QCOMPARE(f.run(), QStringList{});
        Calc::CellShiftEdit shift{0, {{1, 1}, {1, 2}}, Calc::CellShiftKind::InsertDown};
        QVERIFY(Calc::cellShiftRefusal(f.wb, shift).isEmpty());
        Calc::applyCellShift(f.wb, shift);
        QCOMPARE(f.run(QStringLiteral("Check")), (QStringList{QStringLiteral("$B$3:$C$4")}));
        QCOMPARE(f.run(QStringLiteral("Move")), (QStringList{QStringLiteral("$G$7:$H$8")}));
        QCOMPARE(f.number(6, 6), 4.0);
    }
    void pendingCutFollowsCoordinatesAndRefusesDeletedSource()
    {
        Fixture f;
        QVERIFY(f.load(
            macro(QStringLiteral("Range(\"B3\")=7\nRange(\"B3\").Cut\nRows(1).Insert\nActiveSheet.Paste Range(\"D6\")\n"
                                 "Debug.Print Range(\"D6\").Value\nRange(\"D6\").Cut\nRows(6).Delete\n"
                                 "On Error Resume Next\nActiveSheet.Paste Range(\"F6\")\nDebug.Print Err.Number"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral(" 7 "), QStringLiteral(" 1004 ")}));
        QCOMPARE(f.cell(5, 5), Calc::Value());
    }
    void shiftsRespectNamedArgumentsAndCopyOrigin()
    {
        Fixture f;
        QVERIFY(f.load(macro(
            QStringLiteral("Range(\"B1\").NumberFormat=\"0.00\"\nRange(\"B2\").NumberFormat=\"0%\"\nRange(\"B2\")=8\n"
                           "Range(\"B2\").Insert CopyOrigin:=xlFormatFromRightOrBelow, Shift:=xlShiftDown\n"
                           "Debug.Print Range(\"B2\").NumberFormat; Range(\"B3\").Value\n"
                           "Range(\"B2\").Delete Shift:=xlShiftUp\nRange(\"B2\").Insert Shift:=xlShiftDown\n"
                           "Debug.Print Range(\"B2\").NumberFormat\n"
                           "Range(\"C5\")=9\nRange(\"C5\").Insert Shift:=xlShiftToRight\n"
                           "Debug.Print Range(\"D5\").Value\nRange(\"C5\").Delete Shift:=xlShiftToLeft\n"
                           "Debug.Print Range(\"C5\").Value"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("0% 8 "), QStringLiteral("0.00"), QStringLiteral(" 9 "),
                                       QStringLiteral(" 9 ")}));
    }
    void wholeLineInsertInheritsSparseDefaultsAndExplicitOverrides()
    {
        Fixture f;
        Calc::CellStyle bold;
        bold.bold = true;
        const auto boldId = f.wb.addStyle(bold);
        auto &sheet = f.wb.sheetAt(0);
        sheet.setRowStyleId(1, boldId);
        sheet.setStyleIdAt({1, 3}, 0);
        QVERIFY(f.load(macro(QStringLiteral("Rows(2).Insert CopyOrigin:=xlFormatFromRightOrBelow"))));
        QCOMPARE(f.run(), QStringList{});
        QCOMPARE(sheet.rowStyleId(1), boldId);
        QCOMPARE(sheet.rowStyleId(2), boldId);
        QCOMPARE(sheet.styleIdAt({1, 600}), boldId);
        QVERIFY(sheet.hasOwnStyle({1, 3}));
        QCOMPARE(sheet.styleIdAt({1, 3}), 0);
    }
    void invalidStructureIsRefusedBeforeHistory()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral("Range(\"B2\").Insert Shift:=123"))));
        QVERIFY(f.run().last().startsWith(QLatin1String("ERROR 1004:")));
        QCOMPARE(f.changes, 0);
        const auto revision = f.wb.rangeRevision();
        QVERIFY(f.load(macro(QStringLiteral("Range(\"B2\").Insert CopyOrigin:=123"))));
        QVERIFY(f.run().last().startsWith(QLatin1String("ERROR 1004:")));
        QCOMPARE(f.changes, 0);
        f.wb.setCellInput(0, {Calc::Sheet::kMaxRows - 1, 1}, QStringLiteral("tail"));
        QVERIFY(f.load(macro(QStringLiteral("Rows(1).Insert"))));
        QVERIFY(f.run().last().startsWith(QLatin1String("ERROR 1004:")));
        QCOMPARE(f.changes, 0);
        QCOMPARE(f.wb.rangeRevision(), revision);
        QCOMPARE(f.text(Calc::Sheet::kMaxRows - 1, 1), QStringLiteral("tail"));
    }
    void partialArrayEditRefusesWithoutHistory()
    {
        Fixture f;
        const auto formula = Calc::parseFormula(QStringLiteral("SEQUENCE(3,2)"));
        f.wb.installArrayFormula(0, {{1, 1}, {3, 2}}, formula.root, QStringLiteral("SEQUENCE(3,2)"));
        const auto revision = f.wb.rangeRevision();
        for (const auto &statement : {QStringLiteral("Rows(3).Insert"), QStringLiteral("Rows(3).Delete"),
                                      QStringLiteral("Range(\"B3\").Delete xlShiftUp")}) {
            QVERIFY(f.load(macro(statement)));
            const auto out = f.run();
            QVERIFY(!out.isEmpty());
            QVERIFY(out.last().contains(QLatin1String("part of an array")));
            QCOMPARE(f.changes, 0);
            QCOMPARE(f.wb.rangeRevision(), revision);
            QCOMPARE(f.number(3, 2), 6.0);
        }
    }
    void replacedIncarnationCannotRetargetHeldRange()
    {
        Fixture f;
        QVERIFY(f.load(QStringLiteral("Dim held As Range\nSub Main()\nSet held=Range(\"B2\")\nEnd Sub\n"
                                      "Sub WriteHeld()\nheld=99\nEnd Sub\n")));
        QCOMPARE(f.run(), QStringList{});
        const auto identity = f.wb.sheetAt(0).identity();
        f.wb.restoreRangeRevision(Calc::newRangeRevision());
        QCOMPARE(f.wb.sheetAt(0).identity(), identity);
        QVERIFY(f.run(QStringLiteral("WriteHeld")).last().startsWith(QLatin1String("ERROR 1004:")));
        QCOMPARE(f.changes, 0);
        QCOMPARE(f.cell(1, 1), Calc::Value());
    }
    void udfSeesMovedCoordinatesDuringStructuralRecalculation()
    {
        Fixture f;
        QVERIFY(f.load(QStringLiteral("Dim held As Range\nSub Main()\nSet held=Range(\"C3\")\nEnd Sub\n"
                                      "Function HeldAddress()\nHeldAddress=held.Address\nEnd Function\n")));
        QCOMPARE(f.run(), QStringList{});
        f.wb.setUserFunctions(f.session->userFunctions());
        f.wb.setCellInput(0, {0, 0}, QStringLiteral("=HeldAddress()"));
        QCOMPARE(f.text(0, 0), QStringLiteral("$C$3"));
        Calc::applyStructureEdit(f.wb, {Calc::StructureOp::InsertRows, 0, 1, 2});
        QCOMPARE(f.text(0, 0), QStringLiteral("$C$5"));
    }
    void findNextFollowsTheOriginalSearchScope()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim scope As Range, found As Range\nRange(\"B2,B4\")=\"match\"\n"
            "Set scope=Range(\"B2:B4\")\nSet found=scope.Find(\"match\")\n"
            "Rows(1).Insert\nDebug.Print scope.FindNext(found).Address"))));
        QCOMPARE(f.run(),(QStringList{QStringLiteral("$B$5")}));
    }
    void revisionBranchesReviveAndKeepIncarnationsSeparate()
    {
        const QList<Calc::CellRange> areas{{{2, 1}, {2, 1}}};
        auto root = Calc::newRangeRevision();
        auto inserted = Calc::nextRangeRevision(root, Calc::StructureEdit{Calc::StructureOp::InsertRows, 0, 1, 2});
        auto deleted = Calc::nextRangeRevision(inserted, Calc::StructureEdit{Calc::StructureOp::RemoveRows, 0, 4, 1});
        QVERIFY(Calc::resolveRangeRevision(root, deleted, areas)->isEmpty());
        QCOMPARE(*Calc::resolveRangeRevision(root, inserted, areas), (QList<Calc::CellRange>{{{4, 1}, {4, 1}}}));
        QCOMPARE(*Calc::resolveRangeRevision(root, root, areas), areas);
        auto branch = Calc::nextRangeRevision(root, Calc::StructureEdit{Calc::StructureOp::InsertColumns, 0, 0, 1});
        QCOMPARE(*Calc::resolveRangeRevision(inserted, branch, {{{4, 1}, {4, 1}}}),
                 (QList<Calc::CellRange>{{{2, 2}, {2, 2}}}));
        // A reference created to newly inserted cells dies on undo, returns on redo.
        QVERIFY(Calc::resolveRangeRevision(inserted, root, areas)->isEmpty());
        QCOMPARE(*Calc::resolveRangeRevision(inserted, inserted, areas), areas);
        QVERIFY(!Calc::resolveRangeRevision(root, Calc::newRangeRevision(), areas));
        // Releasing deep history is iterative, including its last held ancestor.
        auto longHistory = root;
        for (int i = 0; i < 100000; ++i)
            longHistory = Calc::nextRangeRevision(longHistory, Calc::StructureEdit{});
        longHistory.reset();
    }
    void wholeLinesAndGridBoundsRemainValid()
    {
        auto root = Calc::newRangeRevision();
        auto inserted = Calc::nextRangeRevision(root, Calc::StructureEdit{Calc::StructureOp::InsertRows, 0, 0, 2});
        const QList<Calc::CellRange> col{{{0, 1}, {Calc::Sheet::kMaxRows - 1, 1}}};
        QCOMPARE(*Calc::resolveRangeRevision(root, inserted, col), col);
        QVERIFY(Calc::resolveRangeRevision(root, inserted,
                                           {{{Calc::Sheet::kMaxRows - 1, 1}, {Calc::Sheet::kMaxRows - 1, 1}}})
                    ->isEmpty());
    }
};
QTEST_GUILESS_MAIN(CalcVbaStructureTest)
#include "tst_calc_vba_structure.moc"
