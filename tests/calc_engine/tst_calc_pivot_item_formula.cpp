// SPDX-License-Identifier: GPL-3.0-or-later
#include "pivot_item_formula.h"

#include <QtTest>

using namespace QindaOffice::Calc;
namespace {
PivotCache source()
{
    PivotCache cache;
    PivotCacheField region;
    region.name = QStringLiteral("Region");
    region.items = {QStringLiteral("North"), QStringLiteral("West"), QStringLiteral("King's Cross"), QStringLiteral("1")};
    PivotCacheField type;
    type.name = QStringLiteral("Type");
    type.items = {QStringLiteral("Dairy"), QStringLiteral("Meat"), QStringLiteral("North")};
    PivotCacheField month;
    month.name = QStringLiteral("Month");
    month.items = {QStringLiteral("April"), QStringLiteral("May")};
    cache.fields = {region, type, month};
    return cache;
}
}

class CalcPivotItemFormulaTest : public QObject {
    Q_OBJECT
private slots:
    void qualifiedNamesAndArithmetic()
    {
        const auto formula = compilePivotItemFormula(source(), QStringLiteral("=Region[North]*115% + Region[West] / 2"));
        QVERIFY2(formula.isValid(), qPrintable(formula.problem));
        QCOMPARE(formula.references.size(), 2);
        QCOMPARE(formula.references.first().first().field, 0);
        QCOMPARE(formula.references.first().first().item, 0);
        QCOMPARE(evaluatePivotItemFormula(formula, [](const PivotItemTuple &refs) -> Value {
            return refs.first().item == 0 ? 20.0 : 4.0;
        }), Value(25.0));
    }
    void positionsStayDeferred()
    {
        const auto formula = compilePivotItemFormula(source(), QStringLiteral("Region[1]+Region[+2]+Region[-3]+Region['1']"));
        QVERIFY(formula.isValid());
        QCOMPARE(formula.references.size(), 4);
        QCOMPARE(formula.references.at(0).first(), (PivotItemReference{0, 1, PivotItemReference::Kind::Position}));
        QCOMPARE(formula.references.at(1).first(), (PivotItemReference{0, 2, PivotItemReference::Kind::Relative}));
        QCOMPARE(formula.references.at(2).first(), (PivotItemReference{0, -3, PivotItemReference::Kind::Relative}));
        QCOMPARE(formula.references.at(3).first(), (PivotItemReference{0, 3, PivotItemReference::Kind::Named}));
        QCOMPARE(evaluatePivotItemFormula(formula, [](const PivotItemTuple &) -> Value { return Err::Ref; }), Value(Err::Ref));
        const auto huge = compilePivotItemFormula(source(), QStringLiteral("Region[999999999999999999999999]"));
        QVERIFY(huge.isValid());
        QCOMPARE(huge.references.first().first().kind, PivotItemReference::Kind::Position);
    }
    void quotedAndIntersectionReferences()
    {
        auto cache = source();
        cache.fields[1].items.removeLast(); // North is now an unambiguous member
        for (const auto &expression : {QStringLiteral("'April North'"), QStringLiteral("'North April'"),
                                      QStringLiteral("April North"), QStringLiteral("Month[April] Region[North]")}) {
            const auto formula = compilePivotItemFormula(cache, expression);
            QVERIFY2(formula.isValid(), qPrintable(expression));
            QCOMPARE(formula.references.size(), 1);
            QCOMPARE(formula.references.first().size(), 2);
            QCOMPARE(evaluatePivotItemFormula(formula, [](const PivotItemTuple &refs) -> Value {
                QSet<qint32> fields;
                for (const auto &ref : refs) fields.insert(ref.field);
                return fields == QSet<qint32>{0, 2} ? Value(42.0) : Value(Err::Ref);
            }), Value(42.0));
        }
        const auto apostrophe = compilePivotItemFormula(cache, QStringLiteral("'King''s Cross'*2"));
        QVERIFY(apostrophe.isValid());
        QCOMPARE(apostrophe.references.first().first().item, 2);
        cache.fields[0].name = QStringLiteral("Sales Region");
        QVERIFY(compilePivotItemFormula(cache, QStringLiteral("'Sales Region'['King''s Cross']")).isValid());
        QVERIFY(!compilePivotItemFormula(cache, QStringLiteral("'Sales Region'[King's Cross]")).isValid());
    }
    void quotedReservedNames()
    {
        auto cache = source();
        cache.fields[0].items.append(QStringLiteral("All"));
        cache.fields[0].items.append(QStringLiteral("Blank"));
        for (const auto &formula : {QStringLiteral("All"), QStringLiteral("Blank"), QStringLiteral("Region[All]"), QStringLiteral("Region[Blank]")})
            QVERIFY(!compilePivotItemFormula(cache, formula).isValid());
        for (const auto &formula : {QStringLiteral("'All'"), QStringLiteral("'Blank'"), QStringLiteral("Region['All']"), QStringLiteral("Region['Blank']")})
            QVERIFY2(compilePivotItemFormula(cache, formula).isValid(), qPrintable(formula));
        cache.fields[0].name = QStringLiteral("All");
        QVERIFY(!compilePivotItemFormula(cache, QStringLiteral("All[West]")).isValid());
        QVERIFY(compilePivotItemFormula(cache, QStringLiteral("'All'[West]")).isValid());
    }
    void normalFunctionsStringsAndExponents()
    {
        const auto formula = compilePivotItemFormula(source(), QStringLiteral("IF(Region[North]>0,\"North\",\"West\")"));
        QVERIFY(formula.isValid());
        QCOMPARE(formula.references.size(), 1);
        QCOMPARE(evaluatePivotItemFormula(formula, [](const PivotItemTuple &) -> Value { return 1.0; }), Value(QStringLiteral("North")));
        const auto arithmetic = compilePivotItemFormula(source(), QStringLiteral("SUM(1e-3,2E+1,ROUND(Dairy*1.25,2))"));
        QVERIFY(arithmetic.isValid());
        QCOMPARE(evaluatePivotItemFormula(arithmetic, [](const PivotItemTuple &) -> Value { return 4.0; }), Value(25.001));
        const auto literal = compilePivotItemFormula(source(), QStringLiteral("IF(TRUE,7,#N/A)"));
        QVERIFY(literal.isValid());
        QCOMPARE(evaluatePivotItemFormula(literal, [](const PivotItemTuple &) -> Value { return Err::Name; }), Value(7.0));
    }
    void rejectsInvalidFormulas_data()
    {
        QTest::addColumn<QString>("formula");
        for (const auto &expression : {
            QStringLiteral("North"), // present in two fields
            QStringLiteral("Region[Missing]"), QStringLiteral("Missing[North]"), QStringLiteral("'Not an item'"),
            QStringLiteral("Dairy+"), QStringLiteral("'Dairy"), QStringLiteral("Region[West"),
            QStringLiteral("A1"), QStringLiteral("A1:B2"), QStringLiteral("[Book.xlsx]Sheet1!A1"),
            QStringLiteral("MyDefinedName"), QStringLiteral("Table1[Column]"), QStringLiteral("{1,2}"),
            QStringLiteral("Region[North] Region[West]"), QStringLiteral("RAND()"), QStringLiteral("NOW()"),
            QStringLiteral("INDEX(Dairy,1)"), QStringLiteral("SEQUENCE(2)"), QStringLiteral("SUM(SEQUENCE(2))"),
            QStringLiteral("LAMBDA(x,x)(1)"), QStringLiteral("_QQOITEM_0"), QStringLiteral("= ")})
            QTest::newRow(qPrintable(expression)) << expression;
    }
    void rejectsInvalidFormulas()
    {
        QFETCH(QString, formula);
        const auto result = compilePivotItemFormula(source(), formula);
        QVERIFY(!result.isValid());
        QVERIFY(!result.problem.isEmpty());
        QCOMPARE(evaluatePivotItemFormula(result, [](const PivotItemTuple &) -> Value { return 5.0; }), Value(Err::Name));
    }
};
QTEST_GUILESS_MAIN(CalcPivotItemFormulaTest)
#include "tst_calc_pivot_item_formula.moc"
