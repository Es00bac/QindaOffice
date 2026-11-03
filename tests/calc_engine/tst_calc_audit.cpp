// SPDX-License-Identifier: GPL-3.0-or-later
// M104 (D-121): formula auditing in the engine (audit.h): the precedents of a
// formula (ranges, names, other sheets), the cells that read a cell, the arrows
// of tracing them level by level, Trace Error's chain back to the source, and
// the ignored errors and watched cells moving with inserted rows.

#include "audit.h"
#include "structure.h"
#include "m104_support.h"

#include <QtTest>

using namespace QindaOffice::Calc;
using namespace M104;

class CalcAuditTest : public QObject {
    Q_OBJECT

private slots:
    void precedentsAreWhatTheFormulaReads()
    {
        Workbook wb = book();
        put(wb, "A1", QStringLiteral("1"));
        put(wb, "A2", QStringLiteral("2"));
        put(wb, "B1", QStringLiteral("=SUM(A1:A2)+A1"));
        put(wb, "C1", QStringLiteral("=B1*Other!A1"));
        put(wb, "D1", QStringLiteral("=Total*2"));
        DefinedName total;
        total.name = QStringLiteral("Total");
        total.sheet = -1;
        total.formula = QStringLiteral("Sheet1!$B$1");
        wb.setDefinedNames({total});
        wb.reindexAll();
        const QVector<DepTarget> b1 = precedentsOf(wb, key("B1"));
        QCOMPARE(b1.size(), 2);
        QCOMPARE(b1.at(0).range, range("A1", "A2"));
        QCOMPARE(b1.at(1).range, range("A1", "A1"));
        const QVector<DepTarget> c1 = precedentsOf(wb, key("C1"));
        QCOMPARE(c1.size(), 2);
        QCOMPARE(c1.at(1).sheet, 1); // Other!A1
        // A name stands for the cells it names.
        const QVector<DepTarget> d1 = precedentsOf(wb, key("D1"));
        QCOMPARE(d1.size(), 1);
        QCOMPARE(d1.first().range, range("B1", "B1"));
        QVERIFY(precedentsOf(wb, key("A1")).isEmpty()); // a constant reads nothing
        // Whole columns are cut to the used part of the sheet.
        put(wb, "E1", QStringLiteral("=SUM(A:A)"));
        const QVector<DepTarget> e1 = precedentsOf(wb, key("E1"));
        QCOMPARE(e1.size(), 1);
        QVERIFY(e1.first().range.bottomRight.row < 10);
    }

    void dependentsAreTheFormulasThatReadACell()
    {
        Workbook wb = book();
        put(wb, "A1", QStringLiteral("1"));
        put(wb, "B1", QStringLiteral("=A1+1"));
        put(wb, "B2", QStringLiteral("=SUM(A1:A3)"));
        put(wb, "B3", QStringLiteral("=A4"));
        put(wb, "C1", QStringLiteral("=Sheet1!A1*2"), 1);
        const QVector<CellKey> readers = dependentsOfCell(wb, key("A1"));
        QCOMPARE(readers, (QVector<CellKey>{key("B1"), key("B2"), key("C1", 1)}));
        QVERIFY(dependentsOfCell(wb, key("A5")).isEmpty());
    }

    void tracingGoesOneLevelFurtherEachTime()
    {
        Workbook wb = book();
        put(wb, "A1", QStringLiteral("1"));
        put(wb, "B1", QStringLiteral("=A1*2"));
        put(wb, "C1", QStringLiteral("=B1+Other!A1"));
        put(wb, "D1", QStringLiteral("=C1+1"));
        const QList<AuditArrow> level1 = tracePrecedents(wb, key("D1"), 1);
        QCOMPARE(level1.size(), 1);
        QCOMPARE(level1.first().from, range("C1", "C1"));
        QCOMPARE(level1.first().to, key("D1"));
        QVERIFY(!level1.first().error && !level1.first().otherSheet);
        const QList<AuditArrow> level2 = tracePrecedents(wb, key("D1"), 2);
        QCOMPARE(level2.size(), 3); // C1→D1, B1→C1, Other!A1→C1
        QCOMPARE(tracePrecedents(wb, key("D1"), 9).size(), 4); // …and A1→B1
        const auto other = std::find_if(level2.cbegin(), level2.cend(), [](const AuditArrow &a) { return a.otherSheet; });
        QVERIFY(other != level2.cend());
        QCOMPARE(other->fromSheet, 1);
        QCOMPARE(precedentDepth(wb, key("D1")), 3);
        // Forwards: the readers of A1, then theirs.
        QCOMPARE(traceDependents(wb, key("A1"), 1).size(), 1);
        QCOMPARE(traceDependents(wb, key("A1"), 9).size(), 3);
        QCOMPARE(dependentDepth(wb, key("A1")), 3);
        QCOMPARE(precedentDepth(wb, key("A1")), 0);
        QVERIFY(tracePrecedents(wb, key("A1"), 3).isEmpty());
    }

    void errorArrowsAreRedAndTraceErrorFollowsTheChain()
    {
        Workbook wb = book();
        put(wb, "A1", QStringLiteral("0"));
        put(wb, "A2", QStringLiteral("5"));
        put(wb, "B1", QStringLiteral("=1/A1"));   // the source: #DIV/0!
        put(wb, "B2", QStringLiteral("=B1+A2")); // carries it
        put(wb, "B3", QStringLiteral("=B2*2"));  // shows it
        const QList<AuditArrow> arrows = tracePrecedents(wb, key("B3"), 1);
        QCOMPARE(arrows.size(), 1);
        QVERIFY(arrows.first().error); // B2 shows an error: a red arrow
        QList<CellKey> source;
        const QList<AuditArrow> chain = traceError(wb, key("B3"), &source);
        QCOMPARE(chain.size(), 4); // B2→B3, B1→B2, A2→B2 (blue), A1→B1 (blue)
        QCOMPARE(std::count_if(chain.cbegin(), chain.cend(), [](const AuditArrow &a) { return a.error; }), 2);
        QCOMPARE(source, QList<CellKey>{key("B1")}); // the cell none of whose inputs is an error
        QVERIFY(traceError(wb, key("A2"), nullptr).isEmpty());
    }

    void ignoredErrorsAndWatchesMoveWithRows()
    {
        Workbook wb = book();
        IgnoredError ignore;
        ignore.ranges = {range("A3", "A4"), range("C1", "C1")};
        ignore.rules = 1;
        wb.sheetAt(0).setIgnoredErrors({ignore});
        wb.sheetAt(0).setWatches({at("B2"), at("B5"), at("D9")});
        applyStructureEdit(wb, {StructureOp::InsertRows, 0, 1, 2}); // two rows before row 2
        QCOMPARE(wb.sheetAt(0).ignoredErrors().first().ranges, (QList<CellRange>{range("A5", "A6"), range("C1", "C1")}));
        QCOMPARE(wb.sheetAt(0).watches(), (QList<CellAddr>{at("B4"), at("B7"), at("D11")}));
        applyStructureEdit(wb, {StructureOp::RemoveRows, 0, 3, 2}); // rows 4 and 5 go: B4 goes with them
        QCOMPARE(wb.sheetAt(0).watches(), (QList<CellAddr>{at("B5"), at("D9")}));
        QCOMPARE(wb.sheetAt(0).ignoredErrors().first().ranges, (QList<CellRange>{range("A4", "A4"), range("C1", "C1")}));
        applyStructureEdit(wb, {StructureOp::RemoveRows, 0, 2, 20});
        QVERIFY(wb.sheetAt(0).watches().isEmpty());
        QCOMPARE(wb.sheetAt(0).ignoredErrors().first().ranges, (QList<CellRange>{range("C1", "C1")}));
    }

    // ---- defined names ------------------------------------------------------------------
};

QTEST_APPLESS_MAIN(CalcAuditTest)
#include "tst_calc_audit.moc"
