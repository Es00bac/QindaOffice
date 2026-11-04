// SPDX-License-Identifier: GPL-3.0-or-later
// The Analysis ToolPak's three Anova tools (toolpak.h, M108, D-125): Single
// Factor, Two-Factor With Replication and Two-Factor Without Replication,
// laid out as Excel writes them (SUMMARY, then the ANOVA table with SS, df,
// MS, F, P-value and F crit).

#include "toolpak_internal.h"

#include "workbook.h"

namespace QindaOffice::Calc::ToolPak::Detail {

namespace {

using Grid = QList<Row>;

Output refuse(const QString &message)
{
    Output out;
    out.error = message;
    return out;
}

// The ANOVA table's header row.
Row anovaHeader()
{
    return {text(QStringLiteral("Source of Variation")), text(QStringLiteral("SS")), text(QStringLiteral("df")),
            text(QStringLiteral("MS")), text(QStringLiteral("F")), text(QStringLiteral("P-value")), text(QStringLiteral("F crit"))};
}

// A source with its F test: SS, df, MS, F, P-value and F crit against the error term.
Row effectRow(const QString &name, double ss, double df, double errorMs, double errorDf, double alpha)
{
    const double ms = ss / df;
    const double f = ms / errorMs;
    return {text(name), num(ss), num(df), num(ms), num(f), num(fRight(f, df, errorDf)), num(fCriticalRight(alpha, df, errorDf))};
}

Output singleFactor(const Workbook &book, qint32 sheet, const Params &p)
{
    const Block data = readSeries(book, sheet, p.input, p.byRows, p.labels);
    if (!data.error.isEmpty()) {
        return refuse(data.error);
    }
    if (data.series.size() < 2) {
        return refuse(QStringLiteral("Anova: Single Factor needs at least two groups."));
    }
    QVector<double> all;
    for (const Series &s : data.series) {
        if (s.values.isEmpty()) {
            return refuse(QStringLiteral("A group of the input range holds no numbers."));
        }
        all += s.values;
    }
    const double grand = mean(all);
    const double k = double(data.series.size());
    const double n = double(all.size());
    double ssb = 0.0;
    double ssw = 0.0;
    Output out;
    append(&out.grid, {text(toolName(Tool::AnovaSingleFactor))});
    append(&out.grid, {});
    append(&out.grid, {text(QStringLiteral("SUMMARY"))});
    append(&out.grid, {text(QStringLiteral("Groups")), text(QStringLiteral("Count")), text(QStringLiteral("Sum")),
                       text(QStringLiteral("Average")), text(QStringLiteral("Variance"))});
    for (const Series &s : data.series) {
        const double m = mean(s.values);
        ssb += double(s.values.size()) * (m - grand) * (m - grand);
        ssw += sumSquares(s.values);
        append(&out.grid, {text(s.label), num(double(s.values.size())), num(sum(s.values)), num(m),
                           s.values.size() > 1 ? num(variance(s.values)) : divZero()});
    }
    const double dfb = k - 1.0;
    const double dfw = n - k;
    if (dfw < 1.0) {
        return refuse(QStringLiteral("Anova: Single Factor needs more observations than groups."));
    }
    const double msw = ssw / dfw;
    append(&out.grid, {});
    append(&out.grid, {text(QStringLiteral("ANOVA"))});
    append(&out.grid, anovaHeader());
    append(&out.grid, effectRow(QStringLiteral("Between Groups"), ssb, dfb, msw, dfw, p.alpha));
    append(&out.grid, {text(QStringLiteral("Within Groups")), num(ssw), num(dfw), num(msw)});
    append(&out.grid, {});
    append(&out.grid, {text(QStringLiteral("Total")), num(ssb + ssw), num(n - 1.0)});
    return out;
}

// The numeric block of a two-factor input: rows × columns of data, the labels
// of its rows and columns.
struct Matrix {
    QVector<QVector<double>> cell;
    QStringList rowLabels;
    QStringList columnLabels;
    QString error;
};

Matrix readMatrix(const Workbook &book, qint32 sheet, const CellRange &range, bool labels)
{
    Matrix m;
    if (!range.isValid()) {
        m.error = QStringLiteral("Input range is not valid.");
        return m;
    }
    const qint32 firstRow = range.topLeft.row + (labels ? 1 : 0);
    const qint32 firstCol = range.topLeft.col + (labels ? 1 : 0);
    for (qint32 c = firstCol; c <= range.bottomRight.col; ++c) {
        const Value v = labels ? book.cellValue(sheet, range.topLeft.row, c) : Value();
        m.columnLabels.append(isBlank(v) ? defaultName(false, c - firstCol) : toText(v));
    }
    for (qint32 r = firstRow; r <= range.bottomRight.row; ++r) {
        const Value v = labels ? book.cellValue(sheet, r, range.topLeft.col) : Value();
        m.rowLabels.append(isBlank(v) ? defaultName(true, r - firstRow) : toText(v));
        QVector<double> line;
        for (qint32 c = firstCol; c <= range.bottomRight.col; ++c) {
            const Value cell = book.cellValue(sheet, r, c);
            if (!isNumber(cell)) {
                m.error = isBlank(cell) ? QStringLiteral("The input range cannot have blank cells.")
                                        : QStringLiteral("Input range contains non-numeric data.");
                return m;
            }
            line.append(std::get<double>(cell));
        }
        m.cell.append(line);
    }
    return m;
}

Output twoFactorWithout(const Workbook &book, qint32 sheet, const Params &p)
{
    const Matrix m = readMatrix(book, sheet, p.input, p.labels);
    if (!m.error.isEmpty()) {
        return refuse(m.error);
    }
    const int r = int(m.cell.size());
    const int c = m.cell.isEmpty() ? 0 : int(m.cell.first().size());
    if (r < 2 || c < 2) {
        return refuse(QStringLiteral("Anova: Two-Factor Without Replication needs at least two rows and two columns of data."));
    }
    QVector<double> all;
    for (const QVector<double> &line : m.cell) {
        all += line;
    }
    const double grand = mean(all);
    QVector<double> rowMeans;
    QVector<double> colMeans;
    for (int i = 0; i < r; ++i) {
        rowMeans.append(mean(m.cell.at(i)));
    }
    for (int j = 0; j < c; ++j) {
        QVector<double> col;
        for (int i = 0; i < r; ++i) {
            col.append(m.cell.at(i).at(j));
        }
        colMeans.append(mean(col));
    }
    double ssr = 0.0;
    double ssc = 0.0;
    for (const double x : rowMeans) {
        ssr += (x - grand) * (x - grand);
    }
    for (const double x : colMeans) {
        ssc += (x - grand) * (x - grand);
    }
    ssr *= c;
    ssc *= r;
    const double sst = sumSquares(all);
    const double sse = sst - ssr - ssc;
    const double dfe = double(r - 1) * double(c - 1);
    const double mse = sse / dfe;
    Output out;
    append(&out.grid, {text(toolName(Tool::AnovaTwoFactorWithoutReplication))});
    append(&out.grid, {});
    append(&out.grid, {text(QStringLiteral("SUMMARY")), text(QStringLiteral("Count")), text(QStringLiteral("Sum")),
                       text(QStringLiteral("Average")), text(QStringLiteral("Variance"))});
    for (int i = 0; i < r; ++i) {
        append(&out.grid, {text(m.rowLabels.at(i)), num(c), num(sum(m.cell.at(i))), num(rowMeans.at(i)), num(variance(m.cell.at(i)))});
    }
    append(&out.grid, {});
    for (int j = 0; j < c; ++j) {
        QVector<double> col;
        for (int i = 0; i < r; ++i) {
            col.append(m.cell.at(i).at(j));
        }
        append(&out.grid, {text(m.columnLabels.at(j)), num(r), num(sum(col)), num(colMeans.at(j)), num(variance(col))});
    }
    append(&out.grid, {});
    append(&out.grid, {});
    append(&out.grid, {text(QStringLiteral("ANOVA"))});
    append(&out.grid, anovaHeader());
    append(&out.grid, effectRow(QStringLiteral("Rows"), ssr, r - 1, mse, dfe, p.alpha));
    append(&out.grid, effectRow(QStringLiteral("Columns"), ssc, c - 1, mse, dfe, p.alpha));
    append(&out.grid, {text(QStringLiteral("Error")), num(sse), num(dfe), num(mse)});
    append(&out.grid, {});
    append(&out.grid, {text(QStringLiteral("Total")), num(sst), num(double(r) * c - 1.0)});
    return out;
}

Output twoFactorWith(const Workbook &book, qint32 sheet, const Params &p)
{
    // The labels are part of the input: column names above, sample names at the
    // left of each sample's first row.
    const Matrix m = readMatrix(book, sheet, p.input, true);
    if (!m.error.isEmpty()) {
        return refuse(m.error);
    }
    const int per = p.rowsPerSample;
    const int rows = int(m.cell.size());
    const int c = m.cell.isEmpty() ? 0 : int(m.cell.first().size());
    if (per < 2) {
        return refuse(QStringLiteral("Rows per sample must be 2 or more."));
    }
    if (rows == 0 || rows % per != 0) {
        return refuse(QStringLiteral("The number of rows in the input range must be a multiple of the rows per sample."));
    }
    const int s = rows / per;
    if (s < 2 || c < 2) {
        return refuse(QStringLiteral("Anova: Two-Factor With Replication needs at least two samples and two columns."));
    }
    // Sample names: the label at the first row of each sample.
    QStringList sampleNames;
    for (int i = 0; i < s; ++i) {
        const Value v = book.cellValue(sheet, p.input.topLeft.row + 1 + i * per, p.input.topLeft.col);
        sampleNames.append(isBlank(v) ? QStringLiteral("Sample %1").arg(i + 1) : toText(v));
    }
    QVector<double> all;
    QVector<QVector<QVector<double>>> cells(s, QVector<QVector<double>>(c));
    QVector<QVector<double>> sampleAll(s);
    QVector<QVector<double>> columnAll(c);
    for (int i = 0; i < s; ++i) {
        for (int k = 0; k < per; ++k) {
            for (int j = 0; j < c; ++j) {
                const double x = m.cell.at(i * per + k).at(j);
                cells[i][j].append(x);
                sampleAll[i].append(x);
                columnAll[j].append(x);
                all.append(x);
            }
        }
    }
    const double grand = mean(all);
    double ssa = 0.0;
    double ssb = 0.0;
    double ssab = 0.0;
    double sse = 0.0;
    for (int i = 0; i < s; ++i) {
        ssa += double(per) * c * (mean(sampleAll.at(i)) - grand) * (mean(sampleAll.at(i)) - grand);
    }
    for (int j = 0; j < c; ++j) {
        ssb += double(per) * s * (mean(columnAll.at(j)) - grand) * (mean(columnAll.at(j)) - grand);
    }
    for (int i = 0; i < s; ++i) {
        for (int j = 0; j < c; ++j) {
            const double inter = mean(cells.at(i).at(j)) - mean(sampleAll.at(i)) - mean(columnAll.at(j)) + grand;
            ssab += double(per) * inter * inter;
            sse += sumSquares(cells.at(i).at(j));
        }
    }
    const double sst = sumSquares(all);
    const double dfe = double(s) * c * (per - 1);
    const double mse = sse / dfe;
    Output out;
    append(&out.grid, {text(toolName(Tool::AnovaTwoFactorWithReplication))});
    append(&out.grid, {});
    Row header{text(QStringLiteral("SUMMARY"))};
    for (const QString &name : m.columnLabels) {
        header.append(text(name));
    }
    header.append(text(QStringLiteral("Total")));
    append(&out.grid, header);
    const auto block = [&](const QString &name, const QVector<QVector<double>> &columns, const QVector<double> &total, bool withTotal) {
        append(&out.grid, {text(name)});
        const QStringList kinds{QStringLiteral("Count"), QStringLiteral("Sum"), QStringLiteral("Average"), QStringLiteral("Variance")};
        for (int k = 0; k < 4; ++k) {
            Row row{text(kinds.at(k))};
            const auto stat = [k](const QVector<double> &x) {
                return k == 0 ? num(double(x.size())) : k == 1 ? num(sum(x)) : k == 2 ? num(mean(x)) : num(variance(x));
            };
            for (const QVector<double> &column : columns) {
                row.append(stat(column));
            }
            if (withTotal) {
                row.append(stat(total));
            }
            append(&out.grid, row);
        }
    };
    for (int i = 0; i < s; ++i) {
        QVector<QVector<double>> columns;
        for (int j = 0; j < c; ++j) {
            columns.append(cells.at(i).at(j));
        }
        block(sampleNames.at(i), columns, sampleAll.at(i), true);
        append(&out.grid, {});
    }
    block(QStringLiteral("Total"), columnAll, {}, false);
    append(&out.grid, {});
    append(&out.grid, {text(QStringLiteral("ANOVA"))});
    append(&out.grid, anovaHeader());
    append(&out.grid, effectRow(QStringLiteral("Sample"), ssa, s - 1, mse, dfe, p.alpha));
    append(&out.grid, effectRow(QStringLiteral("Columns"), ssb, c - 1, mse, dfe, p.alpha));
    append(&out.grid, effectRow(QStringLiteral("Interaction"), ssab, double(s - 1) * (c - 1), mse, dfe, p.alpha));
    append(&out.grid, {text(QStringLiteral("Within")), num(sse), num(dfe), num(mse)});
    append(&out.grid, {});
    append(&out.grid, {text(QStringLiteral("Total")), num(sst), num(double(all.size()) - 1.0)});
    return out;
}

} // namespace

Output runAnova(Tool tool, const Workbook &book, qint32 sheet, const Params &p)
{
    switch (tool) {
    case Tool::AnovaSingleFactor: return singleFactor(book, sheet, p);
    case Tool::AnovaTwoFactorWithReplication: return twoFactorWith(book, sheet, p);
    default: return twoFactorWithout(book, sheet, p);
    }
}

} // namespace QindaOffice::Calc::ToolPak::Detail
