// SPDX-License-Identifier: GPL-3.0-or-later
// M108 (D-125): Data ▸ Sort — Excel's Sort dialog over the Workbook. Levels
// on values (numbers, text, logicals, errors, blanks), cell colours, font
// colours and conditional-format icons; custom lists; case sensitivity;
// left to right; the formulas, formats, notes, links, validations and
// conditional formats that move with their rows; the rows a filter hid;
// and the sort state kept by filters and tables.

#include "filter_apply.h"
#include "sort_range.h"
#include "structure.h"

#include "sheet.h"
#include "workbook.h"

#include <QtTest>

using namespace QindaOffice::Calc;

namespace {

CellAddr at(qint32 row, qint32 col)
{
    return {row, col};
}

void put(Workbook &book, qint32 row, qint32 col, const QString &input)
{
    book.setCellInput(0, at(row, col), input);
}

QStringList column(Workbook &book, qint32 col, qint32 from, qint32 to)
{
    QStringList out;
    for (qint32 r = from; r <= to; ++r) {
        out.append(toText(book.cellValue(0, r, col)));
    }
    return out;
}

SortLevel level(qint32 key, bool descending = false)
{
    SortLevel l;
    l.key = key;
    l.descending = descending;
    return l;
}

SortRequest request(const CellRange &range, const QList<SortLevel> &levels, bool header = true)
{
    SortRequest r;
    r.range = range;
    r.hasHeader = header;
    r.levels = levels;
    return r;
}

qint32 styleWithFill(Workbook &book, const Rgb &fill)
{
    CellStyle style;
    style.bg = StyleColor(fill);
    return book.addStyle(style);
}

qint32 styleWithInk(Workbook &book, const Rgb &ink)
{
    CellStyle style;
    style.fg = StyleColor(ink);
    return book.addStyle(style);
}

} // namespace

class CalcSortTest : public QObject {
    Q_OBJECT
private slots:
    void excelsOrderOfKinds();
    void descendingKeepsBlanksLast();
    void textIgnoresCaseUnlessAsked();
    void secondLevelBreaksTies();
    void customListOrdersAndDescends();
    void cellColorAndFontColorLevels();
    void iconLevelWithAConditionalFormat();
    void leftToRightSortsColumns();
    void formulasMoveWithTheirRows();
    void formatsNotesLinksAndMergesMove();
    void validationAndConditionalFormatFollowTheirCells();
    void uniformRulesAreLeftAlone();
    void filteredRowsStayWhereTheyAre();
    void sortStateIsKeptByTheFilterAndTheTable();
    void stateRoundTripsToARequest();
    void refusalsAreExcels();
    void oneLevelSortRangeKeepsWorking();
    void builtInListsAreDaysAndMonths();
};

void CalcSortTest::excelsOrderOfKinds()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    put(book, 0, 0, QStringLiteral("Key"));
    const QStringList inputs{QStringLiteral("banana"), QStringLiteral("10"), QStringLiteral("TRUE"), QStringLiteral("apple"),
                             QStringLiteral("2"), QStringLiteral("=1/0"), QStringLiteral("FALSE"), QStringLiteral("-5")};
    for (int i = 0; i < inputs.size(); ++i) {
        put(book, i + 1, 0, inputs.at(i));
    }
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(8, 0)}, {level(0)})).error.isEmpty());
    // Numbers, text, logicals, errors — and the header stayed.
    QCOMPARE(column(book, 0, 0, 8), (QStringList{QStringLiteral("Key"), QStringLiteral("-5"), QStringLiteral("2"),
                                                 QStringLiteral("10"), QStringLiteral("apple"), QStringLiteral("banana"),
                                                 QStringLiteral("FALSE"), QStringLiteral("TRUE"), QStringLiteral("#DIV/0!")}));
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(8, 0)}, {level(0, true)})).error.isEmpty());
    // Descending is the reverse of the kinds too.
    QCOMPARE(column(book, 0, 1, 8), (QStringList{QStringLiteral("#DIV/0!"), QStringLiteral("TRUE"), QStringLiteral("FALSE"),
                                                 QStringLiteral("banana"), QStringLiteral("apple"), QStringLiteral("10"),
                                                 QStringLiteral("2"), QStringLiteral("-5")}));
}

void CalcSortTest::descendingKeepsBlanksLast()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    put(book, 0, 0, QStringLiteral("3"));
    put(book, 2, 0, QStringLiteral("9"));
    put(book, 3, 0, QStringLiteral("1"));
    for (const bool descending : {false, true}) {
        QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(3, 0)}, {level(0, descending)}, false)).error.isEmpty());
        QVERIFY2(isBlank(book.cellValue(0, 3, 0)), "a blank floated up");
    }
    QCOMPARE(column(book, 0, 0, 2), (QStringList{QStringLiteral("9"), QStringLiteral("3"), QStringLiteral("1")}));
}

void CalcSortTest::textIgnoresCaseUnlessAsked()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    const QStringList texts{QStringLiteral("b"), QStringLiteral("A"), QStringLiteral("a"), QStringLiteral("B"), QStringLiteral("c")};
    for (int i = 0; i < texts.size(); ++i) {
        put(book, i, 0, QStringLiteral("'") + texts.at(i));
        put(book, i, 1, QString::number(i)); // original position
    }
    // Case-insensitive and stable: A (1) before a (2), b (0) before B (3).
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(4, 1)}, {level(0)}, false)).error.isEmpty());
    QCOMPARE(column(book, 1, 0, 4), (QStringList{QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("0"),
                                                 QStringLiteral("3"), QStringLiteral("4")}));
    // Case sensitive: a lower-case letter before its capital.
    SortRequest sensitive = request({at(0, 0), at(4, 1)}, {level(0)}, false);
    sensitive.caseSensitive = true;
    QVERIFY(sortWorkbookRange(book, 0, sensitive).error.isEmpty());
    QCOMPARE(column(book, 0, 0, 4), (QStringList{QStringLiteral("a"), QStringLiteral("A"), QStringLiteral("b"),
                                                 QStringLiteral("B"), QStringLiteral("c")}));
}

void CalcSortTest::secondLevelBreaksTies()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    const QList<QStringList> rows{{QStringLiteral("East"), QStringLiteral("30")}, {QStringLiteral("West"), QStringLiteral("10")},
                                  {QStringLiteral("East"), QStringLiteral("10")}, {QStringLiteral("West"), QStringLiteral("20")},
                                  {QStringLiteral("East"), QStringLiteral("20")}};
    put(book, 0, 0, QStringLiteral("Region"));
    put(book, 0, 1, QStringLiteral("Sales"));
    for (int r = 0; r < rows.size(); ++r) {
        put(book, r + 1, 0, rows.at(r).at(0));
        put(book, r + 1, 1, rows.at(r).at(1));
    }
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(5, 1)}, {level(0), level(1, true)})).error.isEmpty());
    QCOMPARE(column(book, 0, 1, 5), (QStringList{QStringLiteral("East"), QStringLiteral("East"), QStringLiteral("East"),
                                                 QStringLiteral("West"), QStringLiteral("West")}));
    QCOMPARE(column(book, 1, 1, 5), (QStringList{QStringLiteral("30"), QStringLiteral("20"), QStringLiteral("10"),
                                                 QStringLiteral("20"), QStringLiteral("10")}));
}

void CalcSortTest::customListOrdersAndDescends()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    const QStringList days{QStringLiteral("Wed"), QStringLiteral("Mon"), QStringLiteral("sun"), QStringLiteral("Zed"),
                           QStringLiteral("Tue"), QStringLiteral("Abe")};
    for (int i = 0; i < days.size(); ++i) {
        put(book, i, 0, days.at(i));
    }
    SortLevel byDay = level(0);
    byDay.customList = sortOrderLists().first(); // Sun, Mon, Tue …
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(5, 0)}, {byDay}, false)).error.isEmpty());
    // The list's items in list order; the others after them, in order.
    QCOMPARE(column(book, 0, 0, 5), (QStringList{QStringLiteral("sun"), QStringLiteral("Mon"), QStringLiteral("Tue"),
                                                 QStringLiteral("Wed"), QStringLiteral("Abe"), QStringLiteral("Zed")}));
    byDay.descending = true;
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(5, 0)}, {byDay}, false)).error.isEmpty());
    QCOMPARE(column(book, 0, 0, 5), (QStringList{QStringLiteral("Zed"), QStringLiteral("Abe"), QStringLiteral("Wed"),
                                                 QStringLiteral("Tue"), QStringLiteral("Mon"), QStringLiteral("sun")}));
}

void CalcSortTest::cellColorAndFontColorLevels()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    Sheet &sheet = book.sheetAt(0);
    const Rgb red{255, 0, 0};
    const Rgb green{0, 176, 80};
    const qint32 fillRed = styleWithFill(book, red);
    const qint32 fillGreen = styleWithFill(book, green);
    const qint32 inkRed = styleWithInk(book, red);
    // value: tag, fill: A=red, B=green, C=none, D=green, E=red
    const QStringList tags{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d"), QStringLiteral("e")};
    const QList<qint32> fills{fillRed, fillGreen, 0, fillGreen, fillRed};
    for (int i = 0; i < 5; ++i) {
        put(book, i, 0, tags.at(i));
        put(book, i, 1, QString::number(i));
        sheet.setStyleIdAt(at(i, 0), fills.at(i));
    }
    SortLevel byGreen = level(0);
    byGreen.by = SortCondition::By::CellColor;
    byGreen.color = green;
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(4, 1)}, {byGreen}, false)).error.isEmpty());
    // Green on top, the rest in their order (stable).
    QCOMPARE(column(book, 0, 0, 4), (QStringList{QStringLiteral("b"), QStringLiteral("d"), QStringLiteral("a"),
                                                 QStringLiteral("c"), QStringLiteral("e")}));
    // Red On Bottom ("descending" for a colour), then "No Cell Color" on top.
    SortLevel redBottom = level(0, true);
    redBottom.by = SortCondition::By::CellColor;
    redBottom.color = red;
    SortLevel none = level(0);
    none.by = SortCondition::By::CellColor; // nullopt: No Fill
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(4, 1)}, {redBottom, none}, false)).error.isEmpty());
    QCOMPARE(column(book, 0, 0, 4), (QStringList{QStringLiteral("c"), QStringLiteral("b"), QStringLiteral("d"),
                                                 QStringLiteral("a"), QStringLiteral("e")}));
    // Font colour.
    for (int i = 0; i < 5; ++i) {
        sheet.setStyleIdAt(at(i, 0), i % 2 == 0 ? 0 : inkRed);
    }
    SortLevel inkLevel = level(0);
    inkLevel.by = SortCondition::By::FontColor;
    inkLevel.color = red;
    const QStringList before = column(book, 0, 0, 4);
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(4, 1)}, {inkLevel}, false)).error.isEmpty());
    const QStringList after = column(book, 0, 0, 4);
    QCOMPARE(after.first(), before.at(1)); // the first red-ink row came to the top
    QCOMPARE(after.size(), 5);
}

void CalcSortTest::iconLevelWithAConditionalFormat()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    const QList<double> values{50, 5, 90, 20, 70};
    for (int i = 0; i < values.size(); ++i) {
        put(book, i, 0, QString::number(values.at(i)));
        put(book, i, 1, QString(QLatin1Char('a' + i)));
    }
    CondFormatRule rule;
    rule.range = {at(0, 0), at(4, 0)};
    rule.op = CondFormatRule::Op::IconSet;
    rule.iconSet = QStringLiteral("3Arrows");
    rule.thresholds = {{CfThreshold::Type::Min, {}, true}, {CfThreshold::Type::Percent, QStringLiteral("33"), true},
                       {CfThreshold::Type::Percent, QStringLiteral("67"), true}};
    sheet.setCondFormats({rule});
    book.recalcAll();
    // The top icon (index 2: 70 and 90) goes first.
    SortLevel top = level(0);
    top.by = SortCondition::By::Icon;
    top.iconSet = QStringLiteral("3Arrows");
    top.iconId = 2;
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(4, 1)}, {top}, false)).error.isEmpty());
    QCOMPARE(column(book, 1, 0, 1), (QStringList{QStringLiteral("c"), QStringLiteral("e")}));
}

void CalcSortTest::leftToRightSortsColumns()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    // Row 0: labels (the "header" column is column 0), row 1: keys.
    put(book, 0, 0, QStringLiteral("name"));
    put(book, 1, 0, QStringLiteral("key"));
    const QStringList names{QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("z")};
    const QStringList keys{QStringLiteral("30"), QStringLiteral("10"), QStringLiteral("20")};
    for (int c = 0; c < 3; ++c) {
        put(book, 0, c + 1, names.at(c));
        put(book, 1, c + 1, keys.at(c));
        put(book, 2, c + 1, QStringLiteral("=%1*2").arg(QString(QLatin1Char('B' + c)) + QStringLiteral("2")));
    }
    SortRequest sideways = request({at(0, 0), at(2, 3)}, {level(1)}); // sort on row 1
    sideways.leftToRight = true;
    QVERIFY(sortWorkbookRange(book, 0, sideways).error.isEmpty());
    QCOMPARE((QStringList{toText(book.cellValue(0, 0, 1)), toText(book.cellValue(0, 0, 2)), toText(book.cellValue(0, 0, 3))}),
             (QStringList{QStringLiteral("y"), QStringLiteral("z"), QStringLiteral("x")}));
    // The formulas moved sideways keep meaning "twice the key above me".
    QCOMPARE(book.sheetAt(0).cellAt(at(2, 1))->formula, QStringLiteral("B2*2"));
    QCOMPARE(toNumber(book.cellValue(0, 2, 3)).value_or(-1), 60.0);
    QCOMPARE(toText(book.cellValue(0, 0, 0)), QStringLiteral("name")); // the label column stayed
}

void CalcSortTest::formulasMoveWithTheirRows()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    put(book, 0, 0, QStringLiteral("k"));
    put(book, 0, 2, QStringLiteral("rate"));
    put(book, 0, 3, QStringLiteral("0.5"));
    const QStringList keys{QStringLiteral("3"), QStringLiteral("1"), QStringLiteral("2")};
    for (int r = 0; r < 3; ++r) {
        put(book, r + 1, 0, keys.at(r));
        put(book, r + 1, 1, QStringLiteral("=A%1*$D$1+A%2").arg(r + 2).arg(r + 2)); // own row, absolute D1
    }
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(3, 1)}, {level(0)})).error.isEmpty());
    QCOMPARE(book.sheetAt(0).cellAt(at(1, 1))->formula, QStringLiteral("A2*$D$1+A2"));
    QCOMPARE(toNumber(book.cellValue(0, 1, 1)).value_or(-1), 1.5);
    QCOMPARE(toNumber(book.cellValue(0, 3, 1)).value_or(-1), 4.5);
    // A change to the absolute input still reaches every moved formula.
    put(book, 0, 3, QStringLiteral("1"));
    QCOMPARE(toNumber(book.cellValue(0, 3, 1)).value_or(-1), 6.0);
}

void CalcSortTest::formatsNotesLinksAndMergesMove()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    for (int r = 0; r < 3; ++r) {
        put(book, r, 0, QString::number(3 - r)); // 3, 2, 1
        put(book, r, 1, QStringLiteral("t%1").arg(r));
        sheet.setStyleIdAt(at(r, 0), styleWithFill(book, Rgb{quint8(10 * r), 0, 0}));
        sheet.setCommentAt(at(r, 1), CellComment{QStringLiteral("a"), QStringLiteral("note %1").arg(r)});
    }
    sheet.setHyperlinks({{{at(0, 1), at(0, 1)}, QStringLiteral("https://example.org"), {}, {}, {}}});
    sheet.addMerge({at(2, 1), at(2, 2)}); // one-row merge B3:C3
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(2, 2)}, {level(0)}, false)).error.isEmpty());
    QCOMPARE(column(book, 1, 0, 2), (QStringList{QStringLiteral("t2"), QStringLiteral("t1"), QStringLiteral("t0")}));
    // The note, the link, the merge and the fill went with their row.
    QCOMPARE(sheet.commentAt(at(0, 1))->text, QStringLiteral("note 2"));
    QCOMPARE(sheet.commentAt(at(2, 1))->text, QStringLiteral("note 0"));
    QCOMPARE(sheet.hyperlinks().first().range.topLeft.row, 2);
    QVERIFY(sheet.mergeCovering(at(0, 2)) != nullptr);
    QVERIFY(sheet.mergeCovering(at(2, 2)) == nullptr);
    QCOMPARE(book.style(sheet.styleIdAt(at(0, 0)))->bg->rgb(), (Rgb{20, 0, 0}));
    QCOMPARE(book.style(sheet.styleIdAt(at(2, 0)))->bg->rgb(), (Rgb{0, 0, 0}));
}

void CalcSortTest::validationAndConditionalFormatFollowTheirCells()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    for (int r = 0; r < 4; ++r) {
        put(book, r, 0, QString::number(4 - r)); // 4 3 2 1
    }
    // A validation and a highlight on the first row only (the "4").
    ValidationRule validation;
    validation.kind = ValidationRule::Kind::WholeNumber;
    validation.range = {at(0, 0), at(0, 0)};
    sheet.setValidations({validation});
    CondFormatRule highlight;
    highlight.range = {at(0, 0), at(0, 0)};
    highlight.op = CondFormatRule::Op::GreaterThan;
    highlight.first = 0;
    highlight.format.background = Rgb{255, 255, 0};
    sheet.setCondFormats({highlight});
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(3, 0)}, {level(0)}, false)).error.isEmpty());
    // The 4 is the last row now; its rules went with it.
    QCOMPARE(sheet.validations().first().range.topLeft.row, 3);
    QCOMPARE(sheet.condFormats().first().range.topLeft.row, 3);
    QVERIFY(book.condFormatFor(0, at(3, 0)).background.has_value());
    QVERIFY(!book.condFormatFor(0, at(0, 0)).background.has_value());
}

void CalcSortTest::uniformRulesAreLeftAlone()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    for (int r = 0; r < 4; ++r) {
        put(book, r, 0, QString::number(4 - r));
    }
    CondFormatRule wide;
    wide.range = {at(0, 0), at(3, 0)};
    wide.op = CondFormatRule::Op::GreaterThan;
    wide.first = 2;
    wide.format.background = Rgb{1, 2, 3};
    sheet.setCondFormats({wide});
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(3, 0)}, {level(0)}, false)).error.isEmpty());
    QCOMPARE(sheet.condFormats().size(), 1);
    QCOMPARE(sheet.condFormats().first().range, (CellRange{at(0, 0), at(3, 0)}));
}

void CalcSortTest::filteredRowsStayWhereTheyAre()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    put(book, 0, 0, QStringLiteral("grade"));
    put(book, 0, 1, QStringLiteral("name"));
    const QStringList grades{QStringLiteral("C"), QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("A"), QStringLiteral("C")};
    for (int r = 0; r < grades.size(); ++r) {
        put(book, r + 1, 0, grades.at(r));
        put(book, r + 1, 1, QStringLiteral("n%1").arg(r));
    }
    AutoFilter filter;
    filter.range = {at(0, 0), at(5, 1)};
    filter.active = true;
    filter.columns.insert(0, valuesFilter({QStringLiteral("A"), QStringLiteral("C")}, false)); // hides the B (row 3)
    sheet.setAutoFilter(filter);
    QCOMPARE(applyFilters(book, 0), 1);
    QVERIFY(sheet.filteredOutRows().contains(3));
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(5, 1)}, {level(0)})).error.isEmpty());
    // The hidden B is still in row 3 (index); the visible rows sorted among themselves.
    QCOMPARE(column(book, 0, 1, 5), (QStringList{QStringLiteral("A"), QStringLiteral("A"), QStringLiteral("B"),
                                                 QStringLiteral("C"), QStringLiteral("C")}));
    QCOMPARE(toText(book.cellValue(0, 3, 0)), QStringLiteral("B"));
    QVERIFY(sheet.filteredOutRows().contains(3));
}

void CalcSortTest::sortStateIsKeptByTheFilterAndTheTable()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    for (int r = 0; r < 4; ++r) {
        put(book, r, 0, r == 0 ? QStringLiteral("h") : QString::number(4 - r));
        put(book, r, 1, QStringLiteral("x%1").arg(r));
    }
    AutoFilter filter;
    filter.range = {at(0, 0), at(3, 1)};
    filter.active = true;
    sheet.setAutoFilter(filter);
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(3, 1)}, {level(0, true)})).error.isEmpty());
    QVERIFY(sheet.autoFilter().sortState.has_value());
    const SortState &state = *sheet.autoFilter().sortState;
    QCOMPARE(state.ref, (CellRange{at(1, 0), at(3, 1)}));
    QCOMPARE(state.conditions.size(), 1);
    QCOMPARE(state.conditions.first().ref, (CellRange{at(1, 0), at(3, 0)}));
    QVERIFY(state.conditions.first().descending);
    // The dropdown of column A knows which way it is sorted.
    const FilterColumnInfo info = filterColumnInfo(book, 0, *filterViewAtHeader(sheet, at(0, 0)), 0);
    QCOMPARE(info.sorted, -1);

    // A table keeps its own.
    Workbook other;
    Sheet &second = other.addSheet(QStringLiteral("T"));
    for (int r = 0; r < 4; ++r) {
        other.setCellInput(0, at(r, 0), r == 0 ? QStringLiteral("h") : QString::number(r));
    }
    TableSpec table;
    table.name = QStringLiteral("Table1");
    table.range = {at(0, 0), at(3, 0)};
    table.columnNames = {QStringLiteral("h")};
    second.setTables({table});
    QVERIFY(sortWorkbookRange(other, 0, request({at(0, 0), at(3, 0)}, {level(0, true)})).error.isEmpty());
    QVERIFY(second.tables().first().filter.sortState.has_value());
    QCOMPARE(column(other, 0, 1, 3), (QStringList{QStringLiteral("3"), QStringLiteral("2"), QStringLiteral("1")}));
}

void CalcSortTest::stateRoundTripsToARequest()
{
    SortRequest original = request({at(1, 2), at(9, 5)}, {level(3, true), level(2)});
    original.levels[1].by = SortCondition::By::CellColor;
    original.levels[1].color = Rgb{1, 2, 3};
    original.levels[0].customList = {QStringLiteral("lo"), QStringLiteral("hi")};
    original.caseSensitive = true;
    const SortState state = sortStateOf(original);
    QCOMPARE(state.ref, (CellRange{at(2, 2), at(9, 5)}));
    QCOMPARE(state.conditions.at(0).customList, QStringLiteral("lo,hi"));
    const SortRequest back = sortRequestOf(state);
    QVERIFY(!back.hasHeader);
    QCOMPARE(back.range, state.ref);
    QCOMPARE(back.levels.at(0).key, 3);
    QCOMPARE(back.levels.at(0).customList, (QStringList{QStringLiteral("lo"), QStringLiteral("hi")}));
    QCOMPARE(back.levels.at(1).color, std::optional<Rgb>(Rgb{1, 2, 3}));
    QVERIFY(back.caseSensitive);
}

void CalcSortTest::refusalsAreExcels()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    for (int r = 0; r < 4; ++r) {
        put(book, r, 0, QString::number(r));
    }
    sheet.addMerge({at(1, 0), at(2, 0)}); // two rows: not the same size as the rest
    SortResult merged = sortWorkbookRange(book, 0, request({at(0, 0), at(3, 0)}, {level(0, true)}, false));
    QVERIFY(merged.error.contains(QStringLiteral("merged cells")));
    QCOMPARE(toText(book.cellValue(0, 0, 0)), QStringLiteral("0")); // nothing moved
    sheet.clearMerges();
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(3, 0)}, {}, false)).error.contains(QStringLiteral("level")));
    SortRequest tooMany = request({at(0, 0), at(3, 0)}, {}, false);
    for (int i = 0; i < kMaxSortLevels + 1; ++i) {
        tooMany.levels.append(level(0));
    }
    QVERIFY(sortWorkbookRange(book, 0, tooMany).error.contains(QStringLiteral("64")));
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(3, 0)}, {level(7)}, false)).error.contains(QStringLiteral("outside")));
    // An array formula is not sorted through.
    put(book, 0, 2, QStringLiteral("=SEQUENCE(3)"));
    book.recalcAll();
    QVERIFY(sortWorkbookRange(book, 0, request({at(0, 0), at(3, 2)}, {level(0, true)}, false)).error.contains(QStringLiteral("array")));
}

void CalcSortTest::oneLevelSortRangeKeepsWorking()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    put(book, 0, 0, QStringLiteral("3"));
    put(book, 1, 0, QStringLiteral("1"));
    put(book, 2, 0, QStringLiteral("2"));
    sortRange(book, 0, {at(0, 0), at(2, 0)}, 0, false, false);
    QCOMPARE(column(book, 0, 0, 2), (QStringList{QStringLiteral("3"), QStringLiteral("2"), QStringLiteral("1")}));
}

void CalcSortTest::builtInListsAreDaysAndMonths()
{
    const QList<QStringList> lists = sortOrderLists();
    QCOMPARE(lists.size(), 4);
    QCOMPARE(lists.at(0).first(), QStringLiteral("Sun"));
    QCOMPARE(lists.at(1).last(), QStringLiteral("Saturday"));
    QCOMPARE(lists.at(2).size(), 12);
    QCOMPARE(lists.at(3).at(5), QStringLiteral("June"));
}

QTEST_MAIN(CalcSortTest)
#include "tst_calc_sort.moc"
