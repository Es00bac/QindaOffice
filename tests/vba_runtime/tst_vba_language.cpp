// SPDX-License-Identifier: GPL-3.0-or-later
// M114 (D-131): the VBA language through the interpreter — declarations,
// types and coercions, operators, control flow, procedures (ByRef, ByVal,
// Optional, ParamArray), arrays, Type blocks, class modules, error
// handling (On Error GoTo / Resume Next / Resume, Err), With, GoTo,
// conditional compilation, Option Explicit, the budget and Stop. Each case
// runs Sub Main of Module1 and compares the Debug.Print lines with values
// worked out by hand from VBA's documented rules.

#include "vba_test_host.h"

using namespace VbaTest;

namespace {
QString main(const QString &body)
{
    return QStringLiteral("Sub Main()\n") + body + QStringLiteral("\nEnd Sub\n");
}
} // namespace

class VbaLanguageTest : public QObject {
    Q_OBJECT
private slots:
    void statements_data()
    {
        QTest::addColumn<QString>("code");
        QTest::addColumn<QStringList>("expected");
        QTest::newRow("print") << main(QStringLiteral("Debug.Print 1; \"a\"; -2\nDebug.Print \"x\", \"y\""))
                               << QStringList{QStringLiteral(" 1 a-2 "), QStringLiteral("x             y")};
        QTest::newRow("integer overflow promotes in expressions") << main(QStringLiteral("Debug.Print TypeName(200 * 200), 200 * 200"))
                                                                  << QStringList{QStringLiteral("Long           40000 ")};
        QTest::newRow("typed overflow") << main(QStringLiteral("Dim i As Integer\ni = 32767\ni = i + 1"))
                                        << QStringList{QStringLiteral("ERROR 6: Overflow")};
        QTest::newRow("banker's rounding on assignment") << main(QStringLiteral("Dim a As Long, b As Long\na = 2.5: b = 3.5\nDebug.Print a; b; CInt(-2.5)"))
                                                         << QStringList{QStringLiteral(" 2  4 -2 ")};
        QTest::newRow("string + number") << main(QStringLiteral("Debug.Print \"5\" + 3; \"5\" & 3; \"a\" + \"b\""))
                                         << QStringList{QStringLiteral(" 8 53ab")};
        QTest::newRow("type mismatch") << main(QStringLiteral("Dim x As Long\nx = \"abc\""))
                                       << QStringList{QStringLiteral("ERROR 13: Type mismatch")};
        QTest::newRow("operators") << main(QStringLiteral("Debug.Print 7 \\ 2; 7 Mod 3; -7 Mod 3; 2 ^ 10; -2 ^ 2; 7 / 2"))
                                   << QStringList{QStringLiteral(" 3  1 -1  1024 -4  3.5 ")};
        QTest::newRow("logic and bits") << main(QStringLiteral("Debug.Print True And False; 6 And 3; 6 Or 3; Not 0; 5 Xor 1; Not True"))
                                        << QStringList{QStringLiteral("False 2  7 -1  4 False")};
        QTest::newRow("comparisons") << main(QStringLiteral("Debug.Print \"a\" < \"b\"; \"B\" = \"b\"; 10 > 9; \"10\" > 9; \"abc\" Like \"a*\"; \"a1\" Like \"a#\""))
                                     << QStringList{QStringLiteral("TrueFalseTrueTrueTrueTrue")};
        QTest::newRow("option compare text") << QStringLiteral("Option Compare Text\n") + main(QStringLiteral("Debug.Print \"B\" = \"b\"; InStr(\"ABC\", \"b\")"))
                                             << QStringList{QStringLiteral("True 2 ")};
        QTest::newRow("null propagation") << main(QStringLiteral("Dim v\nv = Null\nDebug.Print IsNull(v + 1); v & \"x\"; IsNull(v = 1)"))
                                          << QStringList{QStringLiteral("TruexTrue")};
        QTest::newRow("if elseif else") << main(QStringLiteral("Dim i As Integer\nFor i = 1 To 3\nIf i = 1 Then\nDebug.Print \"one\"\nElseIf i = 2 Then\nDebug.Print \"two\"\nElse\nDebug.Print \"many\"\nEnd If\nNext"))
                                        << QStringList{QStringLiteral("one"), QStringLiteral("two"), QStringLiteral("many")};
        QTest::newRow("single-line if") << main(QStringLiteral("Dim x\nx = 5\nIf x > 3 Then Debug.Print \"big\" Else Debug.Print \"small\"\nIf x < 3 Then Debug.Print \"no\": Debug.Print \"no2\""))
                                        << QStringList{QStringLiteral("big")};
        QTest::newRow("select case") << main(QStringLiteral("Dim v\nFor Each v In Array(1, 5, 12, \"m\", 99)\nSelect Case v\nCase 1, 2: Debug.Print \"low\"\nCase 3 To 10: Debug.Print \"mid\"\nCase \"a\" To \"n\": Debug.Print \"letter\"\nCase Is > 50: Debug.Print \"huge\"\nCase Else: Debug.Print \"other\"\nEnd Select\nNext"))
                                     << QStringList{QStringLiteral("low"), QStringLiteral("mid"), QStringLiteral("other"), QStringLiteral("letter"), QStringLiteral("huge")};
        QTest::newRow("for step and exit") << main(QStringLiteral("Dim i\nFor i = 10 To 1 Step -3\nDebug.Print i;\nIf i < 5 Then Exit For\nNext\nDebug.Print \"|\"; i"))
                                           << QStringList{QStringLiteral(" 10  7  4 | 4 ")};
        QTest::newRow("do loops") << main(QStringLiteral("Dim n\nDo While n < 3\nn = n + 1\nLoop\nDo\nn = n + 10\nLoop Until n > 30\nWhile n > 30\nn = n - 1\nWend\nDo\nn = n + 1\nIf n = 35 Then Exit Do\nLoop\nDebug.Print n"))
                                  << QStringList{QStringLiteral(" 35 ")};
        QTest::newRow("for each over a collection") << main(QStringLiteral("Dim c As New Collection, x\nc.Add 3\nc.Add 4, \"four\"\nc.Add 2, Before:=1\nFor Each x In c\nDebug.Print x;\nNext\nDebug.Print c(\"FOUR\"); c.Count"))
                                                    << QStringList{QStringLiteral(" 2  3  4  4  3 ")};
        QTest::newRow("goto and labels") << main(QStringLiteral("Dim i\nAgain:\ni = i + 1\nIf i < 3 Then GoTo Again\nDebug.Print i\nGoTo Done\nDebug.Print \"skipped\"\nDone:\nDebug.Print \"done\""))
                                         << QStringList{QStringLiteral(" 3 "), QStringLiteral("done")};
        QTest::newRow("with block") << main(QStringLiteral("Dim c As New Collection\nWith c\n.Add \"a\"\n.Add \"b\"\nDebug.Print .Count; .Item(2)\nEnd With"))
                                    << QStringList{QStringLiteral(" 2 b")};
        QTest::newRow("line continuation and colon") << main(QStringLiteral("Dim s As String: s = \"a\" & _\n   \"b\": Debug.Print s"))
                                                     << QStringList{QStringLiteral("ab")};
        QTest::newRow("conditional compilation") << main(QStringLiteral("#If VBA7 Then\nDebug.Print \"vba7\"\n#Else\nDebug.Print \"old\"\n#End If\n#Const DEBUGGING = 1\n#If DEBUGGING = 1 And Not Mac Then\nDebug.Print \"dbg\"\n#End If"))
                                                 << QStringList{QStringLiteral("vba7"), QStringLiteral("dbg")};
        QTest::newRow("dates") << main(QStringLiteral("Dim d As Date\nd = #1/15/2024#\nDebug.Print d; Year(d); Month(d + 31); Weekday(d)\nDebug.Print DateSerial(2024, 14, 1); DateAdd(\"m\", 1, #1/31/2024#); DateDiff(\"d\", #1/1/2024#, #3/1/2024#)"))
                               << QStringList{QStringLiteral("1/15/2024 2024  2  2 "), QStringLiteral("2/1/20252/29/2024 60 ")};
    }
    void statements()
    {
        QFETCH(QString, code);
        QFETCH(QStringList, expected);
        QCOMPARE(run(code), expected);
    }

    void procedures_data()
    {
        QTest::addColumn<QString>("code");
        QTest::addColumn<QStringList>("expected");
        QTest::newRow("byref and byval") << QStringLiteral(
            "Sub Bump(ByRef a, ByVal b)\na = a + 1\nb = b + 1\nEnd Sub\n"
            "Sub Main()\nDim x, y\nx = 1: y = 1\nBump x, y\nDebug.Print x; y\nBump (x), y\nDebug.Print x\nCall Bump(x, y)\nDebug.Print x\nEnd Sub")
                                         << QStringList{QStringLiteral(" 2  1 "), QStringLiteral(" 2 "), QStringLiteral(" 3 ")};
        QTest::newRow("functions, optional, named, paramarray") << QStringLiteral(
            "Function Add(a As Long, Optional b As Long = 10, Optional c) As Long\nIf IsMissing(c) Then c = 0\nAdd = a + b + c\nEnd Function\n"
            "Function Total(ParamArray xs()) As Double\nDim x\nFor Each x In xs\nTotal = Total + x\nNext\nEnd Function\n"
            "Sub Main()\nDebug.Print Add(1); Add(1, 2); Add(1, c:=5); Total(1, 2, 3.5)\nEnd Sub")
                                                                << QStringList{QStringLiteral(" 11  3  16  6.5 ")};
        QTest::newRow("recursion") << QStringLiteral("Function Fact(n As Long) As Double\nIf n <= 1 Then Fact = 1 Else Fact = n * Fact(n - 1)\nEnd Function\nSub Main()\nDebug.Print Fact(10)\nEnd Sub")
                                   << QStringList{QStringLiteral(" 3628800 ")};
        QTest::newRow("static and module variables") << QStringLiteral(
            "Private total As Long\nFunction Counter() As Long\nStatic n As Long\nn = n + 1\nCounter = n\nEnd Function\n"
            "Sub Main()\nCounter\nCounter\ntotal = Counter() * 10\nDebug.Print total; Module1.Counter\nEnd Sub")
                                                     << QStringList{QStringLiteral(" 30  4 ")};
        QTest::newRow("arrays") << QStringLiteral("Option Base 1\n") + main(QStringLiteral(
                                       "Dim a(3) As Integer, b() As String, m(1 To 2, 1 To 3), i\nFor i = 1 To 3: a(i) = i * i: Next\n"
                                       "ReDim b(0 To 1)\nb(1) = \"x\"\nReDim Preserve b(0 To 2)\nb(2) = \"y\"\nm(2, 3) = 7\n"
                                       "Debug.Print LBound(a); UBound(a); a(3); UBound(b); b(1) & b(2); UBound(m, 2); m(2, 3)"))
                                << QStringList{QStringLiteral(" 1  3  9  2 xy 3  7 ")};
        QTest::newRow("arrays copy by value") << main(QStringLiteral("Dim a, b\na = Array(1, 2)\nb = a\nb(0) = 9\nDebug.Print a(0); b(0)"))
                                              << QStringList{QStringLiteral(" 1  9 ")};
        QTest::newRow("subscript out of range") << main(QStringLiteral("Dim a(2)\na(3) = 1"))
                                                << QStringList{QStringLiteral("ERROR 9: Subscript out of range")};
        QTest::newRow("type blocks") << QStringLiteral(
            "Type Point\nX As Long\nY As Long\nEnd Type\nSub Main()\nDim p As Point, q As Point, pts(1) As Point\np.X = 3: p.Y = 4\nq = p\nq.X = 10\n"
            "pts(1).Y = 5\nDebug.Print p.X; q.X; Sqr(p.X ^ 2 + p.Y ^ 2); pts(1).Y\nEnd Sub")
                                     << QStringList{QStringLiteral(" 3  10  5  5 ")};
        QTest::newRow("enums and consts") << QStringLiteral("Enum Size\nSmall = 1\nMedium\nLarge = 10\nEnd Enum\nConst Greeting As String = \"hi\"\n")
                                                 + main(QStringLiteral("Const Twice = Medium * 2\nDebug.Print Small; Medium; Large; Twice; Greeting"))
                                          << QStringList{QStringLiteral(" 1  2  10  4 hi")};
        QTest::newRow("dictionary") << main(QStringLiteral(
            "Dim d As Object, k\nSet d = CreateObject(\"Scripting.Dictionary\")\nd.Add \"a\", 1\nd(\"b\") = 2\nd(\"a\") = d(\"a\") + 5\n"
            "For Each k In d.Keys\nDebug.Print k; d(k);\nNext\nDebug.Print\nDebug.Print d.Exists(\"b\"); d.Count; UBound(d.Items)"))
                                    << QStringList{QStringLiteral("a 6 b 2 "), QStringLiteral("True 2  1 ")};
    }
    void procedures()
    {
        QFETCH(QString, code);
        QFETCH(QStringList, expected);
        QCOMPARE(run(code), expected);
    }

    void classes()
    {
        const QString account = QStringLiteral(
            "Private m_balance As Currency\nPublic Owner As String\n"
            "Private Sub Class_Initialize()\nm_balance = 100\nEnd Sub\n"
            "Public Property Get Balance() As Currency\nBalance = m_balance\nEnd Property\n"
            "Public Property Let Balance(v As Currency)\nIf v < 0 Then Err.Raise vbObjectError + 1, \"Account\", \"Negative\"\nm_balance = v\nEnd Property\n"
            "Public Sub Deposit(amount As Currency)\nMe.Balance = Me.Balance + amount\nEnd Sub\n");
        const QString code = QStringLiteral(
            "Sub Main()\nDim a As Account, b As New Account\nSet a = New Account\na.Owner = \"Ann\"\na.Deposit 50\nb.Balance = 7\n"
            "Debug.Print a.Owner; a.Balance; b.Balance; TypeName(a); TypeOf a Is Account\n"
            "Dim same As Account\nSet same = a\nsame.Deposit 1\nDebug.Print a.Balance; same Is a; a Is b\n"
            "On Error Resume Next\na.Balance = -1\nDebug.Print Err.Number - vbObjectError; Err.Description; Err.Source\nEnd Sub");
        const QStringList out = run(code, {{QStringLiteral("Account"), ModuleAst::Kind::Class, account}});
        QCOMPARE(out, (QStringList{QStringLiteral("Ann 150  7 AccountTrue"), QStringLiteral(" 151 TrueFalse"),
                                   QStringLiteral(" 1 NegativeAccount")}));
    }

    void errorHandling_data()
    {
        QTest::addColumn<QString>("code");
        QTest::addColumn<QStringList>("expected");
        QTest::newRow("goto handler and resume next inside a loop") << main(QStringLiteral(
            "Dim i, r\nOn Error GoTo Fix\nFor i = 1 To 3\nr = 10 / (i - 2)\nDebug.Print i; r\nNext\nExit Sub\n"
            "Fix:\nDebug.Print \"err\"; Err.Number; Erl\nResume Next"))
                                                                    << QStringList{QStringLiteral(" 1 -10 "), QStringLiteral("err 11  0 "),
                                                                                   QStringLiteral(" 2 -10 "), QStringLiteral(" 3  10 ")};
        QTest::newRow("resume retries") << main(QStringLiteral(
            "Dim d\nOn Error GoTo Fix\nDebug.Print 1 / d\nExit Sub\nFix:\nd = 4\nResume"))
                                        << QStringList{QStringLiteral(" 0.25 ")};
        QTest::newRow("resume label and err cleared") << main(QStringLiteral(
            "On Error GoTo Fix\nErr.Raise 1234, , \"custom\"\nDebug.Print \"not here\"\nAfter:\nDebug.Print Err.Number; \"after\"\nExit Sub\n"
            "Fix:\nDebug.Print Err.Number; Err.Description\nResume After"))
                                                      << QStringList{QStringLiteral(" 1234 custom"), QStringLiteral(" 0 after")};
        QTest::newRow("resume next statement") << main(QStringLiteral(
            "On Error Resume Next\nDim x\nx = 1 / 0\nDebug.Print Err.Number; IsEmpty(x)\nErr.Clear\nDebug.Print Err.Number\nOn Error GoTo 0\nx = 1 / 0"))
                                               << QStringList{QStringLiteral(" 11 True"), QStringLiteral(" 0 "), QStringLiteral("ERROR 11: Division by zero")};
        QTest::newRow("errors pass to the caller's handler") << QStringLiteral(
            "Sub Inner()\nDebug.Print \"in\"\nErr.Raise 5\nDebug.Print \"never\"\nEnd Sub\n"
            "Sub Main()\nOn Error GoTo H\nInner\nDebug.Print \"never2\"\nExit Sub\nH:\nDebug.Print \"caught\"; Err.Number\nEnd Sub")
                                                             << QStringList{QStringLiteral("in"), QStringLiteral("caught 5 ")};
        QTest::newRow("error inside the handler is passed on") << main(QStringLiteral("On Error GoTo H\nErr.Raise 7\nExit Sub\nH:\nErr.Raise 9"))
                                                               << QStringList{QStringLiteral("ERROR 9: Subscript out of range")};
        QTest::newRow("resume without error") << main(QStringLiteral("Resume Next"))
                                              << QStringList{QStringLiteral("ERROR 20: Resume without error")};
    }
    void errorHandling()
    {
        QFETCH(QString, code);
        QFETCH(QStringList, expected);
        QCOMPARE(run(code), expected);
    }

    void compileErrorsAndRefusals()
    {
        QVERIFY(run(QStringLiteral("Sub Main()\nIf x Then\nEnd Sub")).first().startsWith(QLatin1String("COMPILE Module1 line")));
        QCOMPARE(run(QStringLiteral("Option Explicit\n") + main(QStringLiteral("y = 1"))),
                 QStringList{QStringLiteral("ERROR 1004: Variable not defined: y")});
        QVERIFY(run(QStringLiteral("Implements Foo\n")).first().contains(QLatin1String("not supported")));
        // Declare loads, and refuses when called; so do file access and COM.
        const QString declare = QStringLiteral("Private Declare PtrSafe Function GetTickCount Lib \"kernel32\" () As Long\n");
        QVERIFY(run(declare + main(QStringLiteral("Debug.Print GetTickCount()"))).last().contains(QLatin1String("Declare")));
        QVERIFY(run(main(QStringLiteral("Open \"c:\\x.txt\" For Output As #1"))).last().contains(QLatin1String("File access")));
        QVERIFY(run(main(QStringLiteral("Kill \"x\""))).last().contains(QLatin1String("not available")));
        QVERIFY(run(main(QStringLiteral("Debug.Print Dir(\"*\")"))).last().contains(QLatin1String("File access")));
        QVERIFY(run(main(QStringLiteral("Set o = CreateObject(\"Excel.Application\")"))).last().contains(QLatin1String("COM")));
        QVERIFY(run(main(QStringLiteral("Shell \"calc.exe\""))).last().contains(QLatin1String("Shell")));
        QVERIFY(run(main(QStringLiteral("SendKeys \"x\""))).last().contains(QLatin1String("SendKeys")));
        // On Error does not hide a refusal from the run's result either way.
        QCOMPARE(run(main(QStringLiteral("On Error Resume Next\nKill \"x\"\nDebug.Print Err.Number"))), QStringList{QStringLiteral(" 70 ")});
    }

    void interactionAndBudget()
    {
        TestHost host;
        host.answers = {6};
        host.inputs = {QStringLiteral("typed")};
        const QStringList out = run(main(QStringLiteral(
            "Dim r\nr = MsgBox(\"Go?\", vbYesNo + vbQuestion, \"Ask\")\nDebug.Print r = vbYes; InputBox(\"Name\", , \"def\")")), {}, &host);
        QCOMPARE(out, QStringList{QStringLiteral("Truetyped")});
        QCOMPARE(host.boxes, (QStringList{QStringLiteral("Go?|36|Ask"), QStringLiteral("Name|def")}));
        // A checkpoint that asks to stop ends an endless loop.
        TestHost stopper;
        stopper.stopAfter = 1;
        QVERIFY(run(main(QStringLiteral("Do\nDoEvents\nLoop")), {}, &stopper).last().startsWith(QLatin1String("STOPPED")));
        // The statement budget ends one too, and the interpreter is reusable.
        TestHost bounded;
        Interpreter vm(&bounded);
        QVERIFY(vm.load({{QStringLiteral("M"), ModuleAst::Kind::Standard,
                          QStringLiteral("Function Spin() As Long\nDo\nSpin = Spin + 1\nLoop\nEnd Function\nFunction One()\nOne = 1\nEnd Function")}}, nullptr));
        vm.setBudget(10000, 0);
        const RunResult spin = vm.call(QStringLiteral("M"), QStringLiteral("Spin"), {});
        QVERIFY(spin.stopped);
        QCOMPARE(vm.call(QStringLiteral("M"), QStringLiteral("One"), {}).value.toLong(), 1);
        QCOMPARE(run(main(QStringLiteral("Debug.Print 1\nStop\nDebug.Print 2"))),
                 (QStringList{QStringLiteral(" 1 "), QStringLiteral("STOPPED: The macro reached a Stop statement")}));
        // End resets module variables.
        TestHost ender;
        Interpreter reset(&ender);
        QVERIFY(reset.load({{QStringLiteral("M"), ModuleAst::Kind::Standard,
                             QStringLiteral("Dim n As Long\nSub Up()\nn = n + 1\nDebug.Print n\nIf n = 2 Then End\nEnd Sub")}}, nullptr));
        reset.run(QStringLiteral("Up"));
        reset.run(QStringLiteral("Up"));
        reset.run(QStringLiteral("Up"));
        QCOMPARE(ender.printed, (QStringList{QStringLiteral(" 1 "), QStringLiteral(" 2 "), QStringLiteral(" 1 ")}));
        // Macros the dialog lists and the user-defined functions.
        Interpreter listing(&ender);
        QVERIFY(listing.load({{QStringLiteral("Module1"), ModuleAst::Kind::Standard,
                               QStringLiteral("Sub A()\nEnd Sub\nPrivate Sub B()\nEnd Sub\nSub C(x)\nEnd Sub\nSub D(Optional x)\nEnd Sub\n"
                                              "Function F(x)\nApplication.Volatile\nF = x\nEnd Function\nFunction G()\nEnd Function")},
                              {QStringLiteral("Sheet1"), ModuleAst::Kind::Document, QStringLiteral("Sub E()\nEnd Sub")}}, nullptr));
        QStringList names;
        for (const MacroInfo &m : listing.macros()) names.append(m.name);
        QCOMPARE(names, (QStringList{QStringLiteral("A"), QStringLiteral("D"), QStringLiteral("Sheet1.E")}));
        const QHash<QString, bool> udfs = listing.userFunctions();
        QCOMPARE(udfs.size(), 2);
        QVERIFY(udfs.value(QStringLiteral("F")));
        QVERIFY(!udfs.value(QStringLiteral("G")));
    }
};

QTEST_GUILESS_MAIN(VbaLanguageTest)
#include "tst_vba_language.moc"
