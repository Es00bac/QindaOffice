// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_vba_fixture.h"
#include "parser.h"
#include "protected_range.h"
using namespace CalcVbaTest;
class CalcVbaAreasTest : public QObject {
    Q_OBJECT
private slots:
    void worksheetPasteCannotSilentlyUseFirstSelectedArea()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral("Range(\"A1\") = 7\nRange(\"A1\").Copy\nRange(\"C1,E1\").Select\n"
            "On Error Resume Next\nActiveSheet.Paste\nDebug.Print Err.Number\nOn Error GoTo 0\n"
            "ActiveSheet.Paste Destination:=Range(\"G1\")"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral(" 1004 ")}));
        QCOMPARE(f.cell(0,2), Calc::Value()); QCOMPARE(f.cell(0,4), Calc::Value()); QCOMPARE(f.number(0,6), 7.0);
    }
    void deletingActiveSheetRestoresRemainingSelection()
    {
        Fixture f; f.wb.addSheet(QStringLiteral("Other"));
        QVERIFY(f.load(macro(QStringLiteral("Range(\"A1,C1\").Select\nWorksheets(\"Other\").Activate\nRange(\"Z9\").Select\n"
            "ActiveSheet.Delete\nDebug.Print Selection.Address; ActiveCell.Address"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("$A$1,$C$1$A$1")})); QCOMPARE(f.wb.sheetCount(), 1);
    }
    void selectionActivationEventsAndSheetViewLifetime()
    {
        Fixture f; f.wb.addSheet(QStringLiteral("Other"));
        QVERIFY(f.load(macro(QStringLiteral(
            "Range(\"A1:B2,D4:F6\").Select\nRange(\"E5\").Activate\n"
            "Debug.Print Selection.Address; ActiveCell.Address\n"
            "On Error Resume Next\nRange(\"C3\").Activate\nDebug.Print Err.Number\nOn Error GoTo 0\n"
            "Application.EnableEvents = False\nWorksheets(\"Other\").Activate\nRange(\"Z9\").Select\n"
            "Worksheets(\"Sheet1\").Activate\nDebug.Print Selection.Address; ActiveCell.Address\n"
            "Application.ScreenUpdating = False\nRange(\"B1,D1\").Select\nDebug.Print Selection.Areas.Count")),
            QStringLiteral("Sub Worksheet_SelectionChange(ByVal Target As Range)\nDebug.Print \"sheet:\"; Target.Address\nEnd Sub\n"),
            QStringLiteral("Sub Workbook_SheetSelectionChange(ByVal Sh As Object, ByVal Target As Range)\nDebug.Print Sh.Name; Target.Areas.Count\nEnd Sub\n")));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("sheet:$A$1:$B$2,$D$4:$F$6"), QStringLiteral("Sheet1 2 "),
            QStringLiteral("$A$1:$B$2,$D$4:$F$6$E$5"), QStringLiteral(" 1004 "),
            QStringLiteral("$A$1:$B$2,$D$4:$F$6$E$5"), QStringLiteral(" 2 ")}));
        QCOMPARE(f.changes, 0); QCOMPARE(f.session->activeCell(), (Calc::CellAddr{0,1}));
        QCOMPARE(f.session->selectionAreas(), (QList<Calc::CellRange>{{{0,1},{0,1}},{{0,3},{0,3}}}));
    }
    void externalSelectionEventsShareOneChangeSnapshotAndPropagateErrors()
    {
        Fixture f;
        QVERIFY(f.load(QStringLiteral("Sub Main()\nRange(\"A1,C1\").Select\nEnd Sub\n"),
            QStringLiteral("Sub Worksheet_SelectionChange(ByVal Target As Range)\nRange(\"H1\") = Target.Areas.Count\nEnd Sub\n"),
            QStringLiteral("Sub Workbook_SheetSelectionChange(ByVal Sh As Object, ByVal Target As Range)\nRange(\"H2\") = Target.Count\nEnd Sub\n")));
        Vba::RunResult result;
        QVERIFY(f.session->fireAreaSelectionChange(0, {{{0,0},{1,0}},{{0,2},{1,2}}}, &result)); QVERIFY(result.ok);
        QCOMPARE(f.number(0,7), 2.0); QCOMPARE(f.number(1,7), 4.0); QCOMPARE(f.changes, 1); QVERIFY(f.session->changed());
        QVERIFY(f.load(macro(QStringLiteral("Range(\"A1,C1\").Select")),
            QStringLiteral("Sub Worksheet_SelectionChange(ByVal Target As Range)\nErr.Raise 1234\nEnd Sub\n")));
        QVERIFY(f.run().last().startsWith(QStringLiteral("ERROR 1234:")));
    }
    void stopInSelectionHandlerStopsTheCallingMacro()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral("Range(\"A1,C1\").Select\nRange(\"A1\") = 9")),
            QStringLiteral("Sub Worksheet_SelectionChange(ByVal Target As Range)\nStop\nEnd Sub\n")));
        const auto result = f.session->runMacro(QStringLiteral("Main"));
        QVERIFY(!result.ok); QVERIFY(result.stopped); QCOMPARE(f.cell(0,0), Calc::Value()); QCOMPARE(f.changes, 0);
    }
    void referencesEnumerationAndFirstAreaIndexing()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim r, a, c\nSet r = Range(\"A1:B2,D4:E5\")\n"
            "Debug.Print r.Address; r.Areas.Count; r.Count; r.Rows.Count; r.Columns.Count; r.Cells.Count\n"
            "Debug.Print r.Areas.Item(Index:=2).Address; r.Item(5).Address; r.Cells(2,2).Address\n"
            "Debug.Print r.Columns.Item(\"B\").Address\n"
            "For Each a In r.Areas\nDebug.Print a.Address\nNext\n"
            "For Each c In r\nDebug.Print c.Address\nNext\n"
            "Set r = Range(\"Z4\")\nDebug.Print r.Areas(1) Is r\n"
            "On Error Resume Next\nDebug.Print r.Areas(0).Address\nDebug.Print Err.Number\nErr.Clear\n"
            "Debug.Print r.Areas(2).Address\nDebug.Print Err.Number\nOn Error GoTo 0"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("$A$1:$B$2,$D$4:$E$5 2  8  2  2  8 "),
            QStringLiteral("$D$4:$E$5$A$3$B$2"), QStringLiteral("$B$1:$B$2"), QStringLiteral("$A$1:$B$2"), QStringLiteral("$D$4:$E$5"),
            QStringLiteral("$A$1"), QStringLiteral("$B$1"), QStringLiteral("$A$2"), QStringLiteral("$B$2"),
            QStringLiteral("$D$4"), QStringLiteral("$E$4"), QStringLiteral("$D$5"), QStringLiteral("$E$5"),
            QStringLiteral("True"), QStringLiteral(" 9 "), QStringLiteral(" 9 ")}));
        QCOMPARE(f.changes, 0);
    }
    void scalarWritesFormattingAndEventsCoverEveryAreaWithoutGaps()
    {
        Fixture f; f.wb.setCellValue(0, {0, 1}, 99.0);
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim r, v\nSet r = Range(\"A1:A2,C1:D1\")\nr.Value2 = 7\n"
            "r.Font.Bold = True\nr.Interior.Color = RGB(10,20,30)\nr.NumberFormat = \"0.00\"\n"
            "v = r.Value2\nDebug.Print v(1,1); v(2,1); WorksheetFunction.Sum(r); WorksheetFunction.Areas(r)\n"
            "Debug.Print r.Offset(2,1).Address; r.Resize(1,1).Address\n"
            "Debug.Print r.EntireRow.Address; r.EntireColumn.Address\n"
            "r.ClearContents\nDebug.Print Range(\"B1\").Value")),
            QStringLiteral("Sub Worksheet_Change(ByVal Target As Range)\nDebug.Print Target.Address; Target.Areas.Count\nEnd Sub\n")));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("$A$1:$A$2,$C$1:$D$1 2 "), QStringLiteral(" 7  7  28  2 "),
            QStringLiteral("$B$3:$B$4,$D$3:$E$3$A$1,$C$1"), QStringLiteral("$1:$2$A:$A,$C:$D"),
            QStringLiteral("$A$1:$A$2,$C$1:$D$1 2 "), QStringLiteral(" 99 ")}));
        for (const Calc::CellAddr at : {Calc::CellAddr{0,0}, {1,0}, {0,2}, {0,3}}) {
            QCOMPARE(f.cell(at.row, at.col), Calc::Value());
            const auto *style = f.wb.style(f.wb.sheetAt(0).styleIdAt(at)); QVERIFY(style); QVERIFY(style->bold);
            QCOMPARE(style->numberFormat, QStringLiteral("0.00")); QCOMPARE(style->bg, (Calc::Rgb{10,20,30}));
        }
        QVERIFY(!f.wb.style(f.wb.sheetAt(0).styleIdAt({0,1}))->bold);
        QCOMPARE(f.changes, 1);
    }
    void unionIntersectionNamesAndFormulaReferences()
    {
        Fixture f; Calc::DefinedName inputs; inputs.name = QStringLiteral("Inputs"); inputs.formula = QStringLiteral("Sheet1!A1,Sheet1!C1"); f.wb.setDefinedNames({inputs});
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim r\nSet r = Union(Arg2:=Range(\"C1:C2\"), Arg1:=Range(\"A1:A2\"))\n"
            "r.Formula = \"=ROW()+COLUMN()\"\nDebug.Print r.Address; WorksheetFunction.Sum(r)\n"
            "Debug.Print Intersect(r, Range(\"A2:C2\")).Address\n"
            "Debug.Print Intersect(r, Range(\"B1:B9\")) Is Nothing\n"
            "Debug.Print Union(Range(\"A1:B2\"), Range(\"B2:C3\")).Count\n"
            "Debug.Print Union(Range(\"A1:A2\"), Range(\"A3:A4\")).Address\n"
            "Debug.Print Range(\"Inputs\").Address; Evaluate(\"(A1:A2,C1:C2)\").Areas.Count\n"
            "Debug.Print Range(\"(A1:A2,C1:C2) A2:C2\").Address\n"
            "Range(\"B2,D2:E2\").FormulaR1C1 = \"=RC[-1]+1\"\n"
            "Debug.Print Range(\"B2\").Value; Range(\"D2\").Value; Range(\"E2\").Value"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("$A$1:$A$2,$C$1:$C$2 14 "), QStringLiteral("$A$2,$C$2"),
            QStringLiteral("True"), QStringLiteral(" 7 "), QStringLiteral("$A$1:$A$4"),
            QStringLiteral("$A$1,$C$1 2 "), QStringLiteral("$A$2,$C$2"), QStringLiteral(" 4  6  7 ")}));
    }
    void laterProtectionAndArrayRefusalsLeaveEarlierAreasUntouched()
    {
        Fixture f; f.wb.setCellValue(0, {0,0}, 11.0);
        Calc::SheetProtection protection; protection.enabled = true; f.wb.sheetAt(0).setProtection(protection);
        f.authorizeCells = [](qint32, const Calc::CellRange &r) { return r.topLeft.col == 0; };
        QVERIFY(f.load(macro(QStringLiteral("Range(\"A1,C1\").Value = 22"))));
        QVERIFY(f.run().last().startsWith(QLatin1String("ERROR 1004:"))); QCOMPARE(f.cell(0,0), Calc::Value(11.0));
        QCOMPARE(f.changes, 0);
        f.wb.sheetAt(0).setProtection({});
        const auto parsed = Calc::parseFormula(QStringLiteral("SEQUENCE(1,2)"));
        f.wb.installArrayFormula(0, {{0,2},{0,3}}, parsed.root, QStringLiteral("SEQUENCE(1,2)"));
        QVERIFY(f.run().last().startsWith(QLatin1String("ERROR 1004:"))); QCOMPARE(f.cell(0,0), Calc::Value(11.0));
        QVERIFY(f.load(macro(QStringLiteral("Range(\"A1,C1\").ClearContents"))));
        QVERIFY(f.run().last().startsWith(QLatin1String("ERROR 1004:"))); QCOMPARE(f.cell(0,0), Calc::Value(11.0));
        QVERIFY(f.load(macro(QStringLiteral("Range(\"A1:A200000,C1\").ClearContents"))));
        QVERIFY(f.run().last().startsWith(QLatin1String("ERROR 1004:"))); QCOMPARE(f.cell(0,0), Calc::Value(11.0));
        QCOMPARE(f.changes, 0);
        QVERIFY(f.load(macro(QStringLiteral("Range(\"A1,C1:D1\").ClearContents"))));
        QVERIFY(!f.run().join(QLatin1Char('\n')).contains(QLatin1String("ERROR"))); QCOMPARE(f.cell(0,0), Calc::Value());
    }
    void editableRangesRetainAndAuthorizeAllAreas()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim r\nSet r = ActiveSheet.Protection.AllowEditRanges.Add(\"Inputs\", Range(\"A1,C1\"), \"secret\")\n"
            "Debug.Print r.Range.Address; r.Range.Areas.Count\nActiveSheet.Protect\nr.Unprotect \"secret\"\n"
            "r.Range.Value = 8\nDebug.Print Range(\"A1\").Value; Range(\"C1\").Value\n"
            "On Error Resume Next\nRange(\"A1:C1\").Value = 99\nDebug.Print Err.Number\nOn Error GoTo 0"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("$A$1,$C$1 2 "), QStringLiteral(" 8  8 "), QStringLiteral(" 1004 ")}));
        QCOMPARE(f.cell(0,0), Calc::Value(8.0)); QCOMPARE(f.cell(0,2), Calc::Value(8.0)); QCOMPARE(f.cell(0,1), Calc::Value());
        QCOMPARE(f.wb.sheetAt(0).protectedRanges().first().areas.size(), 2);
    }
    void sparseGeometryFindLimitsAndUnsupportedOperations()
    {
        Fixture f; f.wb.setCellValue(0, {1,1}, QStringLiteral("hit")); f.wb.setCellValue(0, {1,2}, QStringLiteral("hit"));
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim r\nSet r = Range(\"A1:A2,C1:C2\")\nDebug.Print r.Find(\"hit\").Address\n"
            "r.ColumnWidth = 20\nr.RowHeight = 25\n"
            "Range(\"1:1,3:3\").Hidden = True\n"
            "Debug.Print Range(\"1:1\").Hidden; Range(\"2:2\").Hidden; Range(\"3:3\").Hidden\n"
            "Range(\"XFD1\").Value = Cells.CountLarge\n"
            "On Error Resume Next\nDebug.Print Cells.Count\nDebug.Print Err.Number\nErr.Clear\n"
            "r.Value = Array(1,2)\nDebug.Print Err.Number\nErr.Clear\n"
            "r.ClearFormats\nDebug.Print Range(\"C2\").NumberFormat\n"
            "r.Copy Range(\"F1\")\nDebug.Print Err.Number\nErr.Clear\n"
            "r.Delete\nDebug.Print Err.Number\nOn Error GoTo 0"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("$C$2"), QStringLiteral("TrueFalseTrue"), QStringLiteral(" 6 "),
            QStringLiteral(" 1004 "), QStringLiteral("General"), QStringLiteral(" 1004 "), QStringLiteral(" 1004 ")}));
        QCOMPARE(f.cell(0,16383), Calc::Value(17179869184.0));
        QCOMPARE(f.wb.sheetAt(0).columnWidth(0), 145.0); QCOMPARE(f.wb.sheetAt(0).columnWidth(2), 145.0);
        QCOMPARE(f.wb.sheetAt(0).rowHeight(0), 25.0 / (72.0/96.0)); QCOMPARE(f.wb.sheetAt(0).rowHeight(1), 25.0 / (72.0/96.0));
        QCOMPARE(f.cell(1,1), Calc::Value(QStringLiteral("hit"))); QCOMPARE(f.cell(1,2), Calc::Value(QStringLiteral("hit")));
        QCOMPARE(f.cell(0,5), Calc::Value());
    }
    void formulaPresenceCoversEveryArea()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim r\nSet r = Range(\"A1:A2,C1:C2\")\nDebug.Print r.HasFormula\n"
            "r.Formula = \"=1\"\nDebug.Print r.HasFormula\n"
            "Range(\"C2\").Value = 3\nDebug.Print IsNull(r.HasFormula)\n"
            "r.ClearContents\nDebug.Print r.HasFormula"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("False"), QStringLiteral("True"), QStringLiteral("True"), QStringLiteral("False")}));
    }
};
QTEST_GUILESS_MAIN(CalcVbaAreasTest)
#include "tst_calc_vba_areas.moc"
