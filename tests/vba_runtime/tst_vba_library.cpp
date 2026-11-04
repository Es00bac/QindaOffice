// SPDX-License-Identifier: GPL-3.0-or-later
// M114 (D-131): the VBA library — strings, math, conversion, dates,
// Format and its named formats, arrays and information functions, each
// against values worked out by hand from VBA's documentation (en-US).

#include "vba_builtins.h"
#include "vba_source.h"
#include "vba_test_host.h"

using namespace VbaTest;

namespace {
// The printed value of one expression.
QString value(const QString &expression)
{
    const QStringList out = run(QStringLiteral("Sub Main()\nDebug.Print ") + expression + QStringLiteral("\nEnd Sub\n"));
    return out.isEmpty() ? QString() : out.join(QLatin1Char('\n'));
}
} // namespace

class VbaLibraryTest : public QObject {
    Q_OBJECT
private slots:
    void functions_data()
    {
        QTest::addColumn<QString>("expression");
        QTest::addColumn<QString>("expected");
        const auto row = [](const char *expr, const char *expected) {
            QTest::newRow(expr) << QString::fromUtf8(expr) << QString::fromUtf8(expected);
        };
        // Strings.
        row("Len(\"hello\"); Left(\"hello\", 2); Right(\"hello\", 3); Mid(\"hello\", 2, 3); Mid(\"hello\", 4)", " 5 helloelllo");
        row("InStr(\"abcabc\", \"c\"); InStr(4, \"abcabc\", \"c\"); InStr(\"abc\", \"z\"); InStrRev(\"abcabc\", \"b\")", " 3  6  0  5 ");
        row("Replace(\"a-b-c\", \"-\", \"+\"); Replace(\"aaaa\", \"a\", \"b\", 2, 2); Replace(\"AbA\", \"a\", \"x\", , , vbTextCompare)", "a+b+cbbaxbx");
        row("\"[\" & Trim(\"  x  \") & \"|\" & LTrim(\" y\") & \"|\" & RTrim(\"z \") & \"]\"", "[x|y|z]");
        row("UCase(\"ab\"); LCase(\"CD\"); StrComp(\"a\", \"B\"); StrComp(\"a\", \"A\", vbTextCompare); StrReverse(\"abc\")", "ABcd 1  0 cba");
        row("\"[\" & Space(2) & String(3, \"x\") & String(2, 65) & \"]\"; Asc(\"A\"); Chr(66); ChrW(8364)", "[  xxxAA] 65 B€");
        row("Join(Split(\"a,b,,c\", \",\"), \"|\"); UBound(Split(\"a b c\")); Split(\"a,b,c\", \",\", 2)(1); UBound(Split(\"\"))", "a|b||c 2 b,c-1 ");
        row("Join(Filter(Array(\"apple\", \"berry\", \"grape\"), \"ap\"), \",\"); StrConv(\"hello world\", vbProperCase)", "apple,grapeHello World");
        // Math.
        row("Abs(-3); Sgn(-2.5); Int(-2.5); Fix(-2.5); Int(2.7)", " 3 -1 -3 -2  2 ");
        row("Round(2.5); Round(3.5); Round(2.345, 2); Round(-1.5); Sqr(16); Exp(0); Log(Exp(2))", " 2  4  2.34 -2  4  1  2 ");
        row("Round(Sin(0), 3); Round(Cos(0), 3); Round(Atn(1) * 4, 5); Hex(255); Oct(8); Hex(-1)", " 0  1  3.14159 FF10FFFF");
        row("Val(\"  12.5abc\"); Val(\"&H1F\"); Val(\"abc\"); Str(5); Str(-5)", " 12.5  31  0  5-5");
        // Conversion.
        row("CInt(\"12\"); CLng(2.5); CDbl(\"1.5\"); CStr(1.5); CBool(\"True\"); CBool(0); CByte(255)", " 12  2  1.5 1.5TrueFalse 255 ");
        row("TypeName(CCur(1.23456)); CCur(1.23456); TypeName(CSng(1)); TypeName(CVErr(2042)); IsError(CVErr(2042))", "Currency 1.2346 SingleErrorTrue");
        row("CDate(\"2024-03-05\"); CDate(\"3/5/2024 14:30\"); CDate(45000)", "3/5/20243/5/2024 2:30:00 PM3/15/2023");
        row("IIf(1 > 2, \"y\", \"n\"); Choose(2, \"a\", \"b\", \"c\"); Switch(False, 1, True, 2); RGB(255, 0, 0); RGB(0, 0, 255)", "nb 2  255  16711680 ");
        // Dates.
        row("Year(#7/4/2025#); Month(#7/4/2025#); Day(#7/4/2025#); Weekday(#7/4/2025#); WeekdayName(6); MonthName(7, True)", " 2025  7  4  6 FridayJul");
        row("Hour(#3:45:10 PM#); Minute(#3:45:10 PM#); Second(#3:45:10 PM#); TimeSerial(1, 30, 0); DateValue(\"July 4, 2025\")", " 15  45  10 1:30:00 AM7/4/2025");
        row("DateAdd(\"d\", 10, #12/25/2024#); DateAdd(\"yyyy\", 1, #2/29/2024#); DateDiff(\"m\", #1/31/2024#, #2/1/2024#); DateDiff(\"yyyy\", #12/31/2024#, #1/1/2025#)", "1/4/20252/28/2025 1  1 ");
        row("DatePart(\"q\", #8/15/2024#); DatePart(\"y\", #2/1/2024#); IsDate(\"2024-02-30\"); IsDate(\"2024-02-29\")", " 3  32 FalseTrue");
        // Format.
        row("Format(1234.567, \"#,##0.00\"); Format(0.256, \"0.0%\"); Format(5, \"000\"); Format(-3.14159, \"0.00\")", "1,234.5725.6%005-3.14");
        row("Format(1234.5, \"Currency\"); Format(-2, \"Currency\"); Format(1234.5, \"Standard\"); Format(0.5, \"Percent\"); Format(1, \"Yes/No\")", "$1,234.50($2.00)1,234.5050.00%Yes");
        row("Format(#3/9/2024 14:05:07#, \"yyyy-mm-dd hh:nn:ss\"); Format(#3/9/2024#, \"dddd, mmmm d\"); Format(#3/9/2024#, \"ddd mmm yy\")", "2024-03-09 14:05:07Saturday, March 9Sat Mar 24");
        row("Format(#3/9/2024 14:05#, \"h:mm AM/PM\"); Format(#3/9/2024#, \"Short Date\"); Format(#3/9/2024#, \"Long Date\")", "2:05 PM3/9/2024Saturday, March 9, 2024");
        row("Format(5551234567, \"(###) ###-####\"); Format(12345.678, \"0.00E+00\"); Format(\"abc\", \">\"); Format(0, \"0.00;(0.00);zero\")", "(555) 123-45671.23E+04ABCzero");
        row("FormatNumber(1234.5); FormatNumber(-0.5, 1, vbFalse); FormatCurrency(-12.3); FormatPercent(0.1234, 1); FormatDateTime(#3/9/2024#, vbLongDate)", "1,234.50-.5($12.30)12.3%Saturday, March 9, 2024");
        // Arrays and information.
        row("UBound(Array(1, 2, 3)); LBound(Array()); UBound(Array()); IsArray(Array()); TypeName(Array(1))", " 2  0 -1 TrueVariant()");
        row("IsNumeric(\"12.5\"); IsNumeric(\"12a\"); IsEmpty(Empty); IsNull(Null); IsObject(Nothing); TypeName(Nothing)", "TrueFalseTrueTrueTrueNothing");
        row("VarType(1); VarType(1&); VarType(1.5); VarType(\"s\"); VarType(True); VarType(Array(1)); VarType(Empty)", " 2  3  5  8  11  8204  0 ");
        row("TypeName(1); TypeName(70000); TypeName(1.5!); TypeName(#1/1/2024#); TypeName(\"\"); TypeName(Empty); TypeName(Null)", "IntegerLongSingleDateStringEmptyNull");
    }
    void functions()
    {
        QFETCH(QString, expression);
        QFETCH(QString, expected);
        QCOMPARE(value(expression), expected);
    }

    void errorsFromFunctions()
    {
        QCOMPARE(value(QStringLiteral("Left(\"a\", -1)")), QStringLiteral("ERROR 5: Invalid procedure call or argument"));
        QCOMPARE(value(QStringLiteral("Mid(\"a\", 0)")), QStringLiteral("ERROR 5: Invalid procedure call or argument"));
        QCOMPARE(value(QStringLiteral("Log(0)")), QStringLiteral("ERROR 5: Invalid procedure call or argument"));
        QCOMPARE(value(QStringLiteral("CInt(40000)")), QStringLiteral("ERROR 6: Overflow"));
        QCOMPARE(value(QStringLiteral("CLng(\"x\")")), QStringLiteral("ERROR 13: Type mismatch"));
        QCOMPARE(value(QStringLiteral("UBound(1)")), QStringLiteral("ERROR 13: Type mismatch"));
        QCOMPARE(value(QStringLiteral("Len(Null)")), QStringLiteral("Null"));
        QCOMPARE(value(QStringLiteral("Environ(\"HOME\")")).left(9), QStringLiteral("ERROR 70:"));
    }

    void sourceText()
    {
        // The editor's view hides the header and the procedure attributes;
        // merging puts them back for the procedures that remain.
        const QString stored = QStringLiteral(
            "VERSION 1.0 CLASS\nBEGIN\n  MultiUse = -1  'True\nEND\nAttribute VB_Name = \"Class1\"\nAttribute VB_Exposed = False\n"
            "Sub Macro1()\nAttribute Macro1.VB_Description = \"Totals\"\nAttribute Macro1.VB_ProcData.VB_Invoke_Func = \"k\\n14\"\n"
            "    Range(\"A1\") = 1\nEnd Sub\n\nSub Other()\nAttribute Other.VB_Description = \"x\"\nEnd Sub\n");
        const QString visible = visibleCode(stored);
        QCOMPARE(visible, QStringLiteral("Sub Macro1()\n    Range(\"A1\") = 1\nEnd Sub\n\nSub Other()\nEnd Sub\n"));
        const QString edited = QStringLiteral("Sub Macro1()\n    Range(\"A1\") = 2\nEnd Sub\n");
        const QString merged = mergeVisibleCode(stored, edited);
        QVERIFY(merged.startsWith(QLatin1String("VERSION 1.0 CLASS\n")));
        QVERIFY(merged.contains(QLatin1String("Sub Macro1()\nAttribute Macro1.VB_Description = \"Totals\"\n")));
        QVERIFY(!merged.contains(QLatin1String("Other")));
        QCOMPARE(visibleCode(merged), edited);
        const MacroOptions options = macroOptions(stored, QStringLiteral("macro1"));
        QCOMPARE(options.description, QStringLiteral("Totals"));
        QCOMPARE(options.shortcut, QLatin1Char('k'));
        const QString changed = withMacroOptions(stored, QStringLiteral("Macro1"), MacroOptions{QStringLiteral("New \"one\""), QLatin1Char('Q')});
        QCOMPARE(macroOptions(changed, QStringLiteral("Macro1")).description, QStringLiteral("New \"one\""));
        QCOMPARE(macroOptions(changed, QStringLiteral("Macro1")).shortcut, QLatin1Char('Q'));
        QVERIFY(changed.contains(QLatin1String("Attribute Macro1.VB_ProcData.VB_Invoke_Func = \"Q\\n14\"")));
        const QString cleared = withMacroOptions(changed, QStringLiteral("Macro1"), MacroOptions{});
        QVERIFY(!cleared.contains(QLatin1String("Macro1.VB_")));
        QCOMPARE(procedureLines(stored, QStringLiteral("Other")), (std::optional<QPair<int, int>>({12, 14})));
        QVERIFY(!withoutProcedure(stored, QStringLiteral("Macro1")).contains(QLatin1String("Range")));
        QVERIFY(withProcedure(newModuleCode(NewModuleKind::Standard, QStringLiteral("Module2")), QStringLiteral("Sub X()\nEnd Sub\n"))
                    == QStringLiteral("Attribute VB_Name = \"Module2\"\nSub X()\nEnd Sub\n"));
        QVERIFY(newModuleCode(NewModuleKind::Worksheet, QStringLiteral("Sheet2")).contains(QLatin1String("00020820")));
    }

    void formatDirectly()
    {
        QCOMPARE(formatValue(Value::number(0.5), QStringLiteral("0%")), QStringLiteral("50%"));
        QCOMPARE(formatValue(Value::number(1e6), QStringLiteral("#,##0")), QStringLiteral("1,000,000"));
        QCOMPARE(formatValue(Value::string(QStringLiteral("x")), QStringLiteral("@@@")), QStringLiteral("  x"));
        QCOMPARE(formatValue(Value::number(2.5), QStringLiteral("0")), QStringLiteral("3")); // half away from zero
        QCOMPARE(formatValue(Value::number(-0.004), QStringLiteral("0.00")), QStringLiteral("0.00"));
        QCOMPARE(formatValue(Value(), QString()), QString());
        QCOMPARE(formatValue(Value::number(3.5), QString()), QStringLiteral("3.5"));
    }
};

QTEST_GUILESS_MAIN(VbaLibraryTest)
#include "tst_vba_library.moc"
