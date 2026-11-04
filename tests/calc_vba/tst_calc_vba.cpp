// SPDX-License-Identifier: GPL-3.0-or-later
// M114 (D-131): Excel's object model over a calc_engine workbook — Range
// values (2-D arrays, dates), Formula and FormulaR1C1, navigation (Cells,
// Offset, Resize, End, CurrentRegion, Rows/Columns), edits (Insert/Delete,
// Copy, PasteSpecial, Clear, Sort, Find), formats (Font, Interior,
// NumberFormat, Text, ColumnWidth), Worksheets (Add, Name, Delete, For
// Each), Names, WorksheetFunction, Application (Run, InputBox, Evaluate,
// Intersect, StatusBar), protection refusals, and the undo seam (one
// aboutToChange per run). Every expectation is worked out by hand.

#include "calc_vba_fixture.h"

#include "sheet.h"

using namespace CalcVbaTest;

class CalcVbaObjectTest : public QObject {
    Q_OBJECT
private slots:
    void valuesAndFormulas()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Range(\"A1\").Value = 5\nCells(2, 1) = \"=A1*2\"\nRange(\"B1:C2\").Value = 7\n"
            "Range(\"D1:F1\").Value = Array(1, 2, 3)\nRange(\"G1\").Value = DateSerial(2024, 3, 9)\n"
            "Range(\"B3\").FormulaR1C1 = \"=R[-1]C[-1]+1\"\n"
            "Dim v\nv = Range(\"A1:B2\").Value\n"
            "Debug.Print UBound(v, 1); UBound(v, 2); v(2, 1); v(1, 2); TypeName(v(2, 2))\n"
            "Debug.Print TypeName(Range(\"G1\").Value); TypeName(Range(\"G1\").Value2); Range(\"G1\").Value2\n"
            "Debug.Print Range(\"B3\").Formula; \" \"; Range(\"B3\").FormulaR1C1; \" \"; Range(\"A2\").HasFormula\n"
            "Range(\"H1\").Value = \"'007\"\nRange(\"H2\").Value = \"12\"\nDebug.Print TypeName(Range(\"H1\").Value); TypeName(Range(\"H2\").Value)"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral(" 2  2  10  7 Double"), QStringLiteral("DateDouble 45360 "),
                                       QStringLiteral("=A2+1 =R[-1]C[-1]+1 True"), QStringLiteral("StringDouble")}));
        QCOMPARE(f.number(1, 0), 10.0);
        QCOMPARE(f.number(0, 4), 2.0);
        QCOMPARE(f.formula(2, 1), QStringLiteral("A2+1"));
        QCOMPARE(f.number(2, 1), 11.0);
        QCOMPARE(f.changes, 1); // one snapshot for the whole run
    }

    void navigation()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim i\nFor i = 1 To 5: Cells(i, 1) = i: Next\nCells(1, 2) = \"x\": Cells(2, 3) = \"y\"\n"
            "Debug.Print Range(\"A1\").End(xlDown).Row; Cells(Rows.Count, 1).End(xlUp).Row; Range(\"A1\").End(xlToRight).Column\n"
            "Debug.Print Range(\"A1\").CurrentRegion.Address; \" \"; Range(\"B2\").Offset(1, 1).Address(False, False); \" \"; Range(\"B2\").Resize(2, 3).Address\n"
            "Debug.Print Range(\"A1:C3\").Rows.Count; Range(\"A1:C3\").Columns(2).Address; Range(\"A1:B2\").Cells(2, 2).Address; Range(\"A1:C3\").Cells.Count\n"
            "Debug.Print Range(\"C5\").EntireRow.Address; \" \"; Range(\"C5\").EntireColumn.Address; \" \"; Range(\"A1\").Address(ReferenceStyle:=xlR1C1)\n"
            "Dim c, total\nFor Each c In Range(\"A1:A5\")\ntotal = total + c.Value\nNext\nDebug.Print total; Range(\"A1:A5\").Rows(3).Value"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral(" 5  5  2 "), QStringLiteral("$A$1:$C$5 C3 $B$2:$D$3"),
                                       QStringLiteral(" 3 $B$1:$B$3$B$2 9 "), QStringLiteral("$5:$5 $C:$C R1C1"),
                                       QStringLiteral(" 15  3 ")}));
    }

    void editsAndFormats()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Range(\"A1\") = 1: Range(\"A2\") = 2: Range(\"A3\") = \"=A1+A2\"\n"
            "Rows(2).Insert\nDebug.Print Range(\"A4\").Formula; Range(\"A4\").Value\n"
            "Range(\"A2\").EntireRow.Delete\nDebug.Print Range(\"A3\").Formula\n"
            "Range(\"A1:A3\").Copy Range(\"C1\")\nDebug.Print Range(\"C3\").Formula\n"
            "Range(\"A1:A3\").Copy\nRange(\"E1\").PasteSpecial Paste:=xlPasteValues\nDebug.Print Range(\"E3\").HasFormula; Range(\"E3\").Value\n"
            "Range(\"E1:E3\").ClearContents\nDebug.Print IsEmpty(Range(\"E1\").Value)\n"
            "With Range(\"A1\")\n.Font.Bold = True\n.Interior.Color = RGB(255, 0, 0)\n.NumberFormat = \"0.00\"\n"
            ".HorizontalAlignment = xlCenter\n.ColumnWidth = 20\nEnd With\n"
            "Debug.Print Range(\"A1\").Text; Range(\"A1\").Font.Bold; Range(\"A1\").Interior.Color; Range(\"A1\").ColumnWidth\n"
            "Range(\"G1\") = 3: Range(\"G2\") = 1: Range(\"G3\") = 2\nRange(\"G1:G3\").Sort Key1:=Range(\"G1\"), Order1:=xlDescending, Header:=xlNo\n"
            "Debug.Print Range(\"G1\") & Range(\"G2\") & Range(\"G3\")\n"
            "Dim hit\nSet hit = Range(\"A1:G9\").Find(\"2\", LookAt:=xlWhole)\nDebug.Print hit.Address\nSet hit = Range(\"A1:G9\").FindNext(hit)\nDebug.Print hit.Address\n"
            "Debug.Print Range(\"A1:G9\").Find(\"zzz\") Is Nothing"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("=A1+A3 3 "), QStringLiteral("=A1+A2"), QStringLiteral("=C1+C2"),
                                       QStringLiteral("False 3 "), QStringLiteral("True"), QStringLiteral("1.00True 255  20 "),
                                       QStringLiteral("321"), QStringLiteral("$A$2"), QStringLiteral("$C$2"), QStringLiteral("True")}));
        const Calc::CellStyle *style = f.wb.style(f.wb.sheetAt(0).styleIdAt({0, 0}));
        QVERIFY(style && style->bold && style->bg == Calc::Rgb({255, 0, 0}) && style->alignment == 1);
        QCOMPARE(f.wb.sheetAt(0).columnWidth(0), 145.0);
    }

    void sheetsNamesAndFunctions()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim ws\nSet ws = Worksheets.Add(After:=Worksheets(1))\nws.Name = \"Data\"\nws.Range(\"A1:A3\").Value = 4\n"
            "Debug.Print Worksheets.Count; ActiveSheet.Name; Worksheets(2).Name; Sheets(\"Data\").Index\n"
            "Dim list\nFor Each ws In Worksheets: list = list & ws.Name & \";\": Next\nDebug.Print list\n"
            "Names.Add \"Total\", \"=Data!$A$1:$A$3\"\nDebug.Print Range(\"Total\").Address(External:=False); WorksheetFunction.Sum(Range(\"Total\"))\n"
            "Debug.Print Application.WorksheetFunction.Max(1, 7, 3); WorksheetFunction.VLookup(4, Range(\"Data!A1:A3\"), 1, False)\n"
            "On Error Resume Next\nDebug.Print WorksheetFunction.Match(99, Range(\"Total\"), 0)\nDebug.Print Err.Number\nOn Error GoTo 0\n"
            "Debug.Print Evaluate(\"SUM(Data!A1:A2)\"); [Data!A1].Value; Intersect(Range(\"A1:C3\"), Range(\"B2:D4\")).Address\n"
            "Worksheets(\"Data\").Delete\nDebug.Print Worksheets.Count; ThisWorkbook.Name; Application.Version"))));
        QCOMPARE(f.run(), (QStringList{QStringLiteral(" 2 DataData 2 "), QStringLiteral("Sheet1;Data;"), QStringLiteral("$A$1:$A$3 12 "),
                                       QStringLiteral(" 7  4 "), QStringLiteral(" 1004 "), QStringLiteral(" 8  4 $B$2:$C$3"),
                                       QStringLiteral(" 1 Budget.xlsm16.0")}));
    }

    void applicationAndInteraction()
    {
        Fixture f;
        f.answers = {7};
        f.inputs = {QStringLiteral("42")};
        QVERIFY(f.load(macro(QStringLiteral(
            "Application.StatusBar = \"Working\"\nApplication.ScreenUpdating = False\n"
            "If MsgBox(\"Continue?\", vbYesNo) = vbNo Then Debug.Print \"no\"\n"
            "Debug.Print Application.InputBox(\"Number\", Type:=1) + 1\nApplication.Run \"Other\", 3\n"
            "Application.StatusBar = False\nRange(\"B2\").Select\nDebug.Print Selection.Address; ActiveCell.Row\n"
            "Debug.Print Application.Calculation = xlCalculationAutomatic\n"))
                       + QStringLiteral("Sub Other(n)\nDebug.Print \"other\"; n\nEnd Sub\n")));
        QCOMPARE(f.run(), (QStringList{QStringLiteral("no"), QStringLiteral(" 43 "), QStringLiteral("other 3 "),
                                       QStringLiteral("$B$2 2 "), QStringLiteral("True")}));
        QCOMPARE(f.status, (QStringList{QStringLiteral("Working"), QString()}));
        QVERIFY(f.session->screenUpdating()); // restored after the run
        QCOMPARE(f.session->selection(), (Calc::CellRange{{1, 1}, {1, 1}}));
        QCOMPARE(f.changes, 0); // nothing changed, no undo step
    }

    void eventsAndUdfs();
    void protectionAndRefusals();
    void editableRangesKeepContentAndFormattingPermissionsSeparate()
    {
        Fixture f;
        const auto module = macro(QStringLiteral("Range(\"A1\").Value = 1")) + QStringLiteral(
            "Sub FormatCell()\nRange(\"A1\").Font.Bold = True\nEnd Sub\n"
            "Sub ClearFormat()\nRange(\"A1\").ClearFormats\nEnd Sub\n"
            "Sub Cycle()\nActiveSheet.Unprotect\nActiveSheet.Protect\nRange(\"A1\").Value = 2\nEnd Sub\n");
        QVERIFY(f.load(module));
        Calc::SheetProtection p; p.enabled = true;
        f.wb.sheetAt(0).setProtection(p);
        Calc::ProtectedRange range; range.name = QStringLiteral("Inputs"); range.areas = {{{0, 0}, {0, 0}}};
        f.wb.sheetAt(0).setProtectedRanges({range});
        QVERIFY(f.run().isEmpty()); // passwordless definitions work without an application callback
        QCOMPARE(f.wb.cellValue(0, 0, 0), Calc::Value(1.0));
        Calc::setProtectedRangePassword(&range, QStringLiteral("secret"));
        f.wb.sheetAt(0).setProtectedRanges({range});
        QVERIFY(f.run().last().startsWith(QLatin1String("ERROR 1004:")));
        bool granted = true; int protectionChanges = 0;
        f.authorizeCells = [&](qint32 s, const Calc::CellRange &area) { return granted && s == 0 && area == range.areas.first(); };
        f.protectionChanging = [&](qint32) { granted = false; ++protectionChanges; };
        QVERIFY(f.load(module));
        QVERIFY(f.run().isEmpty());
        QVERIFY(f.run(QStringLiteral("FormatCell")).last().startsWith(QLatin1String("ERROR 1004:")));
        QVERIFY(f.run(QStringLiteral("ClearFormat")).last().startsWith(QLatin1String("ERROR 1004:")));
        QVERIFY(f.run(QStringLiteral("Cycle")).last().startsWith(QLatin1String("ERROR 1004:")));
        QCOMPARE(protectionChanges, 2);
        QCOMPARE(f.wb.cellValue(0, 0, 0), Calc::Value(1.0));
        p.formatCells = false; f.wb.sheetAt(0).setProtection(p);
        QVERIFY(f.run(QStringLiteral("FormatCell")).isEmpty());
    }
    void everyRunTakesItsUndoSnapshot();
};

void CalcVbaObjectTest::eventsAndUdfs()
{
    Fixture f;
    const QString sheet = QStringLiteral(
        "Private Sub Worksheet_Change(ByVal Target As Range)\nIf Target.Column = 1 Then\nApplication.EnableEvents = False\n"
        "Target.Offset(0, 1).Value = Target.Value * 10\nApplication.EnableEvents = True\nEnd If\nEnd Sub\n");
    const QString book = QStringLiteral(
        "Private Sub Workbook_Open()\nDebug.Print \"opened\"\nEnd Sub\n"
        "Private Sub Workbook_BeforeSave(ByVal SaveAsUI As Boolean, Cancel As Boolean)\nCancel = Range(\"Z1\").Value = \"block\"\nEnd Sub\n");
    const QString module = QStringLiteral(
        "Public Function Twice(x)\nTwice = x * 2\nEnd Function\n"
        "Public Function Spin()\nDo\nLoop\nEnd Function\n"
        "Public Function Sneaky()\nRange(\"Q1\").Value = 1\nSneaky = 1\nEnd Function\n"
        "Public Function Area(r As Range)\nArea = r.Rows.Count * r.Columns.Count\nEnd Function\n"
        "Sub Main()\nRange(\"A1\").Value = 3\nEnd Sub\n");
    QVERIFY(f.load(module, sheet, book));
    QVERIFY(f.session->fireWorkbookOpen());
    QCOMPARE(f.printed, QStringList{QStringLiteral("opened")});
    // A macro's write fires Worksheet_Change, which writes next door.
    QCOMPARE(f.run(), QStringList());
    QCOMPARE(f.number(0, 1), 30.0);
    // So does the window's edit, through fireSheetChange.
    f.wb.setCellInput(0, {1, 0}, QStringLiteral("4"));
    QVERIFY(f.session->fireSheetChange(0, {{1, 0}, {1, 0}}));
    QCOMPARE(f.number(1, 1), 40.0);
    bool cancel = false;
    QVERIFY(f.session->fireBeforeSave(false, &cancel));
    QVERIFY(!cancel);
    f.wb.setCellInput(0, {0, 25}, QStringLiteral("block"));
    QVERIFY(f.session->fireBeforeSave(false, &cancel));
    QVERIFY(cancel);
    // User-defined functions, recalculated with their arguments.
    f.wb.setUserFunctions(f.session->userFunctions(300));
    f.wb.setCellInput(0, {4, 4}, QStringLiteral("=Twice(A1)+1"));
    QCOMPARE(f.number(4, 4), 7.0);
    f.wb.setCellInput(0, {0, 0}, QStringLiteral("10"));
    QCOMPARE(f.number(4, 4), 21.0);
    f.wb.setCellInput(0, {5, 4}, QStringLiteral("=Area(A1:C4)"));
    QCOMPARE(f.number(5, 4), 12.0);
    // A runaway function is stopped by the budget; a function that writes fails.
    f.wb.setCellInput(0, {6, 4}, QStringLiteral("=Spin()"));
    QVERIFY(std::get<Calc::Err>(f.cell(6, 4)) == Calc::Err::Value);
    QVERIFY(f.session->lastFunctionProblem().contains(QLatin1String("took too long")));
    f.wb.setCellInput(0, {7, 4}, QStringLiteral("=Sneaky()"));
    QVERIFY(std::get<Calc::Err>(f.cell(7, 4)) == Calc::Err::Value);
    QVERIFY(std::holds_alternative<std::monostate>(f.cell(0, 16)));
    // Without the provider (macros not enabled) the name is unknown.
    f.wb.setUserFunctions(nullptr);
    QVERIFY(std::get<Calc::Err>(f.cell(4, 4)) == Calc::Err::Name);
}

void CalcVbaObjectTest::protectionAndRefusals()
{
    Fixture f;
    QVERIFY(f.load(macro(QStringLiteral("Range(\"A1\").Value = 1")) + QStringLiteral(
                       "Sub OpenOther()\nWorkbooks.Open \"x.xlsx\"\nEnd Sub\n"
                       "Sub Timer2()\nApplication.OnTime Now, \"Main\"\nEnd Sub\n"
                       "Sub Partial()\nRange(\"A1:B1\").Insert\nEnd Sub\n"
                       "Sub Many()\nRange(\"A1,C3\").Select\nEnd Sub\n")));
    Calc::SheetProtection p;
    p.enabled = true;
    f.wb.sheetAt(0).setProtection(p);
    QVERIFY(f.run().last().startsWith(QLatin1String("ERROR 1004: The cell or chart you're trying to change is on a protected sheet")));
    QCOMPARE(f.changes, 0);
    f.wb.sheetAt(0).setProtection(Calc::SheetProtection());
    QVERIFY(f.run(QStringLiteral("OpenOther")).last().contains(QLatin1String("file access")));
    QVERIFY(f.run(QStringLiteral("Timer2")).last().contains(QLatin1String("OnTime")));
    QVERIFY(f.run(QStringLiteral("Partial")).last().contains(QLatin1String("EntireRow")));
    QVERIFY(f.run(QStringLiteral("Many")).isEmpty());
    QCOMPARE(f.session->selectionAreas().size(), 2);
}

// The first change of EVERY top-level run asks for the undo snapshot (a
// session lives across runs), an event the window raises is a run of its
// own, and ThisWorkbook.Saved = False does not hide a change from undo.
void CalcVbaObjectTest::everyRunTakesItsUndoSnapshot()
{
    Fixture f;
    QVERIFY(f.load(QStringLiteral("Sub One()\n    Range(\"A1\").Value = 1\n    Range(\"A2\").Value = 2\nEnd Sub\n"
                                  "Sub Two()\n    ThisWorkbook.Saved = False\n    Range(\"B1\").Value = 3\nEnd Sub\n"
                                  "Sub Look()\n    Debug.Print ThisWorkbook.Saved\n    Range(\"C1\").Value = 1\n"
                                  "    Debug.Print ThisWorkbook.Saved\n    ThisWorkbook.Saved = True\n    Debug.Print ThisWorkbook.Saved\nEnd Sub\n"),
                   QStringLiteral("Private Sub Worksheet_Change(ByVal Target As Range)\n"
                                  "    If Target.Address = \"$E$1\" Then Range(\"F1\").Value = 5\nEnd Sub\n")));
    QCOMPARE(f.run(QStringLiteral("One")), QStringList());
    QCOMPARE(f.changes, 1);
    QCOMPARE(f.run(QStringLiteral("Two")), QStringList());
    QCOMPARE(f.changes, 2);
    QCOMPARE(f.number(0, 1), 3.0);
    Vba::RunResult r;
    QVERIFY(f.session->fireSheetChange(0, {{0, 4}, {0, 4}}, &r));
    QVERIFY(r.ok);
    QCOMPARE(f.number(0, 5), 5.0);
    QCOMPARE(f.changes, 3);
    QCOMPARE(f.run(QStringLiteral("Look")), (QStringList{QStringLiteral("True"), QStringLiteral("False"), QStringLiteral("True")}));
    QCOMPARE(f.changes, 4);
}

QTEST_GUILESS_MAIN(CalcVbaObjectTest)
#include "tst_calc_vba.moc"
