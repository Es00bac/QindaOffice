// SPDX-License-Identifier: GPL-3.0-or-later
// Least squares for LINEST / LOGEST / TREND / GROWTH (regression_fit.h).

#include "regression_fit.h"

#include <cmath>

namespace QindaOffice::Calc::Stats {

namespace {

// A column whose part outside the span of the columns before it is smaller
// than this fraction of its own length is "collinear": exact dependence
// leaves 1e-16 of rounding, a legitimate but ill-conditioned column at least
// 1e-9. (Excel's own threshold is not published.)
constexpr double kCollinearTolerance = 1e-10;

double dot(const QVector<double> &a, const QVector<double> &b)
{
    double sum = 0.0;
    for (qsizetype i = 0; i < a.size(); ++i) {
        sum += a.at(i) * b.at(i);
    }
    return sum;
}

void subtractScaled(QVector<double> *v, double factor, const QVector<double> &q)
{
    for (qsizetype i = 0; i < v->size(); ++i) {
        (*v)[i] -= factor * q.at(i);
    }
}

} // namespace

double LinearFit::rSquared() const
{
    if (ssTotal == 0.0) {
        return ssResidual == 0.0 ? 1.0 : std::nan("");
    }
    return ssRegression() / ssTotal;
}

double LinearFit::standardErrorY() const
{
    return df > 0 ? std::sqrt(ssResidual / double(df)) : std::nan("");
}

double LinearFit::fStatistic() const
{
    if (df <= 0 || retained <= 0 || ssResidual <= 0.0) {
        return std::nan("");
    }
    return (ssRegression() / double(retained)) / (ssResidual / double(df));
}

double LinearFit::predict(const QVector<double> &point) const
{
    double sum = coefficient.isEmpty() ? 0.0 : coefficient.last();
    for (qsizetype j = 0; j < offered && j < point.size(); ++j) {
        sum += coefficient.at(j) * point.at(j);
    }
    return sum;
}

LinearFit fitLeastSquares(const QVector<double> &y, const QVector<QVector<double>> &x, bool constant)
{
    LinearFit fit;
    const qsizetype n = y.size();
    const int k = int(x.size());
    fit.n = n;
    fit.offered = k;
    fit.constant = constant;
    fit.coefficient.fill(0.0, k + 1);
    fit.standardError.fill(0.0, k + 1);
    fit.dropped.fill(false, k);

    // Modified Gram-Schmidt, columns in the order [intercept, x1 … xk]. q holds
    // the accepted orthonormal columns, r[j] the entries 0..j of R's column j.
    QVector<QVector<double>> q;
    QVector<QVector<double>> r;
    QVector<int> source; // model position of each accepted column (k = intercept)
    const auto consider = [&](const QVector<double> &column, int position) {
        QVector<double> v = column;
        const double original = std::sqrt(dot(column, column));
        QVector<double> rColumn(q.size() + 1, 0.0);
        for (int pass = 0; pass < 2; ++pass) {
            for (qsizetype i = 0; i < q.size(); ++i) {
                const double d = dot(q.at(i), v);
                rColumn[i] += d;
                subtractScaled(&v, d, q.at(i));
            }
        }
        const double residual = std::sqrt(dot(v, v));
        if (!(original > 0.0) || !(residual > kCollinearTolerance * original)) {
            if (position < k) {
                fit.dropped[position] = true;
            }
            return;
        }
        rColumn[q.size()] = residual;
        for (double &entry : v) {
            entry /= residual;
        }
        q.append(v);
        r.append(rColumn);
        source.append(position);
    };
    if (constant) {
        consider(QVector<double>(n, 1.0), k);
    }
    for (int j = 0; j < k; ++j) {
        consider(x.at(j), j);
    }
    const int m = int(q.size());

    // Residual and the coordinates of y in the orthonormal basis (twice).
    QVector<double> coords(m, 0.0);
    QVector<double> e = y;
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < m; ++i) {
            const double d = dot(q.at(i), e);
            coords[i] += d;
            subtractScaled(&e, d, q.at(i));
        }
    }
    fit.ssResidual = dot(e, e);
    double mean = 0.0;
    if (constant && n > 0) {
        for (const double v : y) {
            mean += v;
        }
        mean /= double(n);
    }
    for (const double v : y) {
        fit.ssTotal += (v - mean) * (v - mean);
    }
    fit.retained = m - (constant ? 1 : 0);
    fit.df = int(n) - m;

    // R beta = coords by back substitution; Rinv by the same, column by column.
    const auto entry = [&r](int row, int col) { return r.at(col).at(row); };
    QVector<double> beta(m, 0.0);
    for (int i = m - 1; i >= 0; --i) {
        double sum = coords.at(i);
        for (int j = i + 1; j < m; ++j) {
            sum -= entry(i, j) * beta.at(j);
        }
        beta[i] = sum / entry(i, i);
    }
    const double sigma = fit.standardErrorY();
    QVector<double> leverage(m, 0.0); // diagonal of (X'X)^-1 = row norms of Rinv
    for (int column = 0; column < m; ++column) {
        QVector<double> z(m, 0.0);
        for (int i = column; i >= 0; --i) {
            double sum = i == column ? 1.0 : 0.0;
            for (int j = i + 1; j <= column; ++j) {
                sum -= entry(i, j) * z.at(j);
            }
            z[i] = sum / entry(i, i);
        }
        for (int i = 0; i <= column; ++i) {
            leverage[i] += z.at(i) * z.at(i);
        }
    }
    for (int i = 0; i < m; ++i) {
        fit.coefficient[source.at(i)] = beta.at(i);
        fit.standardError[source.at(i)] = fit.df > 0 ? sigma * std::sqrt(leverage.at(i)) : std::nan("");
    }
    if (!constant) {
        fit.standardError[k] = std::nan("");
    }
    return fit;
}

} // namespace QindaOffice::Calc::Stats
