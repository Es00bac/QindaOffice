// SPDX-License-Identifier: GPL-3.0-or-later
// M104 (D-121): Excel's error-checking rules (error_check.h), each with a positive
// and a negative case — an error value, a number stored as text, a text date with a
// two-digit year, an inconsistent formula, a formula that omits adjacent cells, an
// unlocked formula, a reference to empty cells, table rules — Ignore Error, the rules
// switched off, and the messages and help the dialog shows.

#include "error_check.h"
#include "m104_support.h"

#include <QtTest>

using namespace QindaOffice::Calc;
using namespace M104;

class CalcErrorRulesTest : public QObject {
    Q_OBJECT

private slots:
    void evalErrorsAndTheirMessages()
    {
        Workbook wb = book();
        put(wb, "A1", QStringLiteral("=1/0"));
        put(wb, "A2", QStringLiteral("=NOSUCH(1)"));
        put(wb, "A3", QStringLiteral("=1+1"));
        QCOMPARE(rulesAt(wb, "A1"), QList<ErrorRule>{ErrorRule::EvalError});
        QVERIFY(rulesAt(wb, "A3").isEmpty());
        QCOMPARE(errorTitle(ErrorRule::EvalError, wb.cellValue(0, 0, 0)), QStringLiteral("Divide by Zero Error"));
        QCOMPARE(errorTitle(ErrorRule::EvalError, wb.cellValue(0, 1, 0)), QStringLiteral("Invalid Name Error"));
        QVERIFY(!errorMessage(ErrorRule::EvalError, wb.cellValue(0, 0, 0)).isEmpty());
        QVERIFY(errorHelp(ErrorRule::EvalError, wb.cellValue(0, 0, 0)).contains(QStringLiteral("zero")));
        QCOMPARE(checkSheet(wb, 0, {}).size(), 2);
        QCOMPARE(checkSheet(wb, 0, {}).first().cell, at("A1")); // row by row
        // A constant error value is not a formula's error.
        wb.setCellValue(0, at("C1"), Value(Err::NA));
        QVERIFY(rulesAt(wb, "C1").isEmpty());
    }

    void numberStoredAsTextAndTwoDigitYears()
    {
        Workbook wb = book();
        wb.setCellValue(0, at("A1"), QStringLiteral("123"));
        wb.setCellValue(0, at("A2"), QStringLiteral("1,234.5"));
        wb.setCellValue(0, at("A3"), QStringLiteral("12%"));
        wb.setCellValue(0, at("A4"), QStringLiteral("abc"));
        wb.setCellValue(0, at("A5"), QStringLiteral("12abc"));
        wb.setCellValue(0, at("A6"), 123.0);
        wb.setCellValue(0, at("A7"), QStringLiteral(""));
        QVERIFY(has(rulesAt(wb, "A1"), ErrorRule::NumberAsText));
        QVERIFY(has(rulesAt(wb, "A2"), ErrorRule::NumberAsText));
        QVERIFY(has(rulesAt(wb, "A3"), ErrorRule::NumberAsText));
        QVERIFY(rulesAt(wb, "A4").isEmpty());
        QVERIFY(rulesAt(wb, "A5").isEmpty());
        QVERIFY(rulesAt(wb, "A6").isEmpty());
        QVERIFY(rulesAt(wb, "A7").isEmpty());
        QCOMPARE(convertToNumberInput(wb, 0, at("A2")), QStringLiteral("1234.5"));
        QVERIFY(convertToNumberInput(wb, 0, at("A4")).isEmpty());

        wb.setCellValue(0, at("B1"), QStringLiteral("1/2/24"));
        wb.setCellValue(0, at("B2"), QStringLiteral("5-Jan-24"));
        wb.setCellValue(0, at("B3"), QStringLiteral("Jan 5, 24"));
        wb.setCellValue(0, at("B4"), QStringLiteral("1/2/2024"));
        wb.setCellValue(0, at("B5"), QStringLiteral("1/2"));
        for (const char *cell : {"B1", "B2", "B3"}) {
            QVERIFY2(has(rulesAt(wb, cell), ErrorRule::TwoDigitYear), cell);
        }
        QVERIFY(!has(rulesAt(wb, "B4"), ErrorRule::TwoDigitYear));
        QVERIFY(!has(rulesAt(wb, "B5"), ErrorRule::TwoDigitYear));
        QCOMPARE(convertTwoDigitYearInput(wb, 0, at("B1"), 20), QStringLiteral("2024-01-02"));
        QCOMPARE(convertTwoDigitYearInput(wb, 0, at("B1"), 19), QStringLiteral("1924-01-02"));
        QCOMPARE(convertTwoDigitYearInput(wb, 0, at("B2"), 20), QStringLiteral("5-Jan-2024"));
        QVERIFY(convertTwoDigitYearInput(wb, 0, at("B4"), 20).isEmpty());
    }

    void aFormulaThatDiffersFromBothNeighboursIsInconsistent()
    {
        Workbook wb = book();
        for (int r = 1; r <= 5; ++r) {
            put(wb, QByteArray("A" + QByteArray::number(r)).constData(), QString::number(r));
            put(wb, QByteArray("B" + QByteArray::number(r)).constData(), QString::number(r * 10));
            put(wb, QByteArray("C" + QByteArray::number(r)).constData(), QStringLiteral("=A%1+B%1").arg(r));
        }
        for (int r = 1; r <= 5; ++r) {
            QVERIFY2(!has(rulesAt(wb, QByteArray("C" + QByteArray::number(r)).constData()), ErrorRule::InconsistentFormula), "uniform");
        }
        put(wb, "C3", QStringLiteral("=A3*B3")); // the odd one out
        QVERIFY(has(rulesAt(wb, "C3"), ErrorRule::InconsistentFormula));
        QVERIFY(!has(rulesAt(wb, "C2"), ErrorRule::InconsistentFormula)); // its neighbours are fine
        // At the edge of the run there is nothing on one side to compare with: not flagged.
        put(wb, "C5", QStringLiteral("=A5*B5"));
        QVERIFY(!has(rulesAt(wb, "C5"), ErrorRule::InconsistentFormula));
        // Across a row, the same rule: F1 differs from E1 and G1, which follow one pattern.
        put(wb, "D1", QStringLiteral("=A1*2"));
        put(wb, "E1", QStringLiteral("=B1*2"));
        put(wb, "F1", QStringLiteral("=C1*3"));
        put(wb, "G1", QStringLiteral("=D1*2"));
        QVERIFY(has(rulesAt(wb, "F1"), ErrorRule::InconsistentFormula));
        QVERIFY(!has(rulesAt(wb, "E1"), ErrorRule::InconsistentFormula));
        QCOMPARE(copyFormulaInput(wb, 0, at("C3"), -1, 0), QStringLiteral("=A3+B3"));
        QCOMPARE(copyFormulaInput(wb, 0, at("C3"), 1, 0), QStringLiteral("=A3+B3"));
        QVERIFY(copyFormulaInput(wb, 0, at("C3"), 0, -1).isEmpty()); // B3 holds no formula
    }

    void aRangeThatStopsShortOfNumbersNextToItOmitsCells()
    {
        Workbook wb = book();
        for (int r = 2; r <= 6; ++r) {
            put(wb, QByteArray("A" + QByteArray::number(r)).constData(), QString::number(r));
        }
        put(wb, "A1", QStringLiteral("10")); // a number above the range
        put(wb, "B8", QStringLiteral("=SUM(A2:A6)"));
        QVERIFY(has(rulesAt(wb, "B8"), ErrorRule::FormulaRange));
        QCOMPARE(includeAdjacentCellsInput(wb, 0, at("B8")), QStringLiteral("=SUM(A1:A6)"));
        // A header that is text, a range that reaches the number, a number the
        // formula reads elsewhere, and the formula's own cell: none flagged.
        wb.setCellValue(0, at("A1"), QStringLiteral("Header"));
        QVERIFY(!has(rulesAt(wb, "B8"), ErrorRule::FormulaRange));
        wb.setCellValue(0, at("A1"), 10.0);
        put(wb, "B9", QStringLiteral("=SUM(A1:A6)"));
        QVERIFY(!has(rulesAt(wb, "B9"), ErrorRule::FormulaRange));
        put(wb, "B10", QStringLiteral("=SUM(A2:A6,A1)"));
        QVERIFY(!has(rulesAt(wb, "B10"), ErrorRule::FormulaRange));
        // A row range looks left and right.
        put(wb, "E1", QStringLiteral("1"));
        put(wb, "F1", QStringLiteral("2"));
        put(wb, "G1", QStringLiteral("3"));
        put(wb, "J1", QStringLiteral("=SUM(F1:G1)"));
        QVERIFY(has(rulesAt(wb, "J1"), ErrorRule::FormulaRange));
        QCOMPARE(includeAdjacentCellsInput(wb, 0, at("J1")), QStringLiteral("=SUM(E1:G1)"));
    }

    void unlockedFormulasAndEmptyReferences()
    {
        Workbook wb = book();
        CellStyle unlocked;
        unlocked.locked = false;
        const qint32 style = wb.addStyle(unlocked);
        put(wb, "A1", QStringLiteral("1"));
        put(wb, "B1", QStringLiteral("=A1+1"));
        put(wb, "B2", QStringLiteral("=A1+1"));
        wb.sheetAt(0).setStyleIdAt(at("B1"), style);
        wb.sheetAt(0).setStyleIdAt(at("A1"), style); // an unlocked constant is no error
        QVERIFY(has(rulesAt(wb, "B1"), ErrorRule::UnlockedFormula));
        QVERIFY(!has(rulesAt(wb, "B2"), ErrorRule::UnlockedFormula));
        QVERIFY(rulesAt(wb, "A1").isEmpty());
        // Reading an empty cell: off in Excel's defaults, on when asked for.
        put(wb, "C1", QStringLiteral("=A1+Z9"));
        QVERIFY(!has(rulesAt(wb, "C1"), ErrorRule::EmptyCellReference));
        ErrorCheckOptions on;
        on.set(ErrorRule::EmptyCellReference, true);
        QVERIFY(has(rulesAt(wb, "C1", on), ErrorRule::EmptyCellReference));
        put(wb, "C2", QStringLiteral("=A1+A1"));
        QVERIFY(!has(rulesAt(wb, "C2", on), ErrorRule::EmptyCellReference));
        put(wb, "C3", QStringLiteral("=ISBLANK(Z9)"));
        QVERIFY(!has(rulesAt(wb, "C3", on), ErrorRule::EmptyCellReference));
        put(wb, "C4", QStringLiteral("=SUM(Y1:Y5)")); // a range with nothing in it is not a single empty cell
        QVERIFY(!has(rulesAt(wb, "C4", on), ErrorRule::EmptyCellReference));
    }

    void tableRules()
    {
        Workbook wb = book();
        const QStringList headers{QStringLiteral("Qty"), QStringLiteral("Price"), QStringLiteral("Total")};
        for (qint32 c = 0; c < 3; ++c) {
            wb.setCellValue(0, {0, c}, headers.at(c));
        }
        for (qint32 r = 1; r <= 3; ++r) {
            wb.setCellValue(0, {r, 0}, double(r));
            wb.setCellValue(0, {r, 1}, 2.0);
        }
        TableSpec table;
        table.name = QStringLiteral("Orders");
        table.range = range("A1", "C4");
        table.columnNames = headers;
        table.calculatedColumns = {QString(), QString(), QStringLiteral("A2*B2")};
        wb.sheetAt(0).setTables({table});
        for (int r = 2; r <= 4; ++r) {
            put(wb, QByteArray("C" + QByteArray::number(r)).constData(), QStringLiteral("=A%1*B%1").arg(r));
        }
        for (int r = 2; r <= 4; ++r) {
            QVERIFY(!has(rulesAt(wb, QByteArray("C" + QByteArray::number(r)).constData()), ErrorRule::CalculatedColumn));
        }
        put(wb, "C3", QStringLiteral("=A3+B3")); // an exception in a calculated column
        QVERIFY(has(rulesAt(wb, "C3"), ErrorRule::CalculatedColumn));
        QCOMPARE(calculatedColumnInput(wb, 0, at("C3")), QStringLiteral("=A3*B3"));
        wb.setCellValue(0, at("C4"), 99.0); // a constant in the column is an exception too
        QVERIFY(has(rulesAt(wb, "C4"), ErrorRule::CalculatedColumn));
        QVERIFY(calculatedColumnInput(wb, 0, at("A2")).isEmpty()); // an ordinary column
        // Data entered in a table that its validation refuses.
        ValidationRule rule;
        rule.range = range("B2", "B4");
        rule.kind = ValidationRule::Kind::WholeNumber;
        rule.op = ValidationRule::Operator::Between;
        rule.min = 1;
        rule.max = 5;
        QVERIFY(prepareValidationRule(rule));
        wb.sheetAt(0).setValidations({rule});
        QVERIFY(!has(rulesAt(wb, "B2"), ErrorRule::TableDataInvalid)); // 2 is allowed
        wb.setCellValue(0, at("B2"), 50.0);
        QVERIFY(has(rulesAt(wb, "B2"), ErrorRule::TableDataInvalid));
        // Outside a table the same refused value is no error here.
        wb.sheetAt(0).setTables({});
        QVERIFY(!has(rulesAt(wb, "B2"), ErrorRule::TableDataInvalid));
    }

    void ignoreErrorAndTheRulesSwitchedOff()
    {
        Workbook wb = book();
        wb.setCellValue(0, at("A1"), QStringLiteral("123"));
        wb.setCellValue(0, at("A2"), QStringLiteral("456"));
        put(wb, "B1", QStringLiteral("=1/0"));
        QCOMPARE(checkSheet(wb, 0, {}).size(), 3);
        // Ignore Error on A1 for the number-as-text rule only.
        IgnoredError ignore;
        ignore.ranges = {range("A1", "A1")};
        ignore.rules = quint16(1u << int(ErrorRule::NumberAsText));
        wb.sheetAt(0).setIgnoredErrors({ignore});
        QVERIFY(rulesAt(wb, "A1").isEmpty());
        QVERIFY(has(rulesAt(wb, "A2"), ErrorRule::NumberAsText));
        QVERIFY(wb.sheetAt(0).isErrorIgnored(at("A1"), ErrorRule::NumberAsText));
        QVERIFY(!wb.sheetAt(0).isErrorIgnored(at("A1"), ErrorRule::EvalError));
        QCOMPARE(checkSheet(wb, 0, {}).size(), 2);
        // A rule that is off finds nothing; background checking is a separate switch.
        ErrorCheckOptions options;
        options.set(ErrorRule::EvalError, false);
        QVERIFY(rulesAt(wb, "B1", options).isEmpty());
        QCOMPARE(checkSheet(wb, 0, options).size(), 1);
        QVERIFY(ErrorCheckOptions{}.background);
        QVERIFY(!ErrorCheckOptions{}.isOn(ErrorRule::EmptyCellReference)); // Excel's default
        QCOMPARE(std::string(errorRuleAttribute(ErrorRule::TableDataInvalid)), std::string("listDataValidation"));
        QCOMPARE(std::string(errorRuleAttribute(ErrorRule::TwoDigitYear)), std::string("twoDigitTextYear"));
        QVERIFY(errorRuleName(ErrorRule::UnlockedFormula).contains(QStringLiteral("Unlocked")));
    }
};

QTEST_APPLESS_MAIN(CalcErrorRulesTest)
#include "tst_calc_errorrules.moc"
