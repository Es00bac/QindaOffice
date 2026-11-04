// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_vba_fixture.h"
#include "cell_clip.h"
#include "parser.h"
using namespace CalcVbaTest;
namespace T=QindaOffice::CalcTransfer;
class CalcVbaTransferTest : public QObject {
    Q_OBJECT
private slots:
    void crossSheetCutMovesHeldRangesAndFiresBothChangeEvents()
    {
        Fixture f; f.wb.addSheet(QStringLiteral("Other")); f.wb.setCellInput(0,{0,0},QStringLiteral("7"));
        QVERIFY(f.load(macro(QStringLiteral(
            "Dim held As Range, font As Object, found As Range\nSet held=Range(\"A1\")\nSet font=held.Font\nSet found=held.Find(7)\n"
            "held.Cut Worksheets(2).Range(\"C3\")\nfont.Bold=True\n"
            "Debug.Print held.Worksheet.Name; held.Address; held.Value; held.Font.Bold\nDebug.Print held.FindNext(found).Address\n"
            "Application.EnableEvents=False\nWorksheets(2).Rows(1).Insert\nDebug.Print held.Address\n"
            "ActiveSheet.Delete\nDebug.Print held.Worksheet.Name; held.Address; held.Value")),{},
            QStringLiteral("Private Sub Workbook_SheetChange(ByVal Sh As Object, ByVal Target As Range)\n"
                           "Debug.Print Sh.Name; Target.Address\nEnd Sub\n")));
        QCOMPARE(f.run(),(QStringList{QStringLiteral("Sheet1$A$1"),QStringLiteral("Other$C$3"),
            QStringLiteral("Other$C$3 7 True"),QStringLiteral("$C$3"),QStringLiteral("$C$4"),QStringLiteral("Other$C$4 7 ")}));
        QCOMPARE(f.wb.sheetCount(),1); QCOMPARE(f.cell(0,0),Calc::Value()); QCOMPARE(f.number(3,2,0),7.0);
    }
    void worksheetFunctionsCannotChangeTheClipboard()
    {
        Fixture f; QVERIFY(f.load(QStringLiteral("Function CopyCell()\nRange(\"A1\").Copy\nCopyCell=1\nEnd Function\n"
            "Sub Main()\nDebug.Print Application.CutCopyMode\nEnd Sub\n")));
        f.wb.setUserFunctions(f.session->userFunctions()); f.wb.setCellInput(0,{0,1},QStringLiteral("=CopyCell()"));
        QCOMPARE(f.cell(0,1),Calc::Value(Calc::Err::Value)); QCOMPARE(f.run(),(QStringList{QStringLiteral(" 0 ")})); QCOMPARE(f.changes,0);
    }
    void pendingCutCannotRetargetADeletedSheet()
    {
        Fixture f; f.wb.addSheet(QStringLiteral("Other"));
        QVERIFY(f.load(macro(QStringLiteral("Range(\"A1\")=7\nRange(\"A1\").Cut\nActiveSheet.Delete\n"
            "Worksheets.Add\nRange(\"A1\")=99\nActiveSheet.Paste Destination:=Range(\"C1\")"))));
        QVERIFY(f.run().last().startsWith(QLatin1String("ERROR 424:")));
        QCOMPARE(f.cell(0,2,f.session->activeSheet()),Calc::Value()); QCOMPARE(f.cell(0,0,f.session->activeSheet()),Calc::Value(99.0));
    }
    void sameSheetCutMovesReferencesAndAnnotations()
    {
        Fixture f; f.wb.sheetAt(0).setCommentAt({1,0},{{},QStringLiteral("Moves")});
        QVERIFY(f.load(macro(QStringLiteral("Range(\"A1\")=5\nRange(\"A2\").Formula=\"=A1*2\"\nRange(\"F1\").Formula=\"=$A$2\"\n"
            "Range(\"A2\").Cut Range(\"C5\")\nDebug.Print Range(\"F1\").Formula; Range(\"C5\").Formula"))));
        QCOMPARE(f.run(),(QStringList{QStringLiteral("=$C$5=A1*2")}));
        QCOMPARE(f.cell(1,0),Calc::Value()); QVERIFY(!f.wb.sheetAt(0).commentAt({1,0})); QVERIFY(f.wb.sheetAt(0).commentAt({4,2}));
        QCOMPARE(f.number(4,2),10.0);
    }
    void projectedCopyUsesSourceAddressesAndKeepsSnapshot()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Range(\"A1\")=1\nRange(\"C1\")=2\nRange(\"A3\")=3\nRange(\"C3\")=4\n"
            "Range(\"C1\").Formula=\"=A1+$A$1\"\nRange(\"A1,C1,A3,C3\").Copy\n"
            "Range(\"A3\")=99\nRange(\"F5\").PasteSpecial\nDebug.Print Range(\"G5\").Formula; Range(\"F6\").Value\n"
            "On Error Resume Next\nRange(\"A1,C1,B2,A3,C3\").Copy\nDebug.Print Err.Number\nOn Error GoTo 0\n"
            "Range(\"J5\").PasteSpecial xlPasteValues\nDebug.Print Range(\"J6\").Value; Application.CutCopyMode"))));
        QCOMPARE(f.run(),(QStringList{QStringLiteral("=E5+$A$1 3 "),QStringLiteral(" 1004 "),QStringLiteral(" 3  1 ")}));
        QCOMPARE(f.number(4,5),1.0); QCOMPARE(f.number(5,6),4.0); QCOMPARE(f.number(2,0),99.0);
    }
    void everyPasteModeAndArithmeticIsAvailable_data()
    {
        QTest::addColumn<QString>("mode");
        for (const auto *name : {"xlPasteAll","xlPasteAllExceptBorders","xlPasteAllMergingConditionalFormats","xlPasteAllUsingSourceTheme",
            "xlPasteColumnWidths","xlPasteComments","xlPasteFormats","xlPasteFormulas","xlPasteFormulasAndNumberFormats",
            "xlPasteValidation","xlPasteValues","xlPasteValuesAndNumberFormats"}) QTest::newRow(name)<<QString::fromLatin1(name);
    }
    void everyPasteModeAndArithmeticIsAvailable()
    {
        QFETCH(QString,mode); Fixture f;
        f.wb.sheetAt(0).setCommentAt({0,0},{{},QStringLiteral("Note")});
        Calc::CellStyle style; style.bold=true; style.numberFormat=QStringLiteral("0.00");
        f.wb.sheetAt(0).setStyleIdAt({0,0},f.wb.addStyle(style)); f.wb.sheetAt(0).setColumnWidth(0,150);
        Calc::ValidationRule rule; rule.range={{0,0},{0,0}}; rule.kind=Calc::ValidationRule::Kind::WholeNumber; rule.formula1=QStringLiteral("1"); rule.formula2=QStringLiteral("10");
        f.wb.sheetAt(0).setValidations({rule});
        QVERIFY(f.load(macro(QStringLiteral("Range(\"A1\")=2\nRange(\"A1\").Copy\nRange(\"C1\").PasteSpecial Paste:=%1\n").arg(mode))));
        const auto result=f.run(); QVERIFY2(result.isEmpty(),qPrintable(result.join(QLatin1Char('\n'))));
        if(mode==QLatin1String("xlPasteComments")) { QVERIFY(f.wb.sheetAt(0).commentAt({0,2})); QCOMPARE(f.cell(0,2),Calc::Value()); }
        if(mode==QLatin1String("xlPasteFormats")) { QVERIFY(f.wb.style(f.wb.sheetAt(0).styleIdAt({0,2}))->bold); QCOMPARE(f.cell(0,2),Calc::Value()); }
        if(mode==QLatin1String("xlPasteColumnWidths")) QCOMPARE(f.wb.sheetAt(0).columnWidth(2),150.0);
        if(mode==QLatin1String("xlPasteValidation")) QVERIFY(f.wb.sheetAt(0).validationAt({0,2}));
        if(mode==QLatin1String("xlPasteValuesAndNumberFormats")) { QCOMPARE(f.number(0,2),2.0); const auto *st=f.wb.style(f.wb.sheetAt(0).styleIdAt({0,2})); QVERIFY(!st->bold); QCOMPARE(st->numberFormat,QStringLiteral("0.00")); }
    }
    void operationsSkipBlanksTransposeAndOverlap()
    {
        Fixture f;
        QVERIFY(f.load(macro(QStringLiteral(
            "Range(\"A1\")=2\nRange(\"A2\")=3\nRange(\"B2\")=4\nRange(\"A1:B2\").Copy\nRange(\"E1:F2\")=10\n"
            "Range(\"E1\").PasteSpecial Paste:=xlPasteValues, Operation:=xlPasteSpecialOperationAdd, SkipBlanks:=True, Transpose:=True\n"
            "Debug.Print Range(\"E1\").Value; Range(\"F1\").Value; Range(\"E2\").Value; Range(\"F2\").Value\n"
            "Range(\"A1\").Copy\nRange(\"H1\")=20\nRange(\"H1\").PasteSpecial Operation:=xlPasteSpecialOperationSubtract\n"
            "Range(\"H1\").PasteSpecial Operation:=xlPasteSpecialOperationMultiply\nRange(\"H1\").PasteSpecial Operation:=xlPasteSpecialOperationDivide\n"
            "Debug.Print Range(\"H1\").Value\nRange(\"A1,A2\").Copy Range(\"A2\")"))));
        QCOMPARE(f.run(),(QStringList{QStringLiteral(" 12  13  10  14 "),QStringLiteral(" 18 ")}));
        QCOMPARE(f.number(0,0),2.0); QCOMPARE(f.number(1,0),2.0); QCOMPARE(f.number(2,0),3.0);
    }
    void preflightAndInterfaceOnlyComments()
    {
        Fixture f; f.wb.setCellValue(0,{0,0},7.0); f.wb.sheetAt(0).setCommentAt({0,0},{{},QStringLiteral("Note")});
        const auto ast=Calc::parseFormula(QStringLiteral("SEQUENCE(2)")); f.wb.installArrayFormula(0,{{0,2},{1,2}},ast.root,QStringLiteral("SEQUENCE(2)"));
        QVERIFY(f.load(macro(QStringLiteral("Range(\"A1\").Copy Range(\"C1\")"))));
        QVERIFY(f.run().last().startsWith(QLatin1String("ERROR 1004:"))); QCOMPARE(f.changes,0);
        QVERIFY(f.load(macro(QStringLiteral("ActiveSheet.Protect UserInterfaceOnly:=True\nRange(\"A1\").Copy Range(\"E1\")"))));
        QVERIFY(f.run().isEmpty()); QVERIFY(f.wb.sheetAt(0).commentAt({0,4})); QCOMPARE(f.number(0,4),7.0);
    }
};
QTEST_GUILESS_MAIN(CalcVbaTransferTest)
#include "tst_calc_vba_transfer.moc"
