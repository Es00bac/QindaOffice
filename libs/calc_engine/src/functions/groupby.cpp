// SPDX-License-Identifier: GPL-3.0-or-later
// GROUPBY and PERCENTOF (M102, D-118); PIVOTBY is in pivotby.cpp and both
// stand on the grouping engine (groupby_axis.h, whose header lists the rules
// of groups, order and totals).
//
// GROUPBY(row_fields, values, function, [field_headers], [total_depth],
//         [sort_order], [filter_array], [field_relationship])
//  * row_fields: one or more columns of keys; values: one or more columns
//    to aggregate, the same number of rows; function: one LAMBDA or worksheet
//    function name (SUM, AVERAGE, …) taking a column of values and giving
//    one, or an HSTACK of several - each value column is then summarised by
//    each function, a column's results side by side.
//  * field_headers: Missing - detect (the first row is headers when it
//    holds text over numbers) and show them; 0 none; 1 the first row is
//    headers, not shown; 2 none, but write generated ones (Group, Value);
//    3 the first row is headers, shown. Several functions over one column
//    are headed "Sum of Sales", "Count of Sales" (a LAMBDA: "Function 2 of …").
//  * Layout: one line per group, the keys first and then the values; in a
//    hierarchy an outer key is written on its group's first line only. A
//    subtotal line carries "<key> Total", the grand total "Total".
//  * sort_order, filter_array: columns are numbered fields first then the
//    output values; filter_array holds one TRUE / FALSE per data row.
//    Anything out of range is #VALUE!; no rows left is #CALC!.
//
// PERCENTOF(data_subset, data_all) is SUM(data_subset) / SUM(data_all) —
// GROUPBY(…, PERCENTOF) gives each group's share of the whole column.

#include "groupby_common.h"

#include "../eval_array.h"

namespace QindaOffice::Calc {

namespace {

using namespace Grouping;

Arg groupBy(EvalContext &ctx, const QVector<Arg> &args)
{
    ArrayValue fields;
    ArrayValue values;
    for (const auto &[arg, grid] : {std::pair<const Arg &, ArrayValue *>{args.at(0), &fields}, {args.at(1), &values}}) {
        if (const Value failed = arrayFromArg(ctx, arg, grid); isErr(failed)) {
            return failed;
        }
        if (grid->cells.size() == 1 && isErr(grid->cells.first())) {
            return grid->cells.first(); // an error given as an argument is the result
        }
    }
    if (fields.rows != values.rows || fields.rows < 1) {
        return Value(Err::Value);
    }
    QVector<LambdaValue> functions;
    if (const auto err = readFunctions(args.at(2), &functions)) {
        return *err;
    }
    HeaderMode headers;
    if (const auto err = readHeaderMode(ctx, argAt(args, 3), detectHeaders(values), &headers)) {
        return *err;
    }
    const int headerRows = headers.hasRow ? 1 : 0;
    const int dataRows = fields.rows - headerRows;
    Value error;
    const std::optional<int> depth = readInteger(argAt(args, 4), 1, &error);
    const std::optional<int> relationship = depth ? readInteger(argAt(args, 7), 0, &error) : std::nullopt;
    if (!depth || !relationship) {
        return error;
    }
    if (*relationship < 0 || *relationship > 1) {
        return Value(Err::Value);
    }
    const int k = fields.cols;
    const int valueColumns = values.cols;
    const int nf = int(functions.size());
    AxisSpec spec;
    spec.fields = k;
    spec.hierarchy = *relationship == 0;
    spec.totalDepth = spec.hierarchy ? *depth : (*depth == 0 ? 0 : (*depth < 0 ? -1 : 1));
    if (const auto err = readSort(ctx, argAt(args, 5), k + valueColumns * nf, &spec.sort)) {
        return *err;
    }
    QVector<bool> keep;
    if (const auto err = readFilter(ctx, argAt(args, 6), dataRows, headerRows, &keep)) {
        return *err;
    }
    // The kept data rows: their keys and, per value column, their values.
    QVector<QVector<Value>> keys;
    QVector<QVector<Value>> columns(valueColumns);
    for (int row = 0; row < dataRows; ++row) {
        if (!keep.at(row)) {
            continue;
        }
        QVector<Value> key;
        for (int c = 0; c < k; ++c) {
            key.append(fields.cells.at((headerRows + row) * k + c));
        }
        keys.append(key);
        for (int c = 0; c < valueColumns; ++c) {
            columns[c].append(values.cells.at((headerRows + row) * valueColumns + c));
        }
    }
    if (keys.isEmpty()) {
        return Value(Err::Calc);
    }
    const auto groupOf = [&columns](const QVector<int> &rows, int column) {
        QVector<Value> out;
        out.reserve(rows.size());
        for (const int row : rows) {
            out.append(columns.at(column).at(row));
        }
        return out;
    };
    const Metric metric = [&](const QVector<int> &rows, int index) {
        return aggregate(ctx, functions.at(index % nf), groupOf(rows, index / nf), columns.at(index / nf));
    };
    const QVector<Entry> lines = buildAxis(keys, spec, metric);

    const int width = k + valueColumns * nf;
    ArrayValue out{0, width, {}};
    if (headers.show) {
        for (int c = 0; c < k; ++c) {
            out.cells.append(headers.hasRow ? labelOf(fields.cells.at(c))
                                            : Value(k == 1 ? QStringLiteral("Group") : QStringLiteral("Group %1").arg(c + 1)));
        }
        for (int c = 0; c < valueColumns; ++c) {
            const QString name = headers.hasRow ? toText(values.cells.at(c))
                                                : (valueColumns == 1 ? QStringLiteral("Value") : QStringLiteral("Value %1").arg(c + 1));
            for (int f = 0; f < nf; ++f) {
                out.cells.append(valueHeader(functions.at(f), f, nf, name));
            }
        }
        ++out.rows;
    }
    for (const Entry &line : lines) {
        for (int c = 0; c < k; ++c) {
            if (line.kind == Entry::Kind::Total) {
                out.cells.append(c == 0 ? Value(QStringLiteral("Total")) : Value(QString()));
            } else if (line.kind == Entry::Kind::Subtotal) {
                out.cells.append(c == line.level - 1 ? Value(toText(line.key.last()) + QStringLiteral(" Total")) : Value(QString()));
            } else {
                out.cells.append(line.showLabel.at(c) ? labelOf(line.key.at(c)) : Value(QString()));
            }
        }
        for (int c = 0; c < valueColumns; ++c) {
            const QVector<Value> group = groupOf(line.rows, c);
            for (int f = 0; f < nf; ++f) {
                out.cells.append(aggregate(ctx, functions.at(f), group, columns.at(c)));
            }
        }
        ++out.rows;
    }
    return out.isSingleCell() ? Arg(out.cells.first()) : Arg(out);
}

Arg percentOf(EvalContext &ctx, const QVector<Arg> &args)
{
    double part = 0;
    double whole = 0;
    for (int i = 0; i < 2; ++i) {
        QVector<Value> values;
        if (const Value err = sparseArgValues(ctx, args.at(i), &values); isErr(err)) {
            return err;
        }
        for (const Value &v : std::as_const(values)) {
            if (isNumber(v)) {
                (i == 0 ? part : whole) += std::get<double>(v);
            }
        }
    }
    return whole == 0.0 ? Value(Err::Div0) : Value(part / whole);
}

} // namespace

void registerGroupByFunctions(QHash<QString, FunctionSpec> &r)
{
    // The field and value arguments are read whole: no lifting over them.
    r.insert(QStringLiteral("GROUPBY"), FunctionSpec{3, 8, false, groupBy});
    r.insert(QStringLiteral("PIVOTBY"), FunctionSpec{4, 11, false, Grouping::pivotBy});
    r.insert(QStringLiteral("PERCENTOF"), FunctionSpec{2, 2, false, percentOf});
}

} // namespace QindaOffice::Calc
