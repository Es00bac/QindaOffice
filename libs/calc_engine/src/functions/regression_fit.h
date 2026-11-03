// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Ordinary least squares as LINEST, LOGEST, TREND and GROWTH need it (M101,
// D-117): any number of x variables, with or without an intercept, and
// Excel's handling of collinear columns.
//
// AGENT-NOTE: Excel does not refuse a design matrix with a redundant column;
// it drops the column — coefficient 0, standard error 0 — and fits the rest,
// and the residual degrees of freedom grow by one for each column dropped
// (Microsoft's help for LINEST, "collinearity"). Columns are taken in the
// order [intercept, x1, …, xk], so the LATER of two dependent x columns is the
// one reported as 0, and an x column that is constant is dropped in favour of
// the intercept. The factorization is modified Gram-Schmidt with a second
// orthogonalization pass ("twice is enough"), which keeps Q orthogonal to
// machine precision however ill-conditioned the columns, unlike the normal
// equations (the condition number squared).

#include <QVector>

namespace QindaOffice::Calc::Stats {

struct LinearFit {
    qsizetype n = 0;                    // observations
    int offered = 0;                    // x columns given
    bool constant = true;               // intercept fitted
    QVector<double> coefficient;        // one per x column, then the intercept (0 when not fitted)
    QVector<double> standardError;      // same layout; 0 for a dropped column; NaN for an intercept not fitted
    QVector<bool> dropped;              // per x column: collinear, coefficient forced to 0
    int retained = 0;                   // x columns that stayed in the model
    int df = 0;                         // n - retained - (constant ? 1 : 0)
    double ssResidual = 0.0;
    double ssTotal = 0.0;               // about the mean with an intercept, about 0 without
    [[nodiscard]] double ssRegression() const { return ssTotal - ssResidual; }
    [[nodiscard]] double rSquared() const;       // 1 when y is constant and fits exactly
    [[nodiscard]] double standardErrorY() const; // NaN with no residual degrees of freedom
    [[nodiscard]] double fStatistic() const;     // NaN when it is not defined
    [[nodiscard]] double predict(const QVector<double> &point) const;
};

// Fits y on the columns of `x` (each of length y.size()). Never fails: a
// design with fewer independent columns than offered simply drops some.
[[nodiscard]] LinearFit fitLeastSquares(const QVector<double> &y, const QVector<QVector<double>> &x, bool constant);

} // namespace QindaOffice::Calc::Stats
