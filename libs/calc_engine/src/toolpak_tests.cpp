// SPDX-License-Identifier: GPL-3.0-or-later
// The Analysis ToolPak's two-sample tests (toolpak.h, M108, D-125):
// F-Test Two-Sample for Variances, the three t-Tests and the z-Test, in
// Excel's layout.

#include "toolpak_internal.h"

#include "workbook.h"

namespace QindaOffice::Calc::ToolPak::Detail {

namespace {

Output refuse(const QString &message)
{
    Output out;
    out.error = message;
    return out;
}

// One variable of a two-sample tool: a single column (or row) of the range.
Block variable(const Workbook &book, qint32 sheet, const CellRange &range, bool labels, int number, QString *error)
{
    Block block;
    if (!range.isValid()) {
        *error = QStringLiteral("Choose a range for Variable %1.").arg(number);
        return block;
    }
    const bool column = range.topLeft.col == range.bottomRight.col;
    const bool row = range.topLeft.row == range.bottomRight.row;
    if (!column && !row) {
        *error = QStringLiteral("Variable %1 must be a single column or row.").arg(number);
        return block;
    }
    block = readSeries(book, sheet, range, row && !column, labels);
    if (!block.error.isEmpty()) {
        *error = block.error;
        return block;
    }
    if (!labels) {
        block.series.first().label = QStringLiteral("Variable %1").arg(number);
    }
    return block;
}

Row headerRow(const QString &a, const QString &b)
{
    return {blank(), text(a), text(b)};
}

} // namespace

Output runTests(Tool tool, const Workbook &book, qint32 sheet, const Params &p)
{
    QString error;
    const Block first = variable(book, sheet, p.input, p.labels, 1, &error);
    if (!error.isEmpty()) {
        return refuse(error);
    }
    const Block second = variable(book, sheet, p.input2, p.labels, 2, &error);
    if (!error.isEmpty()) {
        return refuse(error);
    }
    const Series &a = first.series.first();
    const Series &b = second.series.first();
    const double n1 = double(a.values.size());
    const double n2 = double(b.values.size());
    if (n1 < 2 || n2 < 2) {
        return refuse(QStringLiteral("Each variable needs at least two observations."));
    }
    const double m1 = mean(a.values);
    const double m2 = mean(b.values);
    const double v1 = variance(a.values);
    const double v2 = variance(b.values);
    const double alpha = p.alpha;
    Output out;
    append(&out.grid, {text(toolName(tool))});
    append(&out.grid, {});
    append(&out.grid, headerRow(a.label, b.label));

    if (tool == Tool::FTest) {
        if (v2 == 0.0) {
            return refuse(QStringLiteral("The variance of Variable 2 is zero."));
        }
        const double f = v1 / v2;
        const double df1 = n1 - 1.0;
        const double df2 = n2 - 1.0;
        append(&out.grid, {text(QStringLiteral("Mean")), num(m1), num(m2)});
        append(&out.grid, {text(QStringLiteral("Variance")), num(v1), num(v2)});
        append(&out.grid, {text(QStringLiteral("Observations")), num(n1), num(n2)});
        append(&out.grid, {text(QStringLiteral("df")), num(df1), num(df2)});
        append(&out.grid, {text(QStringLiteral("F")), num(f)});
        // The tail the statistic is in: right of F above 1, left of it below.
        append(&out.grid, {text(QStringLiteral("P(F<=f) one-tail")), num(f >= 1.0 ? fRight(f, df1, df2) : fLeft(f, df1, df2))});
        append(&out.grid, {text(QStringLiteral("F Critical one-tail")),
                           num(f >= 1.0 ? fCriticalRight(alpha, df1, df2) : fCriticalLeft(alpha, df1, df2))});
        return out;
    }

    if (tool == Tool::ZTest) {
        if (!(p.variance1 > 0.0) || !(p.variance2 > 0.0)) {
            return refuse(QStringLiteral("The known variances must be positive."));
        }
        const double z = (m1 - m2 - p.hypothesizedDifference) / std::sqrt(p.variance1 / n1 + p.variance2 / n2);
        const double one = normalRight(std::abs(z));
        append(&out.grid, {text(QStringLiteral("Mean")), num(m1), num(m2)});
        append(&out.grid, {text(QStringLiteral("Known Variance")), num(p.variance1), num(p.variance2)});
        append(&out.grid, {text(QStringLiteral("Observations")), num(n1), num(n2)});
        append(&out.grid, {text(QStringLiteral("Hypothesized Mean Difference")), num(p.hypothesizedDifference)});
        append(&out.grid, {text(QStringLiteral("z")), num(z)});
        append(&out.grid, {text(QStringLiteral("P(Z<=z) one-tail")), num(one)});
        append(&out.grid, {text(QStringLiteral("z Critical one-tail")), num(normalCritical(alpha))});
        append(&out.grid, {text(QStringLiteral("P(Z<=z) two-tail")), num(2.0 * one)});
        append(&out.grid, {text(QStringLiteral("z Critical two-tail")), num(normalCritical(alpha / 2.0))});
        return out;
    }

    // The three t-Tests share their table's tail.
    double t = 0.0;
    double df = 0.0;
    double displayedDf = 0.0;
    append(&out.grid, {text(QStringLiteral("Mean")), num(m1), num(m2)});
    append(&out.grid, {text(QStringLiteral("Variance")), num(v1), num(v2)});
    append(&out.grid, {text(QStringLiteral("Observations")), num(n1), num(n2)});
    if (tool == Tool::TTestPaired) {
        if (a.values.size() != b.values.size()) {
            return refuse(QStringLiteral("The two variables must have the same number of observations."));
        }
        QVector<double> diff;
        for (qsizetype i = 0; i < a.values.size(); ++i) {
            diff.append(a.values.at(i) - b.values.at(i));
        }
        const double sd = std::sqrt(variance(diff));
        t = (mean(diff) - p.hypothesizedDifference) / (sd / std::sqrt(n1));
        df = n1 - 1.0;
        displayedDf = df;
        append(&out.grid, {text(QStringLiteral("Pearson Correlation")), num(correlation(a.values, b.values))});
    } else if (tool == Tool::TTestEqualVariances) {
        const double pooled = ((n1 - 1.0) * v1 + (n2 - 1.0) * v2) / (n1 + n2 - 2.0);
        t = (m1 - m2 - p.hypothesizedDifference) / std::sqrt(pooled * (1.0 / n1 + 1.0 / n2));
        df = n1 + n2 - 2.0;
        displayedDf = df;
        append(&out.grid, {text(QStringLiteral("Pooled Variance")), num(pooled)});
    } else {
        const double s1 = v1 / n1;
        const double s2 = v2 / n2;
        t = (m1 - m2 - p.hypothesizedDifference) / std::sqrt(s1 + s2);
        df = (s1 + s2) * (s1 + s2) / (s1 * s1 / (n1 - 1.0) + s2 * s2 / (n2 - 1.0));
        displayedDf = std::round(df);
    }
    if (std::isnan(t) || std::isinf(t)) {
        return refuse(QStringLiteral("The variables have no variance to test."));
    }
    const double one = studentRight(std::abs(t), df);
    append(&out.grid, {text(QStringLiteral("Hypothesized Mean Difference")), num(p.hypothesizedDifference)});
    append(&out.grid, {text(QStringLiteral("df")), num(displayedDf)});
    append(&out.grid, {text(QStringLiteral("t Stat")), num(t)});
    append(&out.grid, {text(QStringLiteral("P(T<=t) one-tail")), num(one)});
    append(&out.grid, {text(QStringLiteral("t Critical one-tail")), num(studentCritical(alpha, displayedDf))});
    append(&out.grid, {text(QStringLiteral("P(T<=t) two-tail")), num(2.0 * one)});
    append(&out.grid, {text(QStringLiteral("t Critical two-tail")), num(studentCritical(alpha / 2.0, displayedDf))});
    return out;
}

} // namespace QindaOffice::Calc::ToolPak::Detail
