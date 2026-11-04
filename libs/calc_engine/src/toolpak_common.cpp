// SPDX-License-Identifier: GPL-3.0-or-later
// The Analysis ToolPak's shared parts (toolpak.h, M108, D-125): the tools'
// names, reading an input range as variables, the statistics the tools
// share, laying a table out, and writing it.

#include "toolpak_internal.h"

#include "functions/stats_math.h"
#include "workbook.h"

#include <algorithm>

namespace QindaOffice::Calc::ToolPak {

QString toolName(Tool tool)
{
    switch (tool) {
    case Tool::AnovaSingleFactor: return QStringLiteral("Anova: Single Factor");
    case Tool::AnovaTwoFactorWithReplication: return QStringLiteral("Anova: Two-Factor With Replication");
    case Tool::AnovaTwoFactorWithoutReplication: return QStringLiteral("Anova: Two-Factor Without Replication");
    case Tool::Correlation: return QStringLiteral("Correlation");
    case Tool::Covariance: return QStringLiteral("Covariance");
    case Tool::DescriptiveStatistics: return QStringLiteral("Descriptive Statistics");
    case Tool::ExponentialSmoothing: return QStringLiteral("Exponential Smoothing");
    case Tool::FTest: return QStringLiteral("F-Test Two-Sample for Variances");
    case Tool::FourierAnalysis: return QStringLiteral("Fourier Analysis");
    case Tool::Histogram: return QStringLiteral("Histogram");
    case Tool::MovingAverage: return QStringLiteral("Moving Average");
    case Tool::RandomNumberGeneration: return QStringLiteral("Random Number Generation");
    case Tool::RankAndPercentile: return QStringLiteral("Rank and Percentile");
    case Tool::Regression: return QStringLiteral("Regression");
    case Tool::Sampling: return QStringLiteral("Sampling");
    case Tool::TTestPaired: return QStringLiteral("t-Test: Paired Two Sample for Means");
    case Tool::TTestEqualVariances: return QStringLiteral("t-Test: Two-Sample Assuming Equal Variances");
    case Tool::TTestUnequalVariances: return QStringLiteral("t-Test: Two-Sample Assuming Unequal Variances");
    case Tool::ZTest: return QStringLiteral("z-Test: Two Sample for Means");
    }
    return {};
}

namespace Detail {

QString defaultName(bool byRows, int index)
{
    return (byRows ? QStringLiteral("Row %1") : QStringLiteral("Column %1")).arg(index + 1);
}

Block readSeries(const Workbook &book, qint32 sheet, const CellRange &range, bool byRows, bool labels)
{
    Block block;
    if (!range.isValid()) {
        block.error = QStringLiteral("Input range is not valid.");
        return block;
    }
    const qint32 lines = byRows ? range.bottomRight.row - range.topLeft.row + 1 : range.bottomRight.col - range.topLeft.col + 1;
    const qint32 length = byRows ? range.bottomRight.col - range.topLeft.col + 1 : range.bottomRight.row - range.topLeft.row + 1;
    for (qint32 line = 0; line < lines; ++line) {
        Series series;
        series.label = defaultName(byRows, line);
        for (qint32 k = 0; k < length; ++k) {
            const CellAddr at = byRows ? CellAddr{range.topLeft.row + line, range.topLeft.col + k}
                                       : CellAddr{range.topLeft.row + k, range.topLeft.col + line};
            const Value v = book.cellValue(sheet, at.row, at.col);
            if (k == 0 && labels) {
                if (!isBlank(v)) {
                    series.label = toText(v);
                }
                continue;
            }
            if (isBlank(v)) {
                continue;
            }
            if (!isNumber(v)) {
                block.error = QStringLiteral("Input range contains non-numeric data.");
                return block;
            }
            series.values.append(std::get<double>(v));
        }
        block.series.append(series);
    }
    return block;
}

Block readPaired(const Workbook &book, qint32 sheet, const CellRange &range, bool byRows, bool labels)
{
    Block block = readSeries(book, sheet, range, byRows, labels);
    if (!block.error.isEmpty()) {
        return block;
    }
    for (const Series &series : block.series) {
        if (series.values.size() != block.series.first().values.size()) {
            block.error = QStringLiteral("The input range cannot have blank cells between its values.");
            return block;
        }
    }
    return block;
}

double sum(const QVector<double> &x)
{
    double total = 0.0;
    for (const double v : x) {
        total += v;
    }
    return total;
}

double mean(const QVector<double> &x)
{
    return x.isEmpty() ? std::nan("") : sum(x) / double(x.size());
}

double sumSquares(const QVector<double> &x)
{
    const double m = mean(x);
    double total = 0.0;
    for (const double v : x) {
        total += (v - m) * (v - m);
    }
    return total;
}

double variance(const QVector<double> &x)
{
    return x.size() < 2 ? std::nan("") : sumSquares(x) / double(x.size() - 1);
}

double covariance(const QVector<double> &x, const QVector<double> &y, bool population)
{
    const qsizetype n = std::min(x.size(), y.size());
    if (n < (population ? 1 : 2)) {
        return std::nan("");
    }
    const double mx = mean(x);
    const double my = mean(y);
    double total = 0.0;
    for (qsizetype i = 0; i < n; ++i) {
        total += (x.at(i) - mx) * (y.at(i) - my);
    }
    return total / double(population ? n : n - 1);
}

double correlation(const QVector<double> &x, const QVector<double> &y)
{
    const double sx = std::sqrt(covariance(x, x, true));
    const double sy = std::sqrt(covariance(y, y, true));
    return covariance(x, y, true) / (sx * sy);
}

double median(QVector<double> x)
{
    if (x.isEmpty()) {
        return std::nan("");
    }
    std::sort(x.begin(), x.end());
    const qsizetype n = x.size();
    return n % 2 == 1 ? x.at(n / 2) : (x.at(n / 2 - 1) + x.at(n / 2)) / 2.0;
}

double studentRight(double t, double df)
{
    return StatsMath::studentTails(t, df).upper;
}

double studentCritical(double probabilityInTail, double df)
{
    return StatsMath::studentQuantileUpper(probabilityInTail, df).value_or(std::nan(""));
}

double fRight(double f, double df1, double df2)
{
    return StatsMath::fTails(f, df1, df2).upper;
}

double fLeft(double f, double df1, double df2)
{
    return StatsMath::fTails(f, df1, df2).lower;
}

double fCriticalRight(double alpha, double df1, double df2)
{
    return StatsMath::fQuantileUpper(alpha, df1, df2).value_or(std::nan(""));
}

double fCriticalLeft(double alpha, double df1, double df2)
{
    return StatsMath::fQuantile(alpha, df1, df2).value_or(std::nan(""));
}

double normalRight(double z)
{
    return StatsMath::normalTails(z).upper;
}

double normalCritical(double probabilityInTail)
{
    return -StatsMath::normalQuantile(probabilityInTail);
}

void append(QList<Row> *grid, const Row &row, int width)
{
    Row padded = row;
    while (padded.size() < width) {
        padded.append(blank());
    }
    grid->append(padded);
}

QList<Row> sideBySide(const QList<Row> &left, const QList<Row> &right, int gap)
{
    int leftWidth = 0;
    for (const Row &row : left) {
        leftWidth = std::max(leftWidth, int(row.size()));
    }
    QList<Row> out;
    const int rows = int(std::max(left.size(), right.size()));
    for (int r = 0; r < rows; ++r) {
        Row row = r < left.size() ? left.at(r) : Row();
        while (row.size() < leftWidth + gap) {
            row.append(blank());
        }
        if (r < right.size()) {
            row += right.at(r);
        }
        out.append(row);
    }
    return out;
}

} // namespace Detail

Output run(Tool tool, const Workbook &book, qint32 sheet, const Params &p)
{
    if (sheet < 0 || sheet >= book.sheetCount()) {
        Output out;
        out.error = QStringLiteral("There is no sheet to read.");
        return out;
    }
    switch (tool) {
    case Tool::AnovaSingleFactor:
    case Tool::AnovaTwoFactorWithReplication:
    case Tool::AnovaTwoFactorWithoutReplication:
        return Detail::runAnova(tool, book, sheet, p);
    case Tool::Correlation:
    case Tool::Covariance:
    case Tool::DescriptiveStatistics:
    case Tool::RankAndPercentile:
    case Tool::Histogram:
    case Tool::Sampling:
        return Detail::runSummary(tool, book, sheet, p);
    case Tool::ExponentialSmoothing:
    case Tool::MovingAverage:
    case Tool::FourierAnalysis:
        return Detail::runSeries(tool, book, sheet, p);
    case Tool::Regression:
        return Detail::runRegression(book, sheet, p);
    case Tool::FTest:
    case Tool::TTestPaired:
    case Tool::TTestEqualVariances:
    case Tool::TTestUnequalVariances:
    case Tool::ZTest:
        return Detail::runTests(tool, book, sheet, p);
    case Tool::RandomNumberGeneration:
        return Detail::runRandom(book, sheet, p);
    }
    return {};
}

CellRange writeToolOutput(Workbook &book, qint32 sheet, const CellAddr &at, const Output &output)
{
    qint32 width = 0;
    for (const QList<Value> &row : output.grid) {
        width = std::max(width, qint32(row.size()));
    }
    const CellRange range{at, {at.row + std::max<qint32>(0, qint32(output.grid.size()) - 1), at.col + std::max<qint32>(0, width - 1)}};
    if (output.grid.isEmpty()) {
        return range;
    }
    Sheet &target = book.sheetAt(sheet);
    book.beginBatch();
    for (qint32 r = 0; r < output.grid.size(); ++r) {
        for (qint32 c = 0; c < output.grid.at(r).size(); ++c) {
            const Value &v = output.grid.at(r).at(c);
            if (!isBlank(v)) {
                book.setCellValue(sheet, {at.row + r, at.col + c}, v);
            }
        }
    }
    book.endBatch();
    // The percentages and the like.
    for (auto it = output.formats.constBegin(); it != output.formats.constEnd(); ++it) {
        const CellAddr cell{at.row + it.key().first, at.col + it.key().second};
        const CellStyle *base = book.style(target.styleIdAt(cell));
        CellStyle style = base != nullptr ? *base : CellStyle{};
        style.numberFormat = it.value();
        target.setStyleIdAt(cell, book.addStyle(style));
    }
    return range;
}

} // namespace QindaOffice::Calc::ToolPak
