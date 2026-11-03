// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// What GROUPBY and PIVOTBY read the same way (M102, D-118): the function
// list, header modes, sort and filter arguments, and the call that
// aggregates one group. Internal to calc_engine.

#include "groupby_axis.h"

#include "../eval_lambda.h"

namespace QindaOffice::Calc::Grouping {

// The functions of the `function` argument: one LAMBDA / eta-reduced name,
// or an HSTACK of them. #VALUE! (the returned error) for anything else.
[[nodiscard]] std::optional<Value> readFunctions(const Arg &arg, QVector<LambdaValue> *out);

// field_headers: Missing / 0 automatic detection result / 1 .. 3 as Excel's
// table (0 no headers, 1 headers not shown, 2 no headers but generate, 3
// headers shown). hasRow: the data's first row is the headers; show: write a
// header row.
struct HeaderMode {
    bool hasRow = false;
    bool show = false;
};
[[nodiscard]] std::optional<Value> readHeaderMode(const EvalContext &ctx, const Arg *arg, bool detected, HeaderMode *out);
// The default: headers are present when the first row of the values holds
// text in every column and a number sits under it.
[[nodiscard]] bool detectHeaders(const ArrayValue &values);

// An integer argument; `fallback` when missing or blank. nullopt (with the
// error) for text or an error.
[[nodiscard]] std::optional<int> readInteger(const Arg *arg, int fallback, Value *error);

// total_depth, sort_order and filter_array.
[[nodiscard]] std::optional<Value> readSort(const EvalContext &ctx, const Arg *arg, int columns, QVector<SortKey> *out);
// `rows` data rows after `headerRows`; the array may include the header row.
[[nodiscard]] std::optional<Value> readFilter(const EvalContext &ctx, const Arg *arg, int rows, int headerRows,
                                              QVector<bool> *keep);

// The result of one function over one group (a column of values). PERCENTOF
// is given the whole column too, as its second argument.
[[nodiscard]] Value aggregate(EvalContext &ctx, const LambdaValue &fn, const QVector<Value> &group,
                              const QVector<Value> &all);

// The header text of function `index` over a value column called `header`.
[[nodiscard]] QString valueHeader(const LambdaValue &fn, int index, int functions, const QString &header);

// An output cell: a blank label is an empty text (a blank element would
// spill as 0).
[[nodiscard]] Value labelOf(const Value &key);

// The argument at `index`, or null when the call has fewer or it is empty
// (an omitted argument).
[[nodiscard]] const Arg *argAt(const QVector<Arg> &args, int index);

// PIVOTBY (pivotby.cpp); GROUPBY lives in groupby.cpp.
[[nodiscard]] Arg pivotBy(EvalContext &ctx, const QVector<Arg> &args);

} // namespace QindaOffice::Calc::Grouping
