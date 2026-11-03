// SPDX-License-Identifier: GPL-3.0-or-later
// M104 (D-121): defined names in the engine (defined_names.h): Excel's rules for a
// name, New / Edit (a rename follows into formulas) / Delete, LAMBDA names, comments,
// scopes, names with errors, Create from Selection and the Name box's lookup.

#include "defined_names.h"
#include "m104_support.h"

#include <QtTest>

using namespace QindaOffice::Calc;
using namespace M104;

class CalcNamesTest : public QObject {
    Q_OBJECT

private slots:
    void aNameFollowsExcelsRules()
    {
        Workbook wb = book();
        TableSpec table;
        table.name = QStringLiteral("Orders");
        table.range = range("A1", "B3");
        wb.sheetAt(0).setTables({table});
        QVERIFY(nameProblem(wb, QStringLiteral("TaxRate"), -1).isEmpty());
        QVERIFY(nameProblem(wb, QStringLiteral("_private.name"), -1).isEmpty());
        QVERIFY(nameProblem(wb, QStringLiteral("\\path"), -1).isEmpty());
        QVERIFY(nameProblem(wb, QStringLiteral("TAXX2023"), -1).isEmpty()); // four letters: no column
        for (const char *bad : {"", "1st", "tax rate", "tax-rate", "A1", "XFD1048576", "TAX2023", "R", "c", "R1C1", "RC", "R5", "TRUE",
                                "Orders", "orders", "a$b"}) {
            QVERIFY2(!nameProblem(wb, QString::fromLatin1(bad), -1).isEmpty(), bad);
        }
        QVERIFY(!nameProblem(wb, QString(256, QLatin1Char('a')), -1).isEmpty());
        QVERIFY(nameProblem(wb, QString(255, QLatin1Char('a')), -1).isEmpty());
        QVERIFY(!nameProblem(wb, QStringLiteral("X"), 7).isEmpty()); // no such sheet
        QString error;
        NameEntry entry;
        entry.name = QStringLiteral("Rate");
        entry.refersTo = QStringLiteral("=0.075");
        QVERIFY2(addName(wb, entry, at("A1"), &error), qPrintable(error));
        // One name per scope, without regard to case; another scope is another name.
        QVERIFY(!nameProblem(wb, QStringLiteral("RATE"), -1).isEmpty());
        QVERIFY(nameProblem(wb, QStringLiteral("RATE"), 0).isEmpty());
        QVERIFY(nameProblem(wb, QStringLiteral("RATE"), -1, QStringLiteral("rate"), -1).isEmpty()); // itself, when editing
        QVERIFY(!refersToProblem(QStringLiteral("=")).isEmpty());
        QVERIFY(!refersToProblem(QStringLiteral("=SUM(")).isEmpty());
        QVERIFY(refersToProblem(QStringLiteral("=Sheet1!$A$1:$A$9")).isEmpty());
        QVERIFY(refersToProblem(QStringLiteral("=LAMBDA(x,x*2)")).isEmpty());
        QVERIFY(refersToProblem(QStringLiteral("0.5")).isEmpty()); // the "=" is optional
        QCOMPARE(nameFromLabel(QStringLiteral("Sales 2023")), QStringLiteral("Sales_2023"));
        QCOMPARE(nameFromLabel(QStringLiteral("2023")), QStringLiteral("_2023"));
        QCOMPARE(nameFromLabel(QStringLiteral("A1")), QStringLiteral("_A1"));
        QCOMPARE(nameFromLabel(QStringLiteral("  Net (USD) ")), QStringLiteral("Net__USD_"));
        QVERIFY(nameFromLabel(QStringLiteral("   ")).isEmpty());
        QVERIFY(nameFromLabel(QStringLiteral("???")).isEmpty());
    }

    void newEditAndDeleteWithRenamesFollowingIntoFormulas()
    {
        Workbook wb = book();
        put(wb, "A1", QStringLiteral("10"));
        put(wb, "A2", QStringLiteral("20"));
        QString error;
        NameEntry total;
        total.name = QStringLiteral("Items");
        total.refersTo = QStringLiteral("=Sheet1!$A$1:$A$2");
        total.comment = QStringLiteral("the items");
        QVERIFY2(addName(wb, total, at("C3"), &error), qPrintable(error));
        put(wb, "B1", QStringLiteral("=SUM(Items)"));
        put(wb, "B2", QStringLiteral("=SUM(Items)*2"), 0);
        QCOMPARE(wb.cellValue(0, 0, 1), Value(30.0));
        QList<NameEntry> list = listNames(wb, 0, at("C3"));
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.first().name, QStringLiteral("Items"));
        QCOMPARE(list.first().refersTo, QStringLiteral("=Sheet1!$A$1:$A$2"));
        QCOMPARE(list.first().value, QStringLiteral("{10;20}"));
        QCOMPARE(list.first().comment, QStringLiteral("the items"));
        QCOMPARE(list.first().scopeName, QStringLiteral("Workbook"));
        QVERIFY(!list.first().hasError);
        // Edit: the refers-to, and a new name — every formula using the old one follows.
        NameEntry edited = list.first();
        edited.name = QStringLiteral("Lines");
        edited.refersTo = QStringLiteral("=Sheet1!$A$1:$A$2,Sheet1!$A$1");
        QVERIFY2(editName(wb, QStringLiteral("Items"), -1, edited, at("C3"), &error), qPrintable(error));
        QCOMPARE(wb.cellFormula(0, 0, 1), QStringLiteral("SUM(Lines)"));
        QCOMPARE(wb.cellFormula(0, 1, 1), QStringLiteral("SUM(Lines)*2"));
        QCOMPARE(wb.cellValue(0, 0, 1), Value(40.0));
        list = listNames(wb, 0, at("C3"));
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.first().name, QStringLiteral("Lines"));
        // The clash and the bad body are refused, with the dialog's messages, and nothing changes.
        NameEntry clash;
        clash.name = QStringLiteral("LINES");
        clash.refersTo = QStringLiteral("=1");
        QVERIFY(!addName(wb, clash, at("A1"), &error));
        QVERIFY(error.contains(QStringLiteral("already exists")));
        NameEntry bad;
        bad.name = QStringLiteral("Other1");
        bad.refersTo = QStringLiteral("=SUM(");
        QVERIFY(!addName(wb, bad, at("A1"), &error));
        QVERIFY(error.contains(QStringLiteral("problem")));
        QCOMPARE(listNames(wb, 0, at("A1")).size(), 1);
        QVERIFY(!editName(wb, QStringLiteral("Nope"), -1, edited, at("A1"), &error));
        // Delete: the formulas keep the name and show #NAME?.
        QVERIFY(deleteName(wb, QStringLiteral("Lines"), -1));
        QVERIFY(listNames(wb, 0, at("A1")).isEmpty());
        QCOMPARE(wb.cellValue(0, 0, 1), Value(Err::Name));
        QVERIFY(!deleteName(wb, QStringLiteral("Lines"), -1));
    }

    void scopesAndLambdasAndPlainNames()
    {
        Workbook wb = book();
        put(wb, "A1", QStringLiteral("3"));
        // A name of the workbook's plain table (as a file brings them) is listed and editable.
        RangeRef plain;
        plain.sheet = QStringLiteral("Sheet1");
        plain.range = range("A1", "A1");
        plain.absRow0 = plain.absCol0 = plain.absRow1 = plain.absCol1 = true;
        wb.defineName(QStringLiteral("Seed"), plain);
        put(wb, "B1", QStringLiteral("=Seed+1"));
        QCOMPARE(wb.cellValue(0, 0, 1), Value(4.0));
        QList<NameEntry> list = listNames(wb, 0, at("A1"));
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.first().refersTo, QStringLiteral("=Sheet1!$A$1"));
        QCOMPARE(list.first().value, QStringLiteral("3"));
        NameEntry renamed = list.first();
        renamed.name = QStringLiteral("Start");
        QString error;
        QVERIFY2(editName(wb, QStringLiteral("Seed"), -1, renamed, at("A1"), &error), qPrintable(error));
        QVERIFY(!wb.namedRange(QStringLiteral("SEED")).has_value()); // moved out of the plain table
        QCOMPARE(wb.cellFormula(0, 0, 1), QStringLiteral("Start+1"));
        QCOMPARE(wb.cellValue(0, 0, 1), Value(4.0));
        // Sheet scope: the same name on two sheets, each seen on its own sheet.
        NameEntry local;
        local.name = QStringLiteral("Local");
        local.scope = 0;
        local.refersTo = QStringLiteral("=1");
        QVERIFY(addName(wb, local, at("A1"), &error));
        local.scope = 1;
        local.refersTo = QStringLiteral("=2");
        QVERIFY(addName(wb, local, at("A1"), &error));
        put(wb, "D1", QStringLiteral("=Local"), 0);
        put(wb, "D1", QStringLiteral("=Local"), 1);
        QCOMPARE(wb.cellValue(0, 0, 3), Value(1.0));
        QCOMPARE(wb.cellValue(1, 0, 3), Value(2.0));
        list = listNames(wb, 0, at("A1"));
        QCOMPARE(list.size(), 3);
        const auto scoped = std::find_if(list.cbegin(), list.cend(), [](const NameEntry &e) { return e.scope == 1; });
        QCOMPARE(scoped->scopeName, QStringLiteral("Other"));
        // A rename of one scope leaves the other alone.
        NameEntry onSheet = *std::find_if(list.cbegin(), list.cend(), [](const NameEntry &e) { return e.scope == 0 && e.name == QLatin1String("Local"); });
        onSheet.name = QStringLiteral("Here");
        QVERIFY(editName(wb, QStringLiteral("Local"), 0, onSheet, at("A1"), &error));
        QCOMPARE(wb.cellFormula(0, 0, 3), QStringLiteral("Here"));
        QCOMPARE(wb.cellFormula(1, 0, 3), QStringLiteral("Local"));
        // A LAMBDA name is called like a function and its rename follows the call.
        NameEntry lambda;
        lambda.name = QStringLiteral("Twice");
        lambda.refersTo = QStringLiteral("=LAMBDA(x,x*2)");
        QVERIFY(addName(wb, lambda, at("A1"), &error));
        put(wb, "E1", QStringLiteral("=Twice(A1)+Twice(2)"));
        QCOMPARE(wb.cellValue(0, 0, 4), Value(10.0));
        lambda.name = QStringLiteral("Double");
        QVERIFY2(editName(wb, QStringLiteral("Twice"), -1, lambda, at("A1"), &error), qPrintable(error));
        QCOMPARE(wb.cellFormula(0, 0, 4), QStringLiteral("Double(A1)+Double(2)"));
        QCOMPARE(wb.cellValue(0, 0, 4), Value(10.0));
        const auto entries = listNames(wb, 0, at("A1"));
        const NameEntry shown = *std::find_if(entries.cbegin(), entries.cend(), [](const NameEntry &e) { return e.name == QLatin1String("Double"); });
        QCOMPARE(shown.refersTo, QStringLiteral("=LAMBDA(x,x*2)"));
        QVERIFY(!shown.hasError);
    }

    void namesWithErrorsAreFlaggedAndRelativeReferencesFollowTheActiveCell()
    {
        Workbook wb = book();
        put(wb, "A1", QStringLiteral("1"));
        put(wb, "B2", QStringLiteral("5"));
        QString error;
        NameEntry broken;
        broken.name = QStringLiteral("Gone");
        broken.refersTo = QStringLiteral("=#REF!+1");
        QVERIFY(addName(wb, broken, at("A1"), &error));
        QList<NameEntry> list = listNames(wb, 0, at("A1"));
        QVERIFY(list.first().hasError);
        // A relative reference is counted from the active cell when it is made
        // and shown from the one it is read at.
        NameEntry left;
        left.name = QStringLiteral("LeftOf");
        left.refersTo = QStringLiteral("=Sheet1!A1"); // made on B2: the cell one row up and one column left
        QVERIFY(addName(wb, left, at("B2"), &error));
        put(wb, "C3", QStringLiteral("7"));
        put(wb, "D4", QStringLiteral("=LeftOf"));      // used on D4: that is C3
        QCOMPARE(wb.cellValue(0, 3, 3), Value(7.0));
        const auto find = [&wb](const char *from) {
            const QList<NameEntry> all = listNames(wb, 0, at(from));
            return *std::find_if(all.cbegin(), all.cend(), [](const NameEntry &e) { return e.name == QLatin1String("LeftOf"); });
        };
        QCOMPARE(find("B2").refersTo, QStringLiteral("=Sheet1!A1"));
        QCOMPARE(find("D4").refersTo, QStringLiteral("=Sheet1!C3"));
        QCOMPARE(find("D4").value, QStringLiteral("7"));
    }

    void createFromSelectionMakesTheNamesAnEdgeLabels()
    {
        Workbook wb = book();
        // A1:C4 — a corner, a top row of labels, a left column of labels and the data.
        wb.setCellValue(0, at("B1"), QStringLiteral("Sales"));
        wb.setCellValue(0, at("C1"), QStringLiteral("Cost 2023"));
        wb.setCellValue(0, at("A2"), QStringLiteral("North"));
        wb.setCellValue(0, at("A3"), QStringLiteral("South"));
        wb.setCellValue(0, at("A4"), QStringLiteral("Total"));
        for (const char *cell : {"B2", "B3", "B4", "C2", "C3", "C4"}) {
            wb.setCellValue(0, at(cell), 1.0);
        }
        QStringList skipped;
        QList<NameEntry> top = namesFromSelection(wb, 0, range("A1", "C4"), {true, false, false, false}, &skipped);
        // Every column of the block is a name: the labels A1 (empty) is skipped.
        QCOMPARE(top.size(), 2);
        QCOMPARE(top.at(0).name, QStringLiteral("Sales"));
        QCOMPARE(top.at(0).refersTo, QStringLiteral("=Sheet1!$B$2:$B$4"));
        QCOMPARE(top.at(1).name, QStringLiteral("Cost_2023"));
        QCOMPARE(top.at(1).refersTo, QStringLiteral("=Sheet1!$C$2:$C$4"));
        QVERIFY(skipped.isEmpty());
        // Top row and left column: the corner is no label, the left column's rows are data of no top name.
        const QList<NameEntry> both = namesFromSelection(wb, 0, range("A1", "C4"), {true, true, false, false});
        QStringList names;
        for (const NameEntry &entry : both) {
            names.append(entry.name + QLatin1Char('=') + entry.refersTo);
        }
        QCOMPARE(names, (QStringList{QStringLiteral("Sales==Sheet1!$B$2:$B$4"), QStringLiteral("Cost_2023==Sheet1!$C$2:$C$4"),
                                     QStringLiteral("North==Sheet1!$B$2:$C$2"), QStringLiteral("South==Sheet1!$B$3:$C$3"),
                                     QStringLiteral("Total==Sheet1!$B$4:$C$4")}));
        // Bottom row and right column take the data above and to the left.
        const QList<NameEntry> bottom = namesFromSelection(wb, 0, range("A1", "C4"), {false, false, true, false});
        QCOMPARE(bottom.size(), 3); // A4 "Total", B4 and C4 hold numbers: names "Total", "_1", "_1"
        QCOMPARE(bottom.first().refersTo, QStringLiteral("=Sheet1!$A$1:$A$3"));
        const QList<NameEntry> right = namesFromSelection(wb, 0, range("A1", "C4"), {false, false, false, true}, &skipped);
        QVERIFY(right.size() >= 3);
        QCOMPARE(right.at(0).refersTo, QStringLiteral("=Sheet1!$A$1:$B$1"));
        QVERIFY(namesFromSelection(wb, 0, range("A1", "C4"), {}).isEmpty());
        // A label that cannot be a name is reported.
        wb.setCellValue(0, at("B1"), QStringLiteral("???"));
        skipped.clear();
        const QList<NameEntry> bad = namesFromSelection(wb, 0, range("A1", "C4"), {true, false, false, false}, &skipped);
        QCOMPARE(bad.size(), 1);
        QCOMPARE(skipped, QStringList{QStringLiteral("???")});
    }

    void aNameLeadsTheNameBoxToItsRange()
    {
        Workbook wb = book();
        QString error;
        NameEntry entry;
        entry.name = QStringLiteral("Block");
        entry.refersTo = QStringLiteral("=Other!$B$2:$C$3");
        QVERIFY(addName(wb, entry, at("A1"), &error));
        entry.name = QStringLiteral("Here");
        entry.scope = 0;
        entry.refersTo = QStringLiteral("=$A$7");
        QVERIFY(addName(wb, entry, at("A1"), &error));
        const auto block = nameRangeTarget(wb, QStringLiteral("block"), 0, at("A1"));
        QVERIFY(block.has_value());
        QCOMPARE(unquotedSheetName(block->sheet), QStringLiteral("Other"));
        QCOMPARE(block->range, range("B2", "C3"));
        const auto here = nameRangeTarget(wb, QStringLiteral("HERE"), 0, at("A1"));
        QVERIFY(here.has_value());
        QCOMPARE(unquotedSheetName(here->sheet), QStringLiteral("Sheet1")); // an unqualified body is the scope's sheet
        QCOMPARE(here->range, range("A7", "A7"));
        QVERIFY(!nameRangeTarget(wb, QStringLiteral("Here"), 1, at("A1")).has_value()); // scoped to the other sheet
        QVERIFY(!nameRangeTarget(wb, QStringLiteral("Nope"), 0, at("A1")).has_value());
        const auto rows = pasteListRows(wb, 0, at("A1"));
        QCOMPARE(rows.size(), 2);
        QCOMPARE(rows.first().first, QStringLiteral("Block"));
    }
};

QTEST_APPLESS_MAIN(CalcNamesTest)
#include "tst_calc_names.moc"
