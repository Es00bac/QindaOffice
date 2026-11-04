// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_test_support.h"
#include "qindacalc/src/calc_accessibility_scan.h"
#include "qindacalc/src/calc_recovery.h"
#include "user_functions.h"
#include "table_styles.h"
namespace Calc = QindaOffice::Calc;
namespace App = QindaOffice::Apps::QindaCalc;
namespace {
QFont font() { QFont value; value.setPointSizeF(10); return value; }
bool has(const App::AccessibilityScan &scan, App::AccessibilityRule rule, int row = -1)
{
    return std::any_of(scan.issues.cbegin(), scan.issues.cend(), [&](const auto &item) { return item.rule == rule && (row < 0 || item.range.topLeft.row == row); });
}
void style(Calc::Workbook &book, int row, const Calc::CellStyle &value, int col = 0) { book.sheetAt(0).setStyleIdAt({row, col}, book.addStyle(value)); }
class CountingFunctions : public Calc::UserFunctionProvider {
public:
    mutable int queries = 0;
    int calls = 0;
    bool hasFunction(const QString &) const override { ++queries; return true; }
    bool isVolatile(const QString &) const override { return false; }
    Calc::Arg call(const QString &, const QVector<Calc::Arg> &, const Calc::EvalContext &) override { ++calls; return Calc::Value(true); }
};
}
class CalcAccessibilityScanTest : public QObject {
    Q_OBJECT
private slots:
    void findingsCoverWorkbookRulesWithoutMutatingTheDocument()
    {
        Calc::Workbook book;
        book.addSheet(QStringLiteral("Sheet1"));
        book.setCellInput(0, {2, 0}, QStringLiteral("North"));
        book.setCellInput(0, {2, 1}, QStringLiteral("10"));
        book.setCellInput(0, {0, 4}, QStringLiteral("Merged heading"));
        book.sheetAt(0).addMerge({{0, 4}, {0, 5}});
        Calc::TableSpec table;
        table.name = QStringLiteral("Data");
        table.range = {{2, 0}, {3, 1}};
        table.headerRow = false;
        book.sheetAt(0).setTables({table});
        book.setCellInput(0, {4, 0}, QStringLiteral("-10"));
        Calc::CellStyle number;
        number.numberFormat = QStringLiteral("0;[Red]0");
        style(book, 4, number);
        book.setCellInput(0, {4, 1}, QStringLiteral("Faint"));
        Calc::CellStyle faint;
        faint.fg = Calc::Rgb{190, 190, 190};
        style(book, 4, faint, 1);
        Calc::ImageSpec image;
        image.bytes = QSharedPointer<const QByteArray>::create(QByteArrayLiteral("encoded image"));
        book.images.append(image);
        Calc::ChartSpec chart;
        chart.info.description = QStringLiteral("Picture 1.png");
        book.charts.append(chart);
        book.addSheet(QStringLiteral("Unused"));
        const auto before = App::snapshotToJson(App::takeSnapshot(book, 0));
        const auto scan = App::scanAccessibility(book, font());
        for (const auto rule : {App::AccessibilityRule::SheetName, App::AccessibilityRule::BlankSheet,
             App::AccessibilityRule::MissingAlt, App::AccessibilityRule::SuspiciousAlt, App::AccessibilityRule::TableHeaders,
             App::AccessibilityRule::MergedCells, App::AccessibilityRule::NegativeColor, App::AccessibilityRule::TextContrast}) QVERIFY(has(scan, rule));
        QCOMPARE(scan.errors, 4);
        QCOMPARE(scan.objects.size(), 2);
        QVERIFY(scan.coverage.isEmpty());
        QCOMPARE(App::snapshotToJson(App::takeSnapshot(book, 0)), before);
        book.images.first().info.decorative = true;
        QVERIFY(!has(App::scanAccessibility(book, font()), App::AccessibilityRule::MissingAlt));
    }
    void contrastUsesUnroundedThresholdsRichRunsAndConditionalColors()
    {
        Calc::Workbook book;
        book.addSheet(QStringLiteral("Contrast"));
        for (int row = 0; row < 12; ++row) book.setCellInput(0, {row, 0}, QStringLiteral("Text"));
        for (int row = 0; row < 6; ++row) {
            Calc::CellStyle value;
            value.fg = row == 0 ? Calc::Rgb{118, 118, 118} : row == 1 ? Calc::Rgb{119, 119, 119} : Calc::Rgb{148, 148, 148};
            value.fontSize = row == 2 ? 18 : row == 4 ? 14 : row == 5 ? 13 : 10;
            value.bold = row >= 4;
            style(book, row, value);
        }
        for (int row : {6, 7}) {
            auto rich = std::make_shared<Calc::RichText>();
            Calc::RunFont run;
            run.color = Calc::Rgb{148, 148, 148};
            run.size = row == 6 ? 10 : 18;
            rich->runs = {{QStringLiteral("Text"), run}};
            QVERIFY(book.setRichText(0, {row, 0}, rich));
        }
        book.setCellInput(0, {8, 0}, QStringLiteral("1"));
        book.setCellInput(0, {9, 0}, QStringLiteral("1"));
        Calc::CondFormatRule low;
        low.range = {{8, 0}, {9, 0}};
        low.op = Calc::CondFormatRule::Op::GreaterThan;
        low.first = 0;
        low.format.foreground = low.format.background = Calc::Rgb{255, 255, 255};
        Calc::CondFormatRule good;
        good.range = {{9, 0}, {9, 0}};
        good.op = Calc::CondFormatRule::Op::Expression;
        good.formula = QStringLiteral("TRUE");
        good.format.foreground = Calc::Rgb{0, 0, 0};
        good.format.background = Calc::Rgb{255, 255, 255};
        good.stopIfTrue = true;
        QVERIFY(Calc::prepareCondRule(good));
        book.sheetAt(0).setCondFormats({good, low});
        Calc::CellStyle gradient;
        gradient.fg = Calc::Rgb{117, 117, 117};
        gradient.gradient = Calc::GradientFill{};
        gradient.gradient->stops = {{0, Calc::Rgb{0, 0, 0}}, {1, Calc::Rgb{255, 255, 255}}};
        style(book, 10, gradient);
        Calc::CellStyle patterned;
        patterned.fg = Calc::Rgb{255, 255, 255};
        patterned.pattern = Calc::FillPattern::Gray125;
        style(book, 11, patterned);
        const auto scan = App::scanAccessibility(book, font());
        for (int row : {0, 2, 4, 7, 9}) QVERIFY2(!has(scan, App::AccessibilityRule::TextContrast, row), qPrintable(QString::number(row)));
        for (int row : {1, 3, 5, 6, 8, 10, 11}) QVERIFY2(has(scan, App::AccessibilityRule::TextContrast, row), qPrintable(QString::number(row)));
    }
    void tableStylesAndNegativeNumberFormatsAreInspected()
    {
        Calc::Workbook book;
        book.addSheet(QStringLiteral("Formats"));
        const QStringList codes{QStringLiteral("0.00;[Red]0.00"), QStringLiteral("0.00;[Red]-0.00"),
            QStringLiteral("0.00;[Red](0.00)"), QStringLiteral("[Red]0.00"), QStringLiteral("0.00;\"loss \"0.00"),
            QStringLiteral("[Blue]0.00;[Red]0.00")};
        for (int row = 0; row < codes.size(); ++row) {
            book.setCellInput(0, {row, 0}, QStringLiteral("-10"));
            Calc::CellStyle value;
            value.numberFormat = codes.at(row);
            style(book, row, value);
        }
        Calc::TableStyleDef tableStyle;
        tableStyle.name = QStringLiteral("LowContrast");
        Calc::ElementFormat element;
        element.fontColor = element.fill = Calc::StyleColor(Calc::Rgb{255, 255, 255});
        tableStyle.setElement(Calc::TableElement::WholeTable, element);
        book.formats.tableStyles.custom.append(tableStyle);
        Calc::TableSpec table;
        table.name = QStringLiteral("Example");
        table.range = {{0, 2}, {1, 2}};
        table.styleName = tableStyle.name;
        book.sheetAt(0).setTables({table});
        book.setCellInput(0, {0, 2}, QStringLiteral("Heading"));
        book.setCellInput(0, {1, 2}, QStringLiteral("Value"));
        const auto scan = App::scanAccessibility(book, font());
        QVERIFY(has(scan, App::AccessibilityRule::NegativeColor, 0));
        QVERIFY(has(scan, App::AccessibilityRule::NegativeColor, 5));
        for (int row : {1, 2, 3, 4}) QVERIFY(!has(scan, App::AccessibilityRule::NegativeColor, row));
        QVERIFY(std::any_of(scan.issues.cbegin(), scan.issues.cend(), [](const auto &issue) {
            return issue.rule == App::AccessibilityRule::TextContrast && issue.range.topLeft == Calc::CellAddr{1, 2};
        }));
    }
    void conditionalFormatInspectionNeverCallsMacroProviders()
    {
        Calc::Workbook book;
        book.addSheet(QStringLiteral("Audit"));
        book.setCellInput(0, {0, 0}, QStringLiteral("1"));
        auto provider = std::make_shared<CountingFunctions>();
        book.setUserFunctions(provider);
        Calc::CondFormatRule rule;
        rule.range = {{0, 0}, {0, 0}};
        rule.op = Calc::CondFormatRule::Op::Expression;
        rule.formula = QStringLiteral("AuditMacro()");
        rule.format.background = Calc::Rgb{255, 255, 255};
        QVERIFY(Calc::prepareCondRule(rule));
        book.sheetAt(0).setCondFormats({rule});
        const auto scan = App::scanAccessibility(book, font());
        QCOMPARE(provider->queries, 0);
        QCOMPARE(provider->calls, 0);
        QCOMPARE(book.cellValue(0, 0, 0), Calc::Value(1.0));
        QVERIFY(!scan.coverage.isEmpty());
    }
    void findingLimitDoesNotUnderstateCounts()
    {
        Calc::Workbook book;
        book.addSheet(QStringLiteral("Sheet1"));
        Calc::CellStyle value;
        value.fg = Calc::Rgb{255, 255, 255};
        for (int row = 0; row < 20; ++row) { book.setCellInput(0, {row, 0}, QStringLiteral("Text")); style(book, row, value); }
        const auto scan = App::scanAccessibility(book, font(), 3);
        QCOMPARE(scan.issues.size(), 3);
        QCOMPARE(scan.warnings, 21);
        QCOMPARE(scan.checkedCells, 20);
        QVERIFY(scan.truncated);
        const auto again = App::scanAccessibility(book, font(), 3);
        for (int i = 0; i < 3; ++i) QCOMPARE(again.issues.at(i).id, scan.issues.at(i).id);
        const auto full = App::scanAccessibility(book, font(), 30);
        const auto next = App::scanAccessibility(book, font(), 3, 3);
        QCOMPARE(next.warnings, 21);
        for (int i = 0; i < 3; ++i) QCOMPARE(next.issues.at(i).id, full.issues.at(i + 3).id);
    }
};
CALC_TEST_MAIN(CalcAccessibilityScanTest)
#include "tst_calc_accessibility_scan.moc"
