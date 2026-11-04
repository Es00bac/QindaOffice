// SPDX-License-Identifier: GPL-3.0-or-later
// M108 (D-125): Data ▸ Advanced Filter — the criteria range as the database
// functions read it (AND across a row's columns, OR across rows, a blank row
// matches everything, text begins-with, exact `="=abc"`, wildcards, the six
// operators, blank and not-blank, a number, a computed criterion under a
// header that is no field), Unique records only, filtering in place (rows
// hidden, the sheet-local names Excel defines) and copying to another
// location with all fields or only the ones named.

#include "advanced_filter.h"
#include "filter_apply.h"

#include "sheet.h"
#include "workbook.h"

#include <QtTest>

using namespace QindaOffice::Calc;

namespace {

CellAddr at(qint32 row, qint32 col)
{
    return {row, col};
}

struct Fixture {
    Workbook book;
    Sheet *sheet = nullptr;
    Fixture()
    {
        sheet = &book.addSheet(QStringLiteral("Sales"));
        const QList<QStringList> rows{
            {QStringLiteral("Region"), QStringLiteral("Product"), QStringLiteral("Qty"), QStringLiteral("Price")},
            {QStringLiteral("East"), QStringLiteral("Apple"), QStringLiteral("10"), QStringLiteral("1.5")},
            {QStringLiteral("West"), QStringLiteral("Apple"), QStringLiteral("20"), QStringLiteral("1.6")},
            {QStringLiteral("East"), QStringLiteral("Pear"), QStringLiteral("5"), QStringLiteral("2")},
            {QStringLiteral("North"), QStringLiteral("Plum"), QStringLiteral("40"), QStringLiteral("3")},
            {QStringLiteral("East"), QStringLiteral("Apple"), QStringLiteral("10"), QStringLiteral("1.5")},
            {QStringLiteral("West"), QStringLiteral("Pear"), QStringLiteral("15"), QStringLiteral("2.1")},
            {QStringLiteral("East"), QStringLiteral("apricot"), QStringLiteral("25"), QStringLiteral("1.2")},
            {QString(), QStringLiteral("Fig"), QStringLiteral("8"), QStringLiteral("4")},
        };
        for (int r = 0; r < rows.size(); ++r) {
            for (int c = 0; c < rows.at(r).size(); ++c) {
                if (!rows.at(r).at(c).isEmpty()) {
                    book.setCellInput(0, at(r, c), rows.at(r).at(c));
                }
            }
        }
    }
    // The criteria range F1:…: field names in row 0, the rows of conditions below.
    // A condition is typed as text (the database functions read "10", ">20", "=" …);
    // "=…" with a formula is entered as a formula.
    CellRange criteria(const QStringList &headers, const QList<QStringList> &rows)
    {
        for (int c = 0; c < headers.size(); ++c) {
            if (!headers.at(c).isEmpty()) {
                book.setCellInput(0, at(0, 5 + c), headers.at(c));
            }
        }
        for (int r = 0; r < rows.size(); ++r) {
            for (int c = 0; c < rows.at(r).size(); ++c) {
                const QString text = rows.at(r).at(c);
                if (text.isEmpty()) {
                    continue;
                }
                if (text.startsWith(QLatin1Char('!'))) { // a typed text value, not a formula
                    book.setCellValue(0, at(r + 1, 5 + c), Value(text.mid(1)));
                } else {
                    book.setCellInput(0, at(r + 1, 5 + c), text);
                }
            }
        }
        return {at(0, 5), at(qint32(rows.size()), 5 + qint32(headers.size()) - 1)};
    }
    // The record rows (0-based) that stay visible after an in-place filter.
    QList<qint32> shownAfter(const CellRange &criteria, bool unique = false)
    {
        AdvancedFilterRequest request;
        request.list = {at(0, 0), at(8, 3)};
        request.criteria = criteria;
        request.uniqueOnly = unique;
        const AdvancedFilterResult result = advancedFilter(book, 0, request);
        QList<qint32> rows;
        if (!result.error.isEmpty()) {
            return rows;
        }
        const QSet<qint32> hidden = sheet->filteredOutRows();
        for (qint32 r = 1; r <= 8; ++r) {
            if (!hidden.contains(r)) {
                rows.append(r);
            }
        }
        return rows;
    }
};

} // namespace

class CalcAdvancedFilterTest : public QObject {
    Q_OBJECT
private slots:
    void andAcrossAColumnsRowsOrAcrossRows();
    void textBeginsWithUnlessExactAndWildcards();
    void operatorsBlanksAndNumbers();
    void aComputedCriterionUnderAHeaderThatIsNoField();
    void aBlankRowMatchesEveryRecordAndNoCriteriaToo();
    void uniqueRecordsOnly();
    void inPlaceDefinesTheNamesExcelDefines();
    void copyToAnotherLocationAllFieldsOrSome();
    void refusalsAndShowAll();
};

void CalcAdvancedFilterTest::andAcrossAColumnsRowsOrAcrossRows()
{
    Fixture f;
    // Region East AND Qty >= 10: rows 1, 5 and 7.
    CellRange criteria = f.criteria({QStringLiteral("Region"), QStringLiteral("Qty")}, {{QStringLiteral("East"), QStringLiteral(">=10")}});
    QCOMPARE(f.shownAfter(criteria), (QList<qint32>{1, 5, 7}));
    // Region West OR Product Pear (two rows): rows 2, 3 and 6.
    Fixture g;
    criteria = g.criteria({QStringLiteral("Region"), QStringLiteral("Product")},
                          {{QStringLiteral("West"), QString()}, {QString(), QStringLiteral("Pear")}});
    QCOMPARE(g.shownAfter(criteria), (QList<qint32>{2, 3, 6}));
    // The same field twice makes a range: Qty > 8 AND Qty < 21.
    Fixture h;
    criteria = h.criteria({QStringLiteral("Qty"), QStringLiteral("Qty")}, {{QStringLiteral(">8"), QStringLiteral("<21")}});
    QCOMPARE(h.shownAfter(criteria), (QList<qint32>{1, 2, 5, 6}));
}

void CalcAdvancedFilterTest::textBeginsWithUnlessExactAndWildcards()
{
    Fixture f;
    // "ap" begins both Apple and apricot, without regard to case.
    CellRange criteria = f.criteria({QStringLiteral("Product")}, {{QStringLiteral("ap")}});
    QCOMPARE(f.shownAfter(criteria), (QList<qint32>{1, 2, 5, 7}));
    // =Apple, written as the text "=Apple" (what ="=Apple" shows), is exact.
    Fixture g;
    criteria = g.criteria({QStringLiteral("Product")}, {{QStringLiteral("!=Apple")}});
    QCOMPARE(g.shownAfter(criteria), (QList<qint32>{1, 2, 5}));
    // Wildcards: P?a* is Pear and Plum no — Pear only (P, any one, a …).
    Fixture h;
    criteria = h.criteria({QStringLiteral("Product")}, {{QStringLiteral("P?a*")}});
    QCOMPARE(h.shownAfter(criteria), (QList<qint32>{3, 6}));
    Fixture i;
    criteria = i.criteria({QStringLiteral("Region")}, {{QStringLiteral("*st")}});
    QCOMPARE(i.shownAfter(criteria), (QList<qint32>{1, 2, 3, 5, 6, 7}));
}

void CalcAdvancedFilterTest::operatorsBlanksAndNumbers()
{
    Fixture f;
    // <>East: everything that is not exactly East, the blank one too.
    CellRange criteria = f.criteria({QStringLiteral("Region")}, {{QStringLiteral("<>East")}});
    QCOMPARE(f.shownAfter(criteria), (QList<qint32>{2, 4, 6, 8}));
    Fixture g;
    criteria = g.criteria({QStringLiteral("Region")}, {{QStringLiteral("!=")}}); // "=" alone: blank cells
    QCOMPARE(g.shownAfter(criteria), (QList<qint32>{8}));
    Fixture h;
    criteria = h.criteria({QStringLiteral("Region")}, {{QStringLiteral("!<>")}}); // "<>" alone: not blank
    QCOMPARE(h.shownAfter(criteria), (QList<qint32>{1, 2, 3, 4, 5, 6, 7}));
    Fixture i;
    criteria = i.criteria({QStringLiteral("Qty")}, {{QStringLiteral("10")}}); // a number matches the cells holding it
    QCOMPARE(i.shownAfter(criteria), (QList<qint32>{1, 5}));
    Fixture j;
    criteria = j.criteria({QStringLiteral("Qty")}, {{QStringLiteral(">20")}});
    QCOMPARE(j.shownAfter(criteria), (QList<qint32>{4, 7}));
    Fixture k;
    criteria = k.criteria({QStringLiteral("Qty")}, {{QStringLiteral("<=8")}});
    QCOMPARE(k.shownAfter(criteria), (QList<qint32>{3, 8}));
    // Text compares alphabetically: >=P is Pear, Plum.
    Fixture l;
    criteria = l.criteria({QStringLiteral("Product")}, {{QStringLiteral("!>=P")}});
    QCOMPARE(l.shownAfter(criteria), (QList<qint32>{3, 4, 6}));
}

void CalcAdvancedFilterTest::aComputedCriterionUnderAHeaderThatIsNoField()
{
    Fixture f;
    // Mean of the quantities: 133 / 8 = 16.625; the formula is written about the first record.
    CellRange criteria = f.criteria({QStringLiteral("Above average")}, {{QStringLiteral("=C2>AVERAGE($C$2:$C$9)")}});
    QCOMPARE(f.shownAfter(criteria), (QList<qint32>{2, 4, 7}));
    // With a blank header too, and next to an ordinary condition (AND).
    Fixture g;
    criteria = g.criteria({QString(), QStringLiteral("Region")}, {{QStringLiteral("=C2>AVERAGE($C$2:$C$9)"), QStringLiteral("East")}});
    QCOMPARE(g.shownAfter(criteria), (QList<qint32>{7}));
}

void CalcAdvancedFilterTest::aBlankRowMatchesEveryRecordAndNoCriteriaToo()
{
    Fixture f;
    // A criteria range whose only condition row is empty passes every record.
    f.book.setCellInput(0, at(0, 5), QStringLiteral("Region"));
    QCOMPARE(f.shownAfter(CellRange{at(0, 5), at(1, 5)}).size(), 8);
    // No criteria range at all: every record, then only the duplicates drop (Unique).
    AdvancedFilterRequest request;
    request.list = {at(0, 0), at(8, 3)};
    request.uniqueOnly = true;
    const AdvancedFilterResult result = advancedFilter(f.book, 0, request);
    QVERIFY(result.error.isEmpty());
    QCOMPARE(result.matched, 7);
}

void CalcAdvancedFilterTest::uniqueRecordsOnly()
{
    Fixture f;
    const CellRange criteria = f.criteria({QStringLiteral("Product")}, {{QStringLiteral("Apple")}});
    // Rows 1 and 5 are the same record: the later one drops.
    QCOMPARE(f.shownAfter(criteria, true), (QList<qint32>{1, 2}));
    // Letter case does not make two records different.
    Fixture g;
    g.book.setCellInput(0, at(5, 0), QStringLiteral("EAST"));
    g.book.setCellInput(0, at(5, 1), QStringLiteral("APPLE"));
    QCOMPARE(g.shownAfter(g.criteria({QStringLiteral("Product")}, {{QStringLiteral("Apple")}}), true), (QList<qint32>{1, 2}));
}

void CalcAdvancedFilterTest::inPlaceDefinesTheNamesExcelDefines()
{
    Fixture f;
    const CellRange criteria = f.criteria({QStringLiteral("Region")}, {{QStringLiteral("North")}});
    QCOMPARE(f.shownAfter(criteria), (QList<qint32>{4}));
    // Hidden rows are the filter's, so Clear / Show All brings them back.
    QVERIFY(f.sheet->isRowHidden(1));
    QVERIFY(f.sheet->outline().line(OutlineAxis::Rows, 1).filtered);
    QCOMPARE(f.sheet->filteredOutRows().size(), 7);
    // The sheet-local names: _FilterDatabase (hidden), Criteria.
    QString database;
    QString named;
    bool hidden = false;
    for (const DefinedName &name : f.book.definedNames()) {
        if (name.name == QLatin1String("_xlnm._FilterDatabase")) {
            database = name.formula;
            hidden = name.hidden;
            QCOMPARE(name.sheet, 0);
        } else if (name.name == QLatin1String("_xlnm.Criteria")) {
            named = name.formula;
        }
    }
    QCOMPARE(database, QStringLiteral("Sales!$A$1:$D$9"));
    QVERIFY(hidden);
    QCOMPARE(named, QStringLiteral("Sales!$F$1:$F$2"));
    // Filtering again with other criteria recomputes (rows that now pass are shown).
    const CellRange again = f.criteria({QStringLiteral("Region")}, {{QStringLiteral("West")}});
    QCOMPARE(f.shownAfter(again), (QList<qint32>{2, 6}));
    // One name each, not two.
    int databaseNames = 0;
    for (const DefinedName &name : f.book.definedNames()) {
        databaseNames += name.name == QLatin1String("_xlnm._FilterDatabase") ? 1 : 0;
    }
    QCOMPARE(databaseNames, 1);
}

void CalcAdvancedFilterTest::copyToAnotherLocationAllFieldsOrSome()
{
    Fixture f;
    // A fifth column of formulas, so copying shows how references travel.
    f.book.setCellInput(0, at(0, 4), QStringLiteral("Total"));
    for (int r = 1; r <= 8; ++r) {
        f.book.setCellInput(0, at(r, 4), QStringLiteral("=C%1*D%1").arg(r + 1));
    }
    const CellRange criteria = f.criteria({QStringLiteral("Region")}, {{QStringLiteral("East")}});
    AdvancedFilterRequest request;
    request.list = {at(0, 0), at(8, 4)};
    request.criteria = criteria;
    request.copy = true;
    request.copyTo = {at(12, 0), at(12, 0)}; // one cell: all fields
    AdvancedFilterResult result = advancedFilter(f.book, 0, request);
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.matched, 4);
    QCOMPARE(result.output, (CellRange{at(12, 0), at(16, 4)}));
    QCOMPARE(toText(f.book.cellValue(0, 12, 0)), QStringLiteral("Region"));
    QCOMPARE(toText(f.book.cellValue(0, 13, 1)), QStringLiteral("Apple"));
    QCOMPARE(toText(f.book.cellValue(0, 16, 1)), QStringLiteral("apricot"));
    // The formula travels as a copy: it still reads its own row's cells.
    QCOMPARE(f.book.sheetAt(0).cellAt(at(13, 4))->formula, QStringLiteral("C14*D14"));
    QCOMPARE(toNumber(f.book.cellValue(0, 13, 4)).value_or(-1), 15.0); // the copied 10 × 1.5
    // The list was left alone, and no row was hidden.
    QVERIFY(f.sheet->filteredOutRows().isEmpty());
    // _xlnm.Extract names the copy's header row.
    bool extract = false;
    for (const DefinedName &name : f.book.definedNames()) {
        extract = extract || (name.name == QLatin1String("_xlnm.Extract") && name.formula == QLatin1String("Sales!$A$13:$E$13"));
    }
    QVERIFY(extract);

    // Only some fields: the Copy to row names them, in the order wanted.
    Fixture g;
    const CellRange only = g.criteria({QStringLiteral("Region")}, {{QStringLiteral("West")}});
    g.book.setCellInput(0, at(12, 0), QStringLiteral("Qty"));
    g.book.setCellInput(0, at(12, 1), QStringLiteral("Product"));
    AdvancedFilterRequest some;
    some.list = {at(0, 0), at(8, 3)};
    some.criteria = only;
    some.copy = true;
    some.copyTo = {at(12, 0), at(12, 1)};
    result = advancedFilter(g.book, 0, some);
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.output, (CellRange{at(12, 0), at(14, 1)}));
    QCOMPARE(toNumber(g.book.cellValue(0, 13, 0)).value_or(-1), 20.0);
    QCOMPARE(toText(g.book.cellValue(0, 13, 1)), QStringLiteral("Apple"));
    QCOMPARE(toNumber(g.book.cellValue(0, 14, 0)).value_or(-1), 15.0);
}

void CalcAdvancedFilterTest::refusalsAndShowAll()
{
    Fixture f;
    AdvancedFilterRequest request;
    request.list = {at(0, 0), at(0, 3)}; // a header and no records
    QVERIFY(!advancedFilter(f.book, 0, request).error.isEmpty());
    request.list = {at(0, 0), at(8, 3)};
    request.copy = true;
    request.copyTo = {at(2, 1), at(2, 1)}; // on top of the list
    QVERIFY(advancedFilter(f.book, 0, request).error.contains(QStringLiteral("list")));
    request.copyTo = CellRange{};
    QVERIFY(!advancedFilter(f.book, 0, request).error.isEmpty());
    // Show All.
    const CellRange criteria = f.criteria({QStringLiteral("Region")}, {{QStringLiteral("North")}});
    QCOMPARE(f.shownAfter(criteria), (QList<qint32>{4}));
    showAllFilteredRows(*f.sheet);
    QVERIFY(f.sheet->filteredOutRows().isEmpty());
    QVERIFY(!f.sheet->isRowHidden(1));
}

QTEST_MAIN(CalcAdvancedFilterTest)
#include "tst_calc_advanced_filter.moc"
