// SPDX-License-Identifier: GPL-3.0-or-later
// M101 (D-117): LINEST, LOGEST, TREND and GROWTH with Excel's shapes and
// statistics.
//
// Shapes (Microsoft's help): known_y's in one column makes every column of
// known_x's a variable; known_y's in one row makes every row of known_x's a
// variable; a y block of both kinds takes an x block of the same size and one
// variable. known_x's left out is {1, 2, 3, …}. LINEST / LOGEST answer one row
// — [m_k … m_1, b] — or, with stats, five: standard errors, [r², se_y],
// [F, df], [ss_reg, ss_resid]; cells with no value are #N/A. TREND / GROWTH
// answer one value per new_x point, shaped like new_x (one variable) or as a
// column / row of points (several). The LOG forms fit ln y and exponentiate;
// their statistics are those of the fit of ln y, as in Excel.
//
// A block with a text, blank or logical cell is #VALUE!; blocks that do not
// line up are #REF!; LOGEST / GROWTH of a y that is not positive is #NUM!.

#include "regression_fit.h"
#include "stats_args.h"
#include "stats_m101.h"

namespace QindaOffice::Calc {

namespace {

using namespace Stats;

enum class Layout { Column, Row, Flat };

struct Design {
    QVector<double> y;
    QVector<QVector<double>> x; // one column of length n per variable
    Layout layout = Layout::Column;
    qint32 yRows = 0;
    qint32 yCols = 0;
    bool xGiven = false;
};

struct Points {
    QVector<QVector<double>> values;
    qint32 rows = 0;
    qint32 cols = 0;
};

Value numericGrid(const EvalContext &ctx, const Arg &arg, ArrayValue *grid)
{
    if (const Value err = arrayFromArg(ctx, arg, grid); isErr(err)) {
        return err;
    }
    for (const Value &v : std::as_const(grid->cells)) {
        if (isErr(v)) {
            return v;
        }
        if (!isNumber(v)) {
            return Err::Value;
        }
    }
    return {};
}

double cell(const ArrayValue &grid, qint32 row, qint32 col)
{
    return std::get<double>(grid.cells.at(row * grid.cols + col));
}

Value readDesign(const EvalContext &ctx, const Arg &yArg, const Arg *xArg, Design *d)
{
    ArrayValue gy;
    if (const Value err = numericGrid(ctx, yArg, &gy); isErr(err)) {
        return err;
    }
    d->yRows = gy.rows;
    d->yCols = gy.cols;
    d->layout = gy.cols == 1 ? Layout::Column : (gy.rows == 1 ? Layout::Row : Layout::Flat);
    for (const Value &v : std::as_const(gy.cells)) {
        d->y.append(std::get<double>(v));
    }
    const qint32 n = qint32(d->y.size());
    d->xGiven = xArg != nullptr;
    if (!d->xGiven) {
        QVector<double> sequence(n);
        for (qint32 i = 0; i < n; ++i) {
            sequence[i] = double(i + 1);
        }
        d->x = {sequence};
        return {};
    }
    ArrayValue gx;
    if (const Value err = numericGrid(ctx, *xArg, &gx); isErr(err)) {
        return err;
    }
    switch (d->layout) {
    case Layout::Column:
        if (gx.rows != n) {
            return Err::Ref;
        }
        for (qint32 j = 0; j < gx.cols; ++j) {
            QVector<double> column(n);
            for (qint32 i = 0; i < n; ++i) {
                column[i] = cell(gx, i, j);
            }
            d->x.append(column);
        }
        break;
    case Layout::Row:
        if (gx.cols != n) {
            return Err::Ref;
        }
        for (qint32 j = 0; j < gx.rows; ++j) {
            QVector<double> column(n);
            for (qint32 i = 0; i < n; ++i) {
                column[i] = cell(gx, j, i);
            }
            d->x.append(column);
        }
        break;
    case Layout::Flat: {
        if (gx.rows != gy.rows || gx.cols != gy.cols) {
            return Err::Ref;
        }
        QVector<double> column;
        for (const Value &v : std::as_const(gx.cells)) {
            column.append(std::get<double>(v));
        }
        d->x = {column};
        break;
    }
    }
    return {};
}

// The points to predict at: new_x's, or the known x's themselves.
Value readPoints(const EvalContext &ctx, const Arg *newArg, const Design &d, Points *p)
{
    const int k = int(d.x.size());
    const qint32 n = qint32(d.y.size());
    if (newArg == nullptr) {
        for (qint32 i = 0; i < n; ++i) {
            QVector<double> point(k);
            for (int j = 0; j < k; ++j) {
                point[j] = d.x.at(j).at(i);
            }
            p->values.append(point);
        }
        p->rows = d.layout == Layout::Row ? 1 : (d.layout == Layout::Column ? n : d.yRows);
        p->cols = d.layout == Layout::Row ? n : (d.layout == Layout::Column ? 1 : d.yCols);
        return {};
    }
    ArrayValue gn;
    if (const Value err = numericGrid(ctx, *newArg, &gn); isErr(err)) {
        return err;
    }
    if (k == 1) {
        for (const Value &v : std::as_const(gn.cells)) {
            p->values.append(QVector<double>{std::get<double>(v)});
        }
        p->rows = gn.rows;
        p->cols = gn.cols;
        return {};
    }
    if (d.layout == Layout::Column) {
        if (gn.cols != k) {
            return Err::Ref;
        }
        for (qint32 i = 0; i < gn.rows; ++i) {
            QVector<double> point(k);
            for (int j = 0; j < k; ++j) {
                point[j] = cell(gn, i, j);
            }
            p->values.append(point);
        }
        p->rows = gn.rows;
        p->cols = 1;
        return {};
    }
    if (gn.rows != k) {
        return Err::Ref;
    }
    for (qint32 i = 0; i < gn.cols; ++i) {
        QVector<double> point(k);
        for (int j = 0; j < k; ++j) {
            point[j] = cell(gn, j, i);
        }
        p->values.append(point);
    }
    p->rows = 1;
    p->cols = gn.cols;
    return {};
}

Value number(double v)
{
    return std::isfinite(v) ? Value(v) : Value(Err::Num);
}

Arg linestArray(const LinearFit &fit, bool withStats, bool logarithmic)
{
    const int k = fit.offered;
    ArrayValue out;
    out.rows = withStats ? 5 : 1;
    out.cols = k + 1;
    out.cells.fill(Value(Err::NA), out.rows * out.cols);
    const auto at = [&out](int row, int col) -> Value & { return out.cells[row * out.cols + col]; };
    for (int j = 0; j <= k; ++j) {
        const int variable = j < k ? k - 1 - j : k; // reverse order, intercept last
        const double coefficient = fit.coefficient.at(variable);
        at(0, j) = number(logarithmic ? std::exp(coefficient) : coefficient);
        if (withStats) {
            // An intercept that was not fitted has no standard error: #N/A.
            at(1, j) = variable == k && !fit.constant ? Value(Err::NA) : number(fit.standardError.at(variable));
        }
    }
    if (withStats) {
        at(2, 0) = number(fit.rSquared());
        at(2, 1) = number(fit.standardErrorY());
        at(3, 0) = number(fit.fStatistic());
        at(3, 1) = double(fit.df);
        at(4, 0) = number(fit.ssRegression());
        at(4, 1) = number(fit.ssResidual);
    }
    return out;
}

Value takeLogarithms(QVector<double> *y)
{
    for (double &v : *y) {
        if (!(v > 0.0)) {
            return Err::Num;
        }
        v = std::log(v);
    }
    return {};
}

Arg linestLike(EvalContext &ctx, ArgReader &a, bool logarithmic)
{
    const bool constant = a.flagOr(2, true);
    const bool withStats = a.flagOr(3, false);
    if (a.failed()) {
        return a.error();
    }
    Design d;
    if (const Value err = readDesign(ctx, a.arg(0), a.given(1) ? &a.arg(1) : nullptr, &d); isErr(err)) {
        return err;
    }
    if (logarithmic) {
        if (const Value err = takeLogarithms(&d.y); isErr(err)) {
            return err;
        }
    }
    return linestArray(fitLeastSquares(d.y, d.x, constant), withStats, logarithmic);
}

Arg trendLike(EvalContext &ctx, ArgReader &a, bool logarithmic)
{
    const bool constant = a.flagOr(3, true);
    if (a.failed()) {
        return a.error();
    }
    Design d;
    if (const Value err = readDesign(ctx, a.arg(0), a.given(1) ? &a.arg(1) : nullptr, &d); isErr(err)) {
        return err;
    }
    Points points;
    if (const Value err = readPoints(ctx, a.given(2) ? &a.arg(2) : nullptr, d, &points); isErr(err)) {
        return err;
    }
    if (logarithmic) {
        if (const Value err = takeLogarithms(&d.y); isErr(err)) {
            return err;
        }
    }
    const LinearFit fit = fitLeastSquares(d.y, d.x, constant);
    ArrayValue out;
    out.rows = points.rows;
    out.cols = points.cols;
    for (const QVector<double> &point : std::as_const(points.values)) {
        const double predicted = fit.predict(point);
        out.cells.append(number(logarithmic ? std::exp(predicted) : predicted));
    }
    return out;
}

} // namespace

void registerRegressionM101Functions(QHash<QString, FunctionSpec> &r)
{
    // known_y's and known_x's (and new_x's) are array parameters: they are
    // worked out as arrays even in a formula Excel stored without the
    // dynamic-array mark, so LINEST(y, x^{1,2}) needs no Ctrl+Shift+Enter.
    add(r, "LINEST", 1, 4, [](EvalContext &ctx, ArgReader &a) -> Arg { return linestLike(ctx, a, false); }, 3);
    add(r, "LOGEST", 1, 4, [](EvalContext &ctx, ArgReader &a) -> Arg { return linestLike(ctx, a, true); }, 3);
    add(r, "TREND", 1, 4, [](EvalContext &ctx, ArgReader &a) -> Arg { return trendLike(ctx, a, false); }, 7);
    add(r, "GROWTH", 1, 4, [](EvalContext &ctx, ArgReader &a) -> Arg { return trendLike(ctx, a, true); }, 7);
}

} // namespace QindaOffice::Calc
