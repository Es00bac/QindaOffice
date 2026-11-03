// SPDX-License-Identifier: GPL-3.0-or-later
// PIVOTBY (M102, D-118): a cross-tabulation of values by row fields and
// column fields, laid out on the grouping engine (groupby_axis.h).
//
// PIVOTBY(row_fields, col_fields, values, function, [field_headers],
//         [row_total_depth], [row_sort_order], [col_total_depth],
//         [col_sort_order], [filter_array], [relative_to])
//  * Each axis is grouped, ordered and totalled like GROUPBY's: a total
//    column ("Total") beside the groups, a total row below, subtotals for
//    row_total_depth / col_total_depth 2 and up, the totals first for a
//    negative depth. A sort key beyond the fields orders the groups by
//    their total across the other axis.
//  * The column labels are rows above the data, one per column field (an
//    outer label on its group's first column only), then a row naming the
//    value when there are several (value column x function). field_headers
//    shows the row fields' names in the last of those rows, over the row
//    labels; the column fields' names are not written.
//  * A cell with no rows is an empty text; otherwise the function's result
//    over the rows of that row group and column group.
//  * relative_to, for PERCENTOF: 0 the column's total (the default), 1 the
//    row's, 2 the grand total, 3 the total of the parent column group, 4 the
//    parent row group's.

#include "groupby_common.h"

#include "../eval_array.h"

#include <algorithm>

namespace QindaOffice::Calc::Grouping {

namespace {

// The rows in both sorted lists.
QVector<int> intersect(const QVector<int> &a, const QVector<int> &b)
{
    QVector<int> out;
    std::set_intersection(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(out));
    return out;
}

// Every kept row whose first keys equal `prefix`.
QVector<int> rowsWithPrefix(const QVector<QVector<Value>> &keys, const QVector<Value> &prefix)
{
    QVector<int> out;
    for (int row = 0; row < keys.size(); ++row) {
        bool same = true;
        for (qsizetype f = 0; f < prefix.size() && same; ++f) {
            same = groupKey(keys.at(row).at(f)) == groupKey(prefix.at(f));
        }
        if (same) {
            out.append(row);
        }
    }
    return out;
}

QVector<int> allRows(qsizetype count)
{
    QVector<int> rows(count);
    for (int i = 0; i < count; ++i) {
        rows[i] = i;
    }
    return rows;
}

// A label cell of an axis entry at field `index`.
Value labelAt(const Entry &entry, int index)
{
    switch (entry.kind) {
    case Entry::Kind::Total: return index == 0 ? Value(QStringLiteral("Total")) : Value(QString());
    case Entry::Kind::Subtotal:
        return index == entry.level - 1 ? Value(toText(entry.key.last()) + QStringLiteral(" Total")) : Value(QString());
    case Entry::Kind::Leaf: break;
    }
    return entry.showLabel.at(index) ? labelOf(entry.key.at(index)) : Value(QString());
}

} // namespace

Arg pivotBy(EvalContext &ctx, const QVector<Arg> &args)
{
    ArrayValue rowFields;
    ArrayValue colFields;
    ArrayValue values;
    for (const auto &[arg, grid] : {std::pair<const Arg &, ArrayValue *>{args.at(0), &rowFields}, {args.at(1), &colFields},
                                    {args.at(2), &values}}) {
        if (const Value failed = arrayFromArg(ctx, arg, grid); isErr(failed)) {
            return failed;
        }
        if (grid->cells.size() == 1 && isErr(grid->cells.first())) {
            return grid->cells.first(); // an error given as an argument is the result
        }
    }
    if (rowFields.rows != values.rows || colFields.rows != values.rows || values.rows < 1) {
        return Value(Err::Value);
    }
    QVector<LambdaValue> functions;
    if (const auto err = readFunctions(args.at(3), &functions)) {
        return *err;
    }
    HeaderMode headers;
    if (const auto err = readHeaderMode(ctx, argAt(args, 4), detectHeaders(values), &headers)) {
        return *err;
    }
    const int headerRows = headers.hasRow ? 1 : 0;
    const int dataRows = values.rows - headerRows;
    Value error;
    const std::optional<int> rowDepth = readInteger(argAt(args, 5), 1, &error);
    const std::optional<int> colDepth = rowDepth ? readInteger(argAt(args, 7), 1, &error) : std::nullopt;
    const std::optional<int> relative = colDepth ? readInteger(argAt(args, 10), 0, &error) : std::nullopt;
    if (!rowDepth || !colDepth || !relative) {
        return error;
    }
    if (*relative < 0 || *relative > 4) {
        return Value(Err::Value);
    }
    const int k = rowFields.cols;
    const int m = colFields.cols;
    const int valueColumns = values.cols;
    const int nf = int(functions.size());
    const int outputs = valueColumns * nf;
    AxisSpec rowSpec{k, true, *rowDepth, {}};
    AxisSpec colSpec{m, true, *colDepth, {}};
    if (const auto err = readSort(ctx, argAt(args, 6), k + outputs, &rowSpec.sort)) {
        return *err;
    }
    if (const auto err = readSort(ctx, argAt(args, 8), m + outputs, &colSpec.sort)) {
        return *err;
    }
    QVector<bool> keep;
    if (const auto err = readFilter(ctx, argAt(args, 9), dataRows, headerRows, &keep)) {
        return *err;
    }
    QVector<QVector<Value>> rowKeys;
    QVector<QVector<Value>> colKeys;
    QVector<QVector<Value>> columns(valueColumns);
    for (int row = 0; row < dataRows; ++row) {
        if (!keep.at(row)) {
            continue;
        }
        const int source = headerRows + row;
        QVector<Value> rk;
        QVector<Value> ck;
        for (int c = 0; c < k; ++c) rk.append(rowFields.cells.at(source * k + c));
        for (int c = 0; c < m; ++c) ck.append(colFields.cells.at(source * m + c));
        rowKeys.append(rk);
        colKeys.append(ck);
        for (int c = 0; c < valueColumns; ++c) {
            columns[c].append(values.cells.at(source * valueColumns + c));
        }
    }
    if (rowKeys.isEmpty()) {
        return Value(Err::Calc);
    }
    const auto groupOf = [&columns](const QVector<int> &rows, int column) {
        QVector<Value> out;
        out.reserve(rows.size());
        for (const int row : rows) out.append(columns.at(column).at(row));
        return out;
    };
    const Metric metric = [&](const QVector<int> &rows, int index) {
        return aggregate(ctx, functions.at(index % nf), groupOf(rows, index / nf), columns.at(index / nf));
    };
    const QVector<Entry> rowEntries = buildAxis(rowKeys, rowSpec, metric);
    const QVector<Entry> colEntries = buildAxis(colKeys, colSpec, metric);

    // The rows a PERCENTOF cell is a share of.
    const QVector<int> everything = allRows(rowKeys.size());
    const auto denominator = [&](const Entry &row, const Entry &col) {
        const auto parent = [&](const Entry &entry, const QVector<QVector<Value>> &keys) {
            if (entry.level <= 1 || entry.key.size() < 2) {
                return everything;
            }
            return rowsWithPrefix(keys, entry.key.mid(0, entry.level - 1));
        };
        switch (*relative) {
        case 1: return row.rows;
        case 2: return everything;
        case 3: return parent(col, colKeys);
        case 4: return parent(row, rowKeys);
        default: return col.rows;
        }
    };

    const int labelHeight = m + (outputs > 1 ? 1 : 0);
    const int width = k + int(colEntries.size()) * outputs;
    ArrayValue out{0, width, {}};
    // Column labels.
    for (int level = 0; level < labelHeight; ++level) {
        const bool last = level == labelHeight - 1;
        for (int c = 0; c < k; ++c) {
            out.cells.append(last && headers.show && headers.hasRow ? labelOf(rowFields.cells.at(c)) : Value(QString()));
        }
        for (const Entry &entry : colEntries) {
            for (int o = 0; o < outputs; ++o) {
                if (outputs > 1 && last) {
                    const int c = o / nf;
                    const int f = o % nf;
                    const QString name = headers.hasRow ? toText(values.cells.at(c))
                                                        : (valueColumns == 1 ? QStringLiteral("Value") : QStringLiteral("Value %1").arg(c + 1));
                    out.cells.append(valueHeader(functions.at(f), f, nf, name));
                } else {
                    out.cells.append(o == 0 ? labelAt(entry, level) : Value(QString()));
                }
            }
        }
        ++out.rows;
    }
    // The body.
    for (const Entry &row : rowEntries) {
        for (int c = 0; c < k; ++c) {
            out.cells.append(labelAt(row, c));
        }
        for (const Entry &col : colEntries) {
            const QVector<int> shared = intersect(row.rows, col.rows);
            const QVector<int> whole = denominator(row, col);
            for (int c = 0; c < valueColumns; ++c) {
                QVector<Value> all;
                if (!shared.isEmpty() && *relative >= 0) {
                    all = groupOf(whole, c);
                }
                const QVector<Value> group = groupOf(shared, c);
                for (int f = 0; f < nf; ++f) {
                    out.cells.append(shared.isEmpty() ? Value(QString()) : aggregate(ctx, functions.at(f), group, all));
                }
            }
        }
        ++out.rows;
    }
    return out.isSingleCell() ? Arg(out.cells.first()) : Arg(out);
}

} // namespace QindaOffice::Calc::Grouping
