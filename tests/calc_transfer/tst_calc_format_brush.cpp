// SPDX-License-Identifier: GPL-3.0-or-later
#include "format_brush.h"
#include <QtTest>
using namespace QindaOffice::Calc;
using namespace QindaOffice::CalcTransfer;
namespace
{
CellStyle styleAt(const Workbook &book, int sheet, CellAddr at)
{
    const auto *style = book.style(book.sheetAt(sheet).styleIdAt(at));
    return style ? *style : CellStyle{};
}
void sheets(Workbook &book)
{
    book.addSheet(QStringLiteral("Source"));
    book.addSheet(QStringLiteral("Target"));
}
class Watch final : public UserFunctionProvider
{
  public:
    int calls = 0;
    bool hasFunction(const QString &name) const override { return name == QLatin1String("WATCH"); }
    bool isVolatile(const QString &) const override { return false; }
    Arg call(const QString &, const QVector<Arg> &, const EvalContext &) override
    {
        ++calls;
        return Value(42.0);
    }
};
} // namespace
class FormatBrushTest : public QObject
{
    Q_OBJECT
  private slots:
    void wholeRowsCarryDistantFormatsAndPreserveContent()
    {
        Workbook book;
        sheets(book);
        CellStyle bold;
        bold.bold = true;
        CellStyle italic;
        italic.italic = true;
        auto &source = book.sheetAt(0);
        auto &target = book.sheetAt(1);
        source.setRowStyleId(1, book.addStyle(bold));
        source.setStyleIdAt({1, 15000}, book.addStyle(italic));
        source.setRowHeight(1, 48);
        target.setStyleIdAt({5, 12000}, book.addStyle(italic));
        target.setStyleIdAt({6, 12000}, book.addStyle(italic));
        target.setCommentAt({5, 15000}, {QStringLiteral("Author"), QStringLiteral("Keep note")});
        ValidationRule validation;
        validation.range = {{5, 0}, {5, 0}};
        validation.min = 1;
        validation.max = 10;
        target.setValidations({validation});
        auto watch = std::make_shared<Watch>();
        book.setUserFunctions(watch);
        book.setCellInput(1, {5, 15000}, QStringLiteral("=WATCH()"));
        watch->calls = 0;
        const auto brush = captureFormatBrush(book, 0, {{1, 0}, {1, 1}}, LineKind::Rows);
        QVERIFY(brush);
        QCOMPARE(brush->cells.size(), 1);
        source.setRowStyleId(1, book.addStyle(italic)); // held brush is detached
        QString error;
        const auto before = target.styleIds();
        const auto paint = prepareFormatPaint(book, 1, *brush, {{{5, 0}, {5, 0}}}, LineKind::Rows, &error);
        QVERIFY2(paint, qPrintable(error));
        QCOMPARE(target.styleIds(), before);
        QVERIFY(paint->changesRowSizes());
        applyFormatPaint(book, *paint);
        QCOMPARE(watch->calls, 0);
        QCOMPARE(book.cellValue(1, 5, 15000), Value(42.0));
        QCOMPARE(target.cellAt({5, 15000})->formula, QStringLiteral("WATCH()"));
        QCOMPARE(target.validations(), (QList<ValidationRule>{validation}));
        QVERIFY(target.commentAt({5, 15000}) != nullptr);
        QVERIFY(styleAt(book, 1, {5, 14000}).bold);
        QVERIFY(styleAt(book, 1, {5, 12000}).bold);
        QVERIFY(!styleAt(book, 1, {5, 12000}).italic);
        QVERIFY(styleAt(book, 1, {5, 15000}).italic);
        QVERIFY(styleAt(book, 1, {6, 12000}).italic);
        QCOMPARE(target.rowHeight(5), 48.0);
        QVERIFY(target.styleIds().size() < 5);
    }
    void wholeColumnsResolveSourceAndTargetRowDefaults()
    {
        Workbook book;
        sheets(book);
        CellStyle bold;
        bold.bold = true;
        CellStyle italic;
        italic.italic = true;
        CellStyle number;
        number.numberFormat = QStringLiteral("0.00");
        auto &source = book.sheetAt(0);
        auto &target = book.sheetAt(1);
        source.setColumnStyleId(2, book.addStyle(bold));
        source.setRowStyleId(900000, book.addStyle(italic));
        source.setStyleIdAt({800000, 2}, book.addStyle(number));
        source.setColumnWidth(2, 190);
        target.setRowStyleId(500000, book.addStyle(italic));
        const auto brush = captureFormatBrush(book, 0, {{0, 2}, {10, 2}}, LineKind::Columns);
        QVERIFY(brush);
        QCOMPARE(brush->cells.size(), 1);
        QString error;
        const auto paint = prepareFormatPaint(book, 1, *brush, {{{0, 6}, {0, 7}}}, LineKind::Columns, &error);
        QVERIFY2(paint, qPrintable(error));
        applyFormatPaint(book, *paint);
        for (int col : {6, 7})
        {
            QVERIFY(styleAt(book, 1, {400000, col}).bold);
            QVERIFY(styleAt(book, 1, {500000, col}).bold);
            QVERIFY(!styleAt(book, 1, {500000, col}).italic);
            QVERIFY(styleAt(book, 1, {900000, col}).italic);
            QCOMPARE(styleAt(book, 1, {800000, col}).numberFormat, QStringLiteral("0.00"));
            QCOMPARE(target.columnWidth(col), 190.0);
        }
        QCOMPARE(target.styleIds().size(), 6);
        QVERIFY(styleAt(book, 1, {500000, 5}).italic);
    }
    void clippedFormulasAndOutsideRulesKeepTheirAnchors()
    {
        Workbook book;
        sheets(book);
        CondFormatRule copied;
        copied.range = {{0, 0}, {2, 1}};
        copied.op = CondFormatRule::Op::Expression;
        copied.formula = QStringLiteral("A1>$F$1");
        CondFormatRule bar;
        bar.range = copied.range;
        bar.op = CondFormatRule::Op::DataBar;
        bar.thresholds = {{CfThreshold::Type::Formula, QStringLiteral("B1")}, {CfThreshold::Type::Max, {}}};
        bar.colors = {{0, 128, 0}};
        book.sheetAt(0).setCondFormats({copied, bar});
        CondFormatRule kept;
        kept.range = {{3, 3}, {7, 7}};
        kept.op = CondFormatRule::Op::Expression;
        kept.formula = QStringLiteral("D4<0");
        book.sheetAt(1).setCondFormats({kept});
        const auto brush = captureFormatBrush(book, 0, {{1, 0}, {1, 1}}, LineKind::Cells);
        QVERIFY(brush);
        QCOMPARE(brush->rules.size(), 2);
        QString error;
        // Three rows, five columns: includes a partial last tile.
        const auto paint = prepareFormatPaint(book, 1, *brush, {{{3, 3}, {5, 7}}}, LineKind::Cells, &error);
        QVERIFY2(paint, qPrintable(error));
        applyFormatPaint(book, *paint);
        const auto &rules = book.sheetAt(1).condFormats();
        QCOMPARE(rules.size(), 3);
        QCOMPARE(rules.at(0).range, (CellRange{{6, 3}, {7, 7}}));
        QCOMPARE(rules.at(0).formula, QStringLiteral("D7<0"));
        QCOMPARE(rules.at(1).range, (CellRange{{3, 3}, {5, 7}}));
        QCOMPARE(rules.at(1).formula, QStringLiteral("D4>$F$1"));
        QCOMPARE(rules.at(2).thresholds.first().value, QStringLiteral("E4"));
    }
    void uniformWholeSheetKeepsOneStatisticalRuleAndSparseDefaults()
    {
        Workbook book;
        sheets(book);
        CellStyle bold;
        bold.bold = true;
        book.sheetAt(0).setStyleIdAt({0, 0}, book.addStyle(bold));
        CondFormatRule rule;
        rule.range = {{0, 0}, {0, 0}};
        rule.op = CondFormatRule::Op::DataBar;
        rule.thresholds = {{CfThreshold::Type::Min, {}}, {CfThreshold::Type::Max, {}}};
        book.sheetAt(0).setCondFormats({rule});
        auto &target = book.sheetAt(1);
        target.setRowStyleId(4, 0);
        target.setStyleIdAt({900000, 15000}, 0);
        book.setCellValue(1, {0, 0}, Value(1.0));
        book.setCellValue(1, {1, 0}, Value(9.0));
        const auto brush = captureFormatBrush(book, 0, {{0, 0}, {0, 0}}, LineKind::Cells);
        QVERIFY(brush);
        const CellRange whole{{0, 0}, {Sheet::kMaxRows - 1, Sheet::kMaxCols - 1}};
        QString error;
        const auto paint = prepareFormatPaint(book, 1, *brush, {whole}, LineKind::Cells, &error);
        QVERIFY2(paint, qPrintable(error));
        applyFormatPaint(book, *paint);
        QVERIFY(target.styleIds().isEmpty());
        QVERIFY(target.rowStyleIds().isEmpty());
        QCOMPARE(target.columnStyleIds().size(), Sheet::kMaxCols);
        QVERIFY(styleAt(book, 1, {900000, 15000}).bold);
        QCOMPARE(target.condFormats().size(), 1);
        QCOMPARE(target.condFormats().first().range, whole);
        QVERIFY(target.condFormats().first().moreRanges.isEmpty());
        QCOMPARE(book.cellValue(1, 1, 0), Value(9.0));
    }
    void mergeTilesAndBoundsAreCheckedBeforeMutation()
    {
        Workbook book;
        sheets(book);
        book.sheetAt(0).addMerge({{0, 0}, {0, 1}});
        const auto brush = captureFormatBrush(book, 0, {{0, 0}, {1, 1}}, LineKind::Cells);
        QVERIFY(brush);
        QString error;
        QVERIFY(!prepareFormatPaint(book, 1, *brush, {{{4, 4}, {6, 6}}}, LineKind::Cells, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(book.sheetAt(1).merges().isEmpty());
        QVERIFY(!prepareFormatPaint(book, 1, *brush, {{{0, Sheet::kMaxCols - 1}, {0, Sheet::kMaxCols - 1}}},
                                    LineKind::Cells, &error));
        const auto paint = prepareFormatPaint(book, 1, *brush, {{{4, 4}, {7, 7}}}, LineKind::Cells, &error);
        QVERIFY2(paint, qPrintable(error));
        applyFormatPaint(book, *paint);
        QCOMPARE(book.sheetAt(1).merges().size(), 4);
        QVERIFY(book.sheetAt(1).merges().contains({{6, 6}, {6, 7}}));
        QVERIFY(!captureFormatBrush(book, 0, {{0, 0}, {0, 0}}, LineKind::Cells, &error));
    }
    void protectedDefaultsAndExplicitOverridesAreComparedWithoutDenseScanning()
    {
        Workbook book;
        sheets(book);
        CellStyle unlocked;
        unlocked.locked = false;
        book.sheetAt(0).setColumnStyleId(0, book.addStyle(unlocked));
        auto &target = book.sheetAt(1);
        target.setColumnStyleId(4, book.addStyle(unlocked));
        auto p = target.protection();
        p.enabled = true;
        p.formatCells = p.formatColumns = false;
        target.setProtection(p);
        const auto brush = captureFormatBrush(book, 0, {{0, 0}, {0, 0}}, LineKind::Columns);
        QVERIFY(brush);
        QString error;
        QVERIFY(prepareFormatPaint(book, 1, *brush, {{{0, 4}, {0, 4}}}, LineKind::Columns, &error));
        target.setRowStyleId(900000, 0); // one locked crossing must refuse the entire column
        QVERIFY(!prepareFormatPaint(book, 1, *brush, {{{0, 4}, {0, 4}}}, LineKind::Columns, &error));
        QVERIFY(!error.isEmpty());
        target.setStyleIdAt({900000, 4}, book.addStyle(unlocked)); // override hides that crossing's lock
        QVERIFY(prepareFormatPaint(book, 1, *brush, {{{0, 4}, {0, 4}}}, LineKind::Columns, &error));
        CellStyle hidden = unlocked;
        hidden.hiddenFormula = true;
        target.setStyleIdAt({800000, 4}, book.addStyle(hidden));
        QVERIFY(!prepareFormatPaint(book, 1, *brush, {{{0, 4}, {0, 4}}}, LineKind::Columns, &error));
    }
    void explicitNormalAndDefaultGeometryReplaceOldLineOverrides()
    {
        Workbook book;
        sheets(book);
        auto &source = book.sheetAt(0);
        auto &target = book.sheetAt(1);
        CellStyle bold;
        bold.bold = true;
        CellStyle italic;
        italic.italic = true;
        source.setRowStyleId(0, 0); // explicit Normal masks this source column
        source.setColumnStyleId(3, book.addStyle(bold));
        target.setColumnStyleId(3, book.addStyle(italic));
        target.setRowStyleId(5, book.addStyle(italic));
        target.setStyleIdAt({5, 15000}, book.addStyle(italic));
        target.setRowHeight(5, 80);
        auto brush = captureFormatBrush(book, 0, {{0, 0}, {0, 1}}, LineKind::Rows);
        QVERIFY(brush);
        QString error;
        auto paint = prepareFormatPaint(book, 1, *brush, {{{5, 0}, {5, 1}}}, LineKind::Rows, &error);
        QVERIFY2(paint, qPrintable(error));
        applyFormatPaint(book, *paint);
        QCOMPARE(target.rowStyleId(5), 0);
        QVERIFY(!styleAt(book, 1, {5, 3}).bold);
        QVERIFY(!styleAt(book, 1, {5, 3}).italic);
        QVERIFY(!styleAt(book, 1, {5, 15000}).italic);
        QCOMPARE(target.rowHeight(5), source.rowHeight(0));
        QVERIFY(!target.rowHeights().contains(5));
        source.setDefaultColumnWidth(110);
        target.setColumnWidth(6, 200);
        target.setRowStyleId(500000, book.addStyle(italic));
        brush = captureFormatBrush(book, 0, {{0, 2}, {0, 2}}, LineKind::Columns);
        QVERIFY(brush);
        source.setDefaultColumnWidth(130); // captured default is independent of later source edits
        paint = prepareFormatPaint(book, 1, *brush, {{{0, 6}, {0, 6}}}, LineKind::Columns, &error);
        QVERIFY2(paint, qPrintable(error));
        applyFormatPaint(book, *paint);
        QCOMPARE(target.columnWidth(6), 110.0);
        QVERIFY(!styleAt(book, 1, {500000, 6}).italic);
        QVERIFY(styleAt(book, 1, {500000, 5}).italic);
    }
    void wholeSheetBrushCopiesSparseLayersWithoutCopyingDataOrGeometry()
    {
        Workbook book;
        sheets(book);
        CellStyle bold;
        bold.bold = true;
        CellStyle italic;
        italic.italic = true;
        auto &source = book.sheetAt(0);
        auto &target = book.sheetAt(1);
        source.setRowStyleId(700000, book.addStyle(bold));
        source.setColumnStyleId(15000, book.addStyle(italic));
        source.setStyleIdAt({700000, 15000}, 0);
        source.setColumnWidth(15000, 180);
        target.setRowStyleId(0, book.addStyle(italic));
        target.setColumnWidth(15000, 210);
        book.setCellValue(1, {700000, 15000}, Value(123.0));
        const CellRange whole{{0, 0}, {Sheet::kMaxRows - 1, Sheet::kMaxCols - 1}};
        const auto brush = captureFormatBrush(book, 0, whole, LineKind::Cells);
        QVERIFY(brush);
        QCOMPARE(brush->cells.size(), 1);
        QCOMPARE(brush->rows.size(), 1);
        QCOMPARE(brush->columns.size(), 1);
        QString error;
        const auto paint = prepareFormatPaint(book, 1, *brush, {whole}, LineKind::Cells, &error);
        QVERIFY2(paint, qPrintable(error));
        applyFormatPaint(book, *paint);
        for (const auto at : {CellAddr{0, 0}, CellAddr{700000, 100}, CellAddr{0, 15000}, CellAddr{700000, 15000}})
            QCOMPARE(styleAt(book, 1, at), styleAt(book, 0, at));
        QCOMPARE(target.styleIds().size(), 1);
        QCOMPARE(target.rowStyleIds().size(), 1);
        QCOMPARE(target.columnStyleIds().size(), 1);
        QCOMPARE(target.columnWidth(15000), 210.0);
        QCOMPARE(book.cellValue(1, 700000, 15000), Value(123.0));
    }
};
QTEST_GUILESS_MAIN(FormatBrushTest)
#include "tst_calc_format_brush.moc"
