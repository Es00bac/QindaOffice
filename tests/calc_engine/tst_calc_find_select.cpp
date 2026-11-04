// SPDX-License-Identifier: GPL-3.0-or-later
// M106 (D-123): Go To Special's predicates (notes, constants and formulas by
// result type, blanks, current region and array, objects, row and column
// differences, precedents and dependents direct and through every level, the
// last cell, visible cells only, conditional formats and validation — all or
// the same as the active cell's) and Find / Replace with Excel's options (the
// wildcards ? * ~, case, entire cell, Look in Formulas / Values / Notes, by
// rows or columns, within sheet or workbook, find by format, the order of
// Find Next, Replace All's edits).

#include "chart_spec.h"
#include "find.h"
#include "goto_special.h"
#include "image_spec.h"
#include "sheet.h"
#include "workbook.h"

#include <QtTest>

using namespace QindaOffice::Calc;

namespace {

QStringList areaTexts(const GoToResult &result)
{
    QStringList out;
    for (const CellRange &area : result.areas) {
        out.append(area.topLeft == area.bottomRight ? addrText(area.topLeft)
                                                    : addrText(area.topLeft) + QLatin1Char(':') + addrText(area.bottomRight));
    }
    return out;
}

GoToSpecial special(SelectKind kind)
{
    GoToSpecial spec;
    spec.kind = kind;
    return spec;
}

QStringList hitTexts(const QList<FindHit> &hits)
{
    QStringList out;
    for (const FindHit &hit : hits) {
        out.append(QStringLiteral("%1!%2").arg(hit.sheet).arg(addrText(hit.addr)));
    }
    return out;
}

} // namespace

class CalcFindSelectTest final : public QObject {
    Q_OBJECT
    Workbook book;

    GoToResult run(const GoToSpecial &spec, const QList<CellRange> &selection, const CellAddr &active = {0, 0})
    {
        return goToSpecial(book, 0, selection, active, spec);
    }

private slots:
    void init()
    {
        book = Workbook();
        book.addSheet(QStringLiteral("Sheet1"));
    }

    void rectanglesMergeNeighbours()
    {
        const QList<CellRange> blocks = rectanglesOf({{0, 0}, {0, 1}, {1, 0}, {1, 1}, {1, 2}, {3, 0}, {3, 1}, {4, 0}, {4, 1}});
        QCOMPARE(blocks.size(), 3);
        QCOMPARE(blocks.at(0), (CellRange{{0, 0}, {0, 1}}));
        QCOMPARE(blocks.at(1), (CellRange{{1, 0}, {1, 2}})); // a longer run is a block of its own
        QCOMPARE(blocks.at(2), (CellRange{{3, 0}, {4, 1}})); // rows 4 and 5 over the same columns are one block
    }

    void constantsAndFormulasByType()
    {
        book.setCellInput(0, {0, 0}, QStringLiteral("1"));
        book.setCellInput(0, {0, 1}, QStringLiteral("text"));
        book.setCellInput(0, {0, 2}, QStringLiteral("TRUE"));
        book.setCellInput(0, {1, 0}, QStringLiteral("=A1+1"));
        book.setCellInput(0, {1, 1}, QStringLiteral("=\"x\"&B1"));
        book.setCellInput(0, {1, 2}, QStringLiteral("=1/0"));
        const QList<CellRange> all{{{0, 0}, {5, 5}}};
        QCOMPARE(areaTexts(run(special(SelectKind::Constants), all)), (QStringList{"A1:C1"}));
        GoToSpecial numbers = special(SelectKind::Constants);
        numbers.text = numbers.logicals = numbers.errors = false;
        QCOMPARE(areaTexts(run(numbers, all)), (QStringList{"A1"}));
        QCOMPARE(areaTexts(run(special(SelectKind::Formulas), all)), (QStringList{"A2:C2"}));
        GoToSpecial errors = special(SelectKind::Formulas);
        errors.numbers = errors.text = errors.logicals = false;
        QCOMPARE(areaTexts(run(errors, all)), (QStringList{"C2"}));
        GoToSpecial formulaText = special(SelectKind::Formulas);
        formulaText.numbers = formulaText.logicals = formulaText.errors = false;
        QCOMPARE(areaTexts(run(formulaText, all)), (QStringList{"B2"}));
        // One cell selected: the whole used range; several: only them.
        QCOMPARE(areaTexts(run(special(SelectKind::Constants), {{{0, 1}, {0, 2}}})), (QStringList{"B1:C1"}));
        QCOMPARE(areaTexts(run(special(SelectKind::Constants), {{{4, 4}, {4, 4}}}, {4, 4})), (QStringList{"A1:C1"}));
        const GoToResult nothing = run(special(SelectKind::Notes), all);
        QVERIFY(!nothing.ok);
        QCOMPARE(nothing.message, QStringLiteral("No cells were found."));
    }

    void notesBlanksRegionLastCellAndArrays()
    {
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 3; ++c) {
                if (r != 1 || c != 1) {
                    book.setCellInput(0, {r, c}, QString::number(r * 3 + c));
                }
            }
        }
        book.sheetAt(0).setCommentAt({2, 2}, {QStringLiteral("a"), QStringLiteral("note")});
        QCOMPARE(areaTexts(run(special(SelectKind::Notes), {{{0, 0}, {0, 0}}})), (QStringList{"C3"}));
        QCOMPARE(areaTexts(run(special(SelectKind::Blanks), {{{0, 0}, {3, 3}}})), (QStringList{"D1:D3", "B2", "A4:D4"}));
        QCOMPARE(areaTexts(run(special(SelectKind::CurrentRegion), {{{1, 1}, {1, 1}}}, {0, 1})), (QStringList{"A1:C3"}));
        QCOMPARE(areaTexts(run(special(SelectKind::LastCell), {{{0, 0}, {0, 0}}})), (QStringList{"C3"}));
        const ParseResult parsed = parseFormula(QStringLiteral("A1:A2*2"));
        book.installArrayFormula(0, {{0, 5}, {1, 5}}, parsed.root, QStringLiteral("A1:A2*2"));
        QCOMPARE(areaTexts(run(special(SelectKind::CurrentArray), {{{1, 5}, {1, 5}}}, {1, 5})), (QStringList{"F1:F2"}));
        QVERIFY(!run(special(SelectKind::CurrentArray), {{{0, 0}, {0, 0}}}, {0, 0}).ok);
    }

    void rowAndColumnDifferences()
    {
        // Each row against column A (the active cell's): cells that differ.
        const char *rows[][3] = {{"1", "1", "2"}, {"5", "1", "5"}, {"7", "8", "2"}};
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 3; ++c) {
                book.setCellInput(0, {r, c}, QString::fromLatin1(rows[r][c]));
            }
        }
        QCOMPARE(areaTexts(run(special(SelectKind::RowDifferences), {{{0, 0}, {2, 2}}}, {0, 0})), (QStringList{"C1", "B2", "B3:C3"}));
        // Each column against row 1 (the active cell's).
        QCOMPARE(areaTexts(run(special(SelectKind::ColumnDifferences), {{{0, 0}, {2, 2}}}, {0, 0})), (QStringList{"A2", "C2", "A3:B3"}));
        // Formulas compare as written for their own cell: copies are the same.
        book.setCellInput(0, {5, 0}, QStringLiteral("=A1"));
        book.setCellInput(0, {5, 1}, QStringLiteral("=B1"));
        book.setCellInput(0, {5, 2}, QStringLiteral("=A1"));
        QCOMPARE(areaTexts(run(special(SelectKind::RowDifferences), {{{5, 0}, {5, 2}}}, {5, 0})), (QStringList{"C6"}));
    }

    void precedentsAndDependents()
    {
        book.setCellInput(0, {0, 0}, QStringLiteral("1"));          // A1
        book.setCellInput(0, {1, 0}, QStringLiteral("=A1*2"));       // A2 = f(A1)
        book.setCellInput(0, {2, 0}, QStringLiteral("=A2+10"));      // A3 = f(A2)
        book.setCellInput(0, {3, 0}, QStringLiteral("=SUM(A1:A3)")); // A4 = f(A1:A3)
        GoToSpecial direct = special(SelectKind::Precedents);
        QCOMPARE(areaTexts(run(direct, {{{2, 0}, {2, 0}}}, {2, 0})), (QStringList{"A2"}));
        QCOMPARE(areaTexts(run(direct, {{{3, 0}, {3, 0}}}, {3, 0})), (QStringList{"A1:A3"}));
        GoToSpecial all = direct;
        all.allLevels = true;
        QCOMPARE(areaTexts(run(all, {{{2, 0}, {2, 0}}}, {2, 0})), (QStringList{"A1:A2"})); // A3 reads A2, which reads A1
        GoToSpecial dependents = special(SelectKind::Dependents);
        QCOMPARE(areaTexts(run(dependents, {{{0, 0}, {0, 0}}}, {0, 0})), (QStringList{"A2", "A4"})); // direct: A2 and A4 read A1
        dependents.allLevels = true;
        QCOMPARE(areaTexts(run(dependents, {{{0, 0}, {0, 0}}}, {0, 0})), (QStringList{"A2:A4"}));   // and A3 through A2
        QVERIFY(!run(special(SelectKind::Dependents), {{{3, 0}, {3, 0}}}, {3, 0}).ok);
    }

    void visibleCellsAndObjects()
    {
        for (int r = 0; r < 4; ++r) {
            book.setCellInput(0, {r, 0}, QString::number(r));
        }
        SheetOutline outline = book.sheetAt(0).outline();
        setLinesHidden(outline, OutlineAxis::Rows, 1, 1, true);
        book.sheetAt(0).setOutline(outline);
        QCOMPARE(areaTexts(run(special(SelectKind::VisibleCellsOnly), {{{0, 0}, {3, 1}}})), (QStringList{"A1:B1", "A3:B4"}));
        ChartSpec chart;
        chart.sheet = 0;
        chart.anchorRow = 7;
        chart.anchorCol = 4;
        book.charts = {chart};
        ImageSpec image;
        image.sheet = 0;
        image.anchorRow = 9;
        image.anchorCol = 1;
        book.images = {image};
        QCOMPARE(areaTexts(run(special(SelectKind::Objects), {{{0, 0}, {0, 0}}})), (QStringList{"E8", "B10"}));
    }

    void conditionalFormatsAndValidationAllOrSame()
    {
        for (int r = 0; r < 6; ++r) {
            book.setCellInput(0, {r, 0}, QString::number(r));
        }
        CondFormatRule one;
        one.range = {{0, 0}, {2, 0}};
        one.op = CondFormatRule::Op::GreaterThan;
        CondFormatRule two = one;
        two.range = {{2, 0}, {4, 0}};
        book.sheetAt(0).setCondFormats({one, two});
        // All: every cell some rule covers; Same: those under exactly the active cell's rules.
        QCOMPARE(areaTexts(run(special(SelectKind::ConditionalFormats), {{{9, 9}, {9, 9}}}, {9, 9})), (QStringList{"A1:A5"}));
        GoToSpecial same = special(SelectKind::ConditionalFormats);
        same.same = true;
        QCOMPARE(areaTexts(run(same, {{{0, 0}, {0, 0}}}, {0, 0})), (QStringList{"A1:A2"}));  // only rule one
        QCOMPARE(areaTexts(run(same, {{{2, 0}, {2, 0}}}, {2, 0})), (QStringList{"A3"}));     // both rules
        QVERIFY(!run(same, {{{9, 0}, {9, 0}}}, {9, 0}).ok);                                  // no rule at the active cell
        ValidationRule list;
        list.range = {{0, 1}, {3, 1}};
        list.kind = ValidationRule::Kind::List;
        list.list = {QStringLiteral("a"), QStringLiteral("b")};
        book.sheetAt(0).setValidations({list});
        QCOMPARE(areaTexts(run(special(SelectKind::DataValidation), {{{0, 0}, {0, 0}}})), (QStringList{"B1:B4"}));
        GoToSpecial sameValidation = special(SelectKind::DataValidation);
        sameValidation.same = true;
        QCOMPARE(areaTexts(run(sameValidation, {{{1, 1}, {1, 1}}}, {1, 1})), (QStringList{"B1:B4"}));
    }

    void wildcardsCaseAndEntireCell()
    {
        const QRegularExpression star = wildcardExpression(QStringLiteral("a*c"), false, true);
        QVERIFY(star.match(QStringLiteral("abc")).hasMatch() && star.match(QStringLiteral("AXYZC")).hasMatch());
        QVERIFY(!star.match(QStringLiteral("abcd")).hasMatch());
        const QRegularExpression question = wildcardExpression(QStringLiteral("b?t"), true, false);
        QVERIFY(question.match(QStringLiteral("a bat")).hasMatch() && !question.match(QStringLiteral("a Bat")).hasMatch());
        QVERIFY(!question.match(QStringLiteral("bt")).hasMatch());
        const QRegularExpression escaped = wildcardExpression(QStringLiteral("2~*3~?"), false, true);
        QVERIFY(escaped.match(QStringLiteral("2*3?")).hasMatch() && !escaped.match(QStringLiteral("2x3y")).hasMatch());
        QVERIFY(wildcardExpression(QStringLiteral("~~"), false, true).match(QStringLiteral("~")).hasMatch());
        QVERIFY(wildcardExpression(QStringLiteral("a.b"), false, true).match(QStringLiteral("a.b")).hasMatch());
        QVERIFY(!wildcardExpression(QStringLiteral("a.b"), false, true).match(QStringLiteral("aXb")).hasMatch()); // a dot is a dot
    }

    void lookInSearchOrderAndWorkbookScope()
    {
        book.addSheet(QStringLiteral("Other"));
        book.setCellInput(0, {0, 0}, QStringLiteral("apple"));
        book.setCellInput(0, {0, 2}, QStringLiteral("=\"apple\"&B1"));
        book.setCellInput(0, {2, 0}, QStringLiteral("Apple pie"));
        book.setCellInput(0, {1, 1}, QStringLiteral("1234.5"));
        book.sheetAt(0).setCommentAt({3, 3}, {QStringLiteral("me"), QStringLiteral("an apple a day")});
        book.setCellInput(1, {0, 0}, QStringLiteral("apple"));
        CellStyle money;
        money.numberFormat = QStringLiteral("#,##0.00");
        book.sheetAt(0).setStyleIdAt({1, 1}, book.addStyle(money));
        FindOptions options;
        options.what = QStringLiteral("apple");
        // Formulas: constants and the formula text, any case.
        QCOMPARE(hitTexts(findAll(book, 0, options)), (QStringList{"0!A1", "0!C1", "0!A3"}));
        options.byRows = false; // by columns: A1, A3, then C1
        QCOMPARE(hitTexts(findAll(book, 0, options)), (QStringList{"0!A1", "0!A3", "0!C1"}));
        options.byRows = true;
        options.matchCase = true;
        QCOMPARE(hitTexts(findAll(book, 0, options)), (QStringList{"0!A1", "0!C1"}));
        options.matchCase = false;
        options.entireCell = true;
        QCOMPARE(hitTexts(findAll(book, 0, options)), (QStringList{"0!A1"})); // the formula "=…" is not the whole word
        options.entireCell = false;
        // Values: what the cells show (C1 shows "apple" + B1's shown text).
        options.lookIn = FindOptions::LookIn::Values;
        QCOMPARE(hitTexts(findAll(book, 0, options)), (QStringList{"0!A1", "0!C1", "0!A3"}));
        options.what = QStringLiteral("1,234.50");
        QCOMPARE(hitTexts(findAll(book, 0, options)), (QStringList{"0!B2"})); // the formatted number
        options.lookIn = FindOptions::LookIn::Formulas;
        QCOMPARE(hitTexts(findAll(book, 0, options)), QStringList{}); // typed as 1234.5
        // Notes.
        options.what = QStringLiteral("an*day");
        options.lookIn = FindOptions::LookIn::Notes;
        QCOMPARE(hitTexts(findAll(book, 0, options)), (QStringList{"0!D4"}));
        // Workbook scope: the sheets in order.
        options.what = QStringLiteral("apple");
        options.lookIn = FindOptions::LookIn::Formulas;
        options.wholeWorkbook = true;
        QCOMPARE(hitTexts(findAll(book, 0, options)), (QStringList{"0!A1", "0!C1", "0!A3", "1!A1"}));
        // Find Next: after the active cell, then the next sheet, then round again.
        const FindHit first{0, {0, 0}};
        QCOMPARE(hitTexts({*findNext(book, first, options, true)}), (QStringList{"0!C1"}));
        QCOMPARE(hitTexts({*findNext(book, {0, {2, 0}}, options, true)}), (QStringList{"1!A1"}));
        QCOMPARE(hitTexts({*findNext(book, {1, {0, 0}}, options, true)}), (QStringList{"0!A1"})); // wraps
        QCOMPARE(hitTexts({*findNext(book, first, options, false)}), (QStringList{"1!A1"}));       // backward wraps to the end
        QCOMPARE(hitTexts({*findNext(book, {0, {2, 0}}, options, false)}), (QStringList{"0!C1"}));
        options.wholeWorkbook = false;
        QCOMPARE(hitTexts({*findNext(book, {0, {2, 0}}, options, true)}), (QStringList{"0!A1"})); // only this sheet: wraps in it
        options.what = QStringLiteral("zzz");
        QVERIFY(!findNext(book, first, options, true).has_value());
        options.what.clear();
        QVERIFY(findAll(book, 0, options).isEmpty()); // nothing asked for
    }

    void findByFormat()
    {
        CellStyle bold;
        bold.bold = true;
        CellStyle money;
        money.bold = true;
        money.numberFormat = QStringLiteral("0.00");
        money.bg = StyleColor(Rgb{255, 255, 0});
        book.setCellInput(0, {0, 0}, QStringLiteral("x"));
        book.setCellInput(0, {1, 0}, QStringLiteral("5"));
        book.setCellInput(0, {2, 0}, QStringLiteral("x"));
        book.sheetAt(0).setStyleIdAt({0, 0}, book.addStyle(bold));
        book.sheetAt(0).setStyleIdAt({1, 0}, book.addStyle(money));
        book.sheetAt(0).setStyleIdAt({4, 4}, book.addStyle(bold)); // a blank bold cell
        FindOptions options;
        options.format.bold = true;
        QCOMPARE(hitTexts(findAll(book, 0, options)), (QStringList{"0!A1", "0!A2", "0!E5"})); // format alone: blank cells too
        options.what = QStringLiteral("x");
        QCOMPARE(hitTexts(findAll(book, 0, options)), (QStringList{"0!A1"})); // text and format
        options.what.clear();
        options.format = FormatFilter::fromStyle(money);
        QCOMPARE(hitTexts(findAll(book, 0, options)), (QStringList{"0!A2"}));
        QVERIFY(options.format.fillColor.has_value() && options.format.numberFormat == QStringLiteral("0.00"));
        QVERIFY(!FormatFilter::fromStyle(CellStyle{}).bold.has_value() && FormatFilter::fromStyle(CellStyle{}).isEmpty());
        options.format = {};
        options.format.fillColor = Rgb{255, 255, 0};
        QCOMPARE(hitTexts(findAll(book, 0, options)), (QStringList{"0!A2"}));
    }

    void replaceAllEdits()
    {
        book.setCellInput(0, {0, 0}, QStringLiteral("foo bar foo"));
        book.setCellInput(0, {1, 0}, QStringLiteral("=SUM(foo1:foo9)"));
        book.setCellInput(0, {2, 0}, QStringLiteral("FOO"));
        book.setCellInput(0, {3, 0}, QStringLiteral("food"));
        book.setCellInput(0, {4, 0}, QStringLiteral("12"));
        FindOptions options;
        options.what = QStringLiteral("foo");
        QList<ReplaceEdit> edits = replaceEdits(book, 0, options, QStringLiteral("$1"));
        QCOMPARE(edits.size(), 4);
        QCOMPARE(edits.at(0).input, QStringLiteral("$1 bar $1"));       // every occurrence; "$1" is just text
        QCOMPARE(edits.at(1).input, QStringLiteral("=SUM($11:$19)"));   // inside a formula
        QCOMPARE(edits.at(2).input, QStringLiteral("$1"));              // case-insensitive
        QCOMPARE(edits.at(3).input, QStringLiteral("$1d"));
        options.matchCase = true;
        QCOMPARE(replaceEdits(book, 0, options, QStringLiteral("x")).size(), 3); // all but "FOO"
        options.matchCase = false;
        options.entireCell = true;
        edits = replaceEdits(book, 0, options, QStringLiteral("gone"));
        QCOMPARE(edits.size(), 1); // only the cell that is just "FOO"
        QCOMPARE(edits.first().input, QStringLiteral("gone"));
        options.entireCell = false;
        options.what = QStringLiteral("f*o");
        // The asterisk takes the least that fits, as Excel's does: each "fo" goes, not "foo bar fo".
        QCOMPARE(replaceEdits(book, 0, options, QStringLiteral("_")).first().input, QStringLiteral("_o bar _o"));
    }
};

QTEST_APPLESS_MAIN(CalcFindSelectTest)
#include "tst_calc_find_select.moc"
