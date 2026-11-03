// SPDX-License-Identifier: GPL-3.0-or-later
// TRIMRANGE (M102, D-118) and the trim-reference operators that are written
// as its short forms: A1:.E10 trims trailing blanks, A1.:E10 leading, A1.:.E10
// both — the parser turns them into the internal calls _TRO_TRAILING,
// _TRO_LEADING and _TRO_ALL (parser.cpp), and Excel's files spell them the
// same way (xlsx_formula.cpp).
//
// TRIMRANGE(range, [trim_rows], [trim_cols]) scans in from the edges of the
// range for the first cell that is not blank and leaves out the rows and
// columns beyond it. trim_rows / trim_cols: 0 nothing, 1 leading blanks, 2
// trailing blanks, 3 both (the default). The result of a reference is a
// REFERENCE, so SUM(A:.A) and XLOOKUP(x, A:.A, B:.B) work and follow the
// data as it grows. Semantics follow Microsoft's documentation.
//
//  * "Blank" is an empty cell. A cell holding "" (a formula's empty text) is
//    not blank in a reference, as ISBLANK says; in an ARRAY an empty text is
//    blank too, because an array has no empty cells — "" is how a
//    calculation spells nothing (TRIMRANGE(IF(A1:A9>2, A1:A9, ""))).
//  * A range with nothing in it trims away entirely: #CALC!, the engine's
//    answer for an empty result.
//  * The operators trim rows and columns both, as TRIMRANGE(range, n, n).

#include "functions.h"

#include "../eval_array.h"

#include <cmath>

namespace QindaOffice::Calc {

namespace {

// 0..3 from an optional argument; nullopt (with the error) when it is not.
std::optional<int> modeArg(const QVector<Arg> &args, int index, Value *error)
{
    if (index >= args.size()) {
        return 3;
    }
    const Value v = scalarOrValue(args.at(index));
    if (isErr(v)) {
        *error = v;
        return std::nullopt;
    }
    if (isBlank(v)) {
        return 3; // an omitted argument
    }
    const auto n = toNumber(v);
    if (!n.has_value() || *n < 0 || *n > 3 || *n != std::floor(*n)) {
        *error = Err::Value;
        return std::nullopt;
    }
    return int(*n);
}

// The [first, last] of an axis after trimming `mode` off a range whose
// non-blank cells lie in [lo, hi].
void trimAxis(int mode, qint32 *first, qint32 *last, qint32 lo, qint32 hi)
{
    if (mode == 1 || mode == 3) {
        *first = lo;
    }
    if (mode == 2 || mode == 3) {
        *last = hi;
    }
}

Arg trimRange(EvalContext &ctx, const Arg &source, int rowsMode, int colsMode)
{
    if (const auto *view = std::get_if<RangeView>(&source)) {
        if (!view->isValid()) {
            return Value(Err::Ref);
        }
        if (rowsMode == 0 && colsMode == 0) {
            return *view;
        }
        qint32 minRow = 1048576;
        qint32 maxRow = -1;
        qint32 minCol = 16384;
        qint32 maxCol = -1;
        for (const auto &[addr, value] : ctx.host->nonBlankCellsIn(view->sheet, view->range)) {
            Q_UNUSED(value);
            minRow = qMin(minRow, addr.row);
            maxRow = qMax(maxRow, addr.row);
            minCol = qMin(minCol, addr.col);
            maxCol = qMax(maxCol, addr.col);
        }
        if (maxRow < 0) {
            return Value(Err::Calc);
        }
        RangeView out = *view;
        trimAxis(rowsMode, &out.range.topLeft.row, &out.range.bottomRight.row, minRow, maxRow);
        trimAxis(colsMode, &out.range.topLeft.col, &out.range.bottomRight.col, minCol, maxCol);
        return out;
    }
    ArrayValue grid;
    if (const Value failed = arrayFromArg(ctx, source, &grid); isErr(failed)) {
        return failed;
    }
    qint32 minRow = grid.rows;
    qint32 maxRow = -1;
    qint32 minCol = grid.cols;
    qint32 maxCol = -1;
    for (qint32 r = 0; r < grid.rows; ++r) {
        for (qint32 c = 0; c < grid.cols; ++c) {
            const Value &cell = grid.cells.at(r * grid.cols + c);
            if (isBlank(cell) || (isText(cell) && std::get<QString>(cell).isEmpty())) {
                continue;
            }
            minRow = qMin(minRow, r);
            maxRow = qMax(maxRow, r);
            minCol = qMin(minCol, c);
            maxCol = qMax(maxCol, c);
        }
    }
    if (maxRow < 0) {
        return Value(Err::Calc);
    }
    qint32 r0 = 0;
    qint32 r1 = grid.rows - 1;
    qint32 c0 = 0;
    qint32 c1 = grid.cols - 1;
    trimAxis(rowsMode, &r0, &r1, minRow, maxRow);
    trimAxis(colsMode, &c0, &c1, minCol, maxCol);
    ArrayValue out{r1 - r0 + 1, c1 - c0 + 1, {}};
    for (qint32 r = r0; r <= r1; ++r) {
        for (qint32 c = c0; c <= c1; ++c) {
            out.cells.append(grid.cells.at(r * grid.cols + c));
        }
    }
    return out.isSingleCell() ? Arg(out.cells.first()) : Arg(out);
}

FunctionSpec trimOperator(int mode)
{
    return FunctionSpec{1, 1, false, [mode](EvalContext &ctx, const QVector<Arg> &args) -> Arg {
                            return trimRange(ctx, args.at(0), mode, mode);
                        },
                        true};
}

} // namespace

void registerTrimRangeFunctions(QHash<QString, FunctionSpec> &r)
{
    r.insert(QStringLiteral("TRIMRANGE"),
             FunctionSpec{1, 3, false,
                          [](EvalContext &ctx, const QVector<Arg> &args) -> Arg {
                              Value error;
                              const std::optional<int> rows = modeArg(args, 1, &error);
                              const std::optional<int> cols = modeArg(args, 2, &error);
                              if (!rows || !cols) {
                                  return error;
                              }
                              return trimRange(ctx, args.at(0), *rows, *cols);
                          },
                          true});
    // The operators' internal functions (the leading underscore keeps them
    // out of the formula bar's completion).
    r.insert(QStringLiteral("_TRO_ALL"), trimOperator(3));
    r.insert(QStringLiteral("_TRO_LEADING"), trimOperator(1));
    r.insert(QStringLiteral("_TRO_TRAILING"), trimOperator(2));
}

} // namespace QindaOffice::Calc
