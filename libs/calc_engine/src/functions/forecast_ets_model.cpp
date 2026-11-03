// SPDX-License-Identifier: GPL-3.0-or-later
// The exponential triple smoothing model of FORECAST.ETS (forecast_ets.h):
// starting states, the fit of the three smoothing parameters, the in-sample
// error statistics, forecasts and interval widths.

#include "forecast_ets.h"

#include "stats_math.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace QindaOffice::Calc::Stats {

namespace {

struct Start {
    double level = 0.0; // level before the first value
    double trend = 0.0;
    QVector<double> season; // one index per phase (empty without seasonality)
};

// Starting states. Seasonal: the trend is the difference of the means of the
// first two seasons per step, the level the first season's mean taken back to
// before its first value, each season index the average over the first two
// seasons of what is left once level and trend are removed. A series that
// follows the model exactly is therefore fitted without error from step one.
// Non-seasonal: the least-squares line through the first (up to) ten values.
Start startingStates(const QVector<double> &y, int period)
{
    Start start;
    const qsizetype n = y.size();
    if (period >= 2) {
        const qsizetype m = period;
        double first = 0.0;
        double second = 0.0;
        for (qsizetype j = 0; j < m; ++j) {
            first += y.at(j);
            second += y.at(m + j);
        }
        first /= double(m);
        second /= double(m);
        start.trend = (second - first) / double(m);
        start.level = first - start.trend * double(m + 1) / 2.0;
        start.season.resize(m);
        double mean = 0.0;
        for (qsizetype j = 0; j < m; ++j) {
            const double a = y.at(j) - (start.level + start.trend * double(j + 1));
            const double b = y.at(m + j) - (start.level + start.trend * double(m + j + 1));
            start.season[j] = (a + b) / 2.0;
            mean += start.season.at(j);
        }
        mean /= double(m);
        for (double &s : start.season) {
            s -= mean; // seasons sum to zero; the level carries the mean
        }
        start.level += mean;
        return start;
    }
    const qsizetype h = std::min<qsizetype>(n, 10);
    double sumT = 0.0;
    double sumY = 0.0;
    double sumTT = 0.0;
    double sumTY = 0.0;
    for (qsizetype t = 0; t < h; ++t) {
        sumT += double(t);
        sumY += y.at(t);
        sumTT += double(t) * double(t);
        sumTY += double(t) * y.at(t);
    }
    const double denominator = double(h) * sumTT - sumT * sumT;
    const double slope = denominator != 0.0 ? (double(h) * sumTY - sumT * sumY) / denominator : 0.0;
    start.trend = slope;
    start.level = (sumY - slope * sumT) / double(h) - slope; // the line at t = -1
    return start;
}

struct Parameters {
    double alpha = 0.5;
    double beta = 0.1;
    double gamma = 0.1;
};

// One pass of the recursion over the values: the sum of squared one-step
// errors; `record` (optional) receives the fitted values and the end states.
double runModel(const QVector<double> &y, int period, const Start &start, const Parameters &p, QVector<double> *ring,
                EtsModel *record)
{
    double level = start.level;
    double trend = start.trend;
    *ring = start.season;
    const bool seasonal = period >= 2;
    if (record != nullptr) {
        record->fitted.resize(y.size());
    }
    double sse = 0.0;
    int phase = 0;
    for (qsizetype t = 0; t < y.size(); ++t) {
        const double season = seasonal ? ring->at(phase) : 0.0;
        const double forecast = level + trend + season;
        const double error = y.at(t) - forecast;
        sse += error * error;
        if (record != nullptr) {
            record->fitted[t] = forecast;
        }
        const double newLevel = p.alpha * (y.at(t) - season) + (1.0 - p.alpha) * (level + trend);
        trend = p.beta * (newLevel - level) + (1.0 - p.beta) * trend;
        if (seasonal) {
            (*ring)[phase] = p.gamma * (y.at(t) - newLevel) + (1.0 - p.gamma) * season;
            phase = phase + 1 == period ? 0 : phase + 1;
        }
        level = newLevel;
    }
    if (record != nullptr) {
        record->level = level;
        record->trend = trend;
        record->season = *ring;
    }
    return sse;
}

// Minimises f over [0, 1] by golden section, then compares with the two ends
// (a parameter at exactly 0 or 1 is common and must come out exact). Ties go
// to the smaller value, so a series that fits perfectly reports 0.
double minimiseUnit(const std::function<double(double)> &f)
{
    constexpr double phi = 0.6180339887498949;
    double lo = 0.0;
    double hi = 1.0;
    double x1 = hi - phi * (hi - lo);
    double x2 = lo + phi * (hi - lo);
    double f1 = f(x1);
    double f2 = f(x2);
    for (int i = 0; i < 40; ++i) {
        if (f1 < f2) {
            hi = x2;
            x2 = x1;
            f2 = f1;
            x1 = hi - phi * (hi - lo);
            f1 = f(x1);
        } else {
            lo = x1;
            x1 = x2;
            f1 = f2;
            x2 = lo + phi * (hi - lo);
            f2 = f(x2);
        }
    }
    double best = 0.0;
    double bestValue = f(0.0);
    for (const double candidate : {0.5 * (lo + hi), 1.0}) {
        const double value = f(candidate);
        if (value < bestValue * (1.0 - 1e-12)) {
            best = candidate;
            bestValue = value;
        }
    }
    return best;
}

// Solves the small dense system A x = b (A symmetric positive definite after
// the ridge) by Gaussian elimination with partial pivoting; x is overwritten
// into b. False when it is singular.
bool solveDense(QVector<QVector<double>> a, QVector<double> *b)
{
    const int n = int(b->size());
    for (int col = 0; col < n; ++col) {
        int pivot = col;
        for (int row = col + 1; row < n; ++row) {
            if (std::fabs(a.at(row).at(col)) > std::fabs(a.at(pivot).at(col))) {
                pivot = row;
            }
        }
        if (std::fabs(a.at(pivot).at(col)) < 1e-300) {
            return false;
        }
        std::swap(a[pivot], a[col]);
        std::swap((*b)[pivot], (*b)[col]);
        for (int row = col + 1; row < n; ++row) {
            const double factor = a.at(row).at(col) / a.at(col).at(col);
            for (int k = col; k < n; ++k) {
                a[row][k] -= factor * a.at(col).at(k);
            }
            (*b)[row] -= factor * b->at(col);
        }
    }
    for (int row = n - 1; row >= 0; --row) {
        double sum = b->at(row);
        for (int k = row + 1; k < n; ++k) {
            sum -= a.at(row).at(k) * b->at(k);
        }
        (*b)[row] = sum / a.at(row).at(row);
    }
    return true;
}

// For fixed smoothing parameters the one-step forecasts are an affine
// function of the starting states, so the states that minimise the squared
// errors come from one linear least-squares solve (the columns are the
// responses to a unit change in each state). A ridge term settles the level /
// season-sum ambiguity. Seasons longer than 64 keep their heuristic start.
void refineStart(const QVector<double> &y, int period, const Parameters &p, Start *start)
{
    const int seasons = period >= 2 ? period : 0;
    // The responses are kept as columns: 66 of them at 100000 values is 53 MB.
    if (seasons > 64 || y.size() > 100000) {
        return;
    }
    const qsizetype n = y.size();
    const int dims = 2 + seasons;
    QVector<double> ring;
    EtsModel base;
    runModel(y, period, *start, p, &ring, &base);
    QVector<QVector<double>> response(dims, QVector<double>(n));
    for (int j = 0; j < dims; ++j) {
        Start moved = *start;
        if (j == 0) {
            moved.level += 1.0;
        } else if (j == 1) {
            moved.trend += 1.0;
        } else {
            moved.season[j - 2] += 1.0;
        }
        EtsModel recorded;
        runModel(y, period, moved, p, &ring, &recorded);
        for (qsizetype t = 0; t < n; ++t) {
            response[j][t] = recorded.fitted.at(t) - base.fitted.at(t);
        }
    }
    QVector<QVector<double>> normal(dims, QVector<double>(dims, 0.0));
    QVector<double> rhs(dims, 0.0);
    double largest = 0.0;
    for (int i = 0; i < dims; ++i) {
        for (int j = i; j < dims; ++j) {
            double sum = 0.0;
            for (qsizetype t = 0; t < n; ++t) {
                sum += response.at(i).at(t) * response.at(j).at(t);
            }
            normal[i][j] = sum;
            normal[j][i] = sum;
        }
        for (qsizetype t = 0; t < n; ++t) {
            rhs[i] += response.at(i).at(t) * (y.at(t) - base.fitted.at(t));
        }
        largest = std::max(largest, normal.at(i).at(i));
    }
    for (int i = 0; i < dims; ++i) {
        normal[i][i] += 1e-9 * largest;
    }
    if (!solveDense(normal, &rhs)) {
        return;
    }
    start->level += rhs.at(0);
    start->trend += rhs.at(1);
    for (int j = 0; j < seasons; ++j) {
        start->season[j] += rhs.at(2 + j);
    }
}

} // namespace

EtsModel fitEtsModel(const QVector<double> &y, int period)
{
    EtsModel model;
    // Two seasons are needed to start a seasonal model (the functions refuse
    // fewer before they get here); fewer than that is fitted without a season.
    model.period = period >= 2 && y.size() >= 2 * period ? period : 0;
    Start start = startingStates(y, model.period);
    QVector<double> ring;
    const bool seasonal = model.period >= 2;
    double energy = 0.0;
    for (const double v : y) {
        energy += v * v;
    }

    // Coordinate descent on (alpha, beta[, gamma]) from a few starting points;
    // the surface is smooth and nearly unimodal along each axis.
    const auto search = [&](const Start &from, Parameters p, bool sweepOnly) {
        const auto sse = [&](const Parameters &q) { return runModel(y, model.period, from, q, &ring, nullptr); };
        double value = sse(p);
        for (int sweep = 0; sweep < (sweepOnly ? 12 : 25); ++sweep) {
            const double before = value;
            p.alpha = minimiseUnit([&](double a) { Parameters q = p; q.alpha = a; return sse(q); });
            p.beta = minimiseUnit([&](double b) { Parameters q = p; q.beta = b; return sse(q); });
            if (seasonal) {
                p.gamma = minimiseUnit([&](double g) { Parameters q = p; q.gamma = g; return sse(q); });
            }
            value = sse(p);
            if (before - value <= 1e-10 * std::max(before, 1e-300)) {
                break;
            }
        }
        return std::pair<Parameters, double>{p, value};
    };
    Parameters best;
    best.alpha = 0.0;
    best.beta = 0.0;
    best.gamma = 0.0;
    // A series the starting states already fit (to rounding) needs no search:
    // every parameter is then equally good and 0 is what is reported.
    if (runModel(y, model.period, start, best, &ring, nullptr) > 1e-24 * std::max(energy, 1e-300)) {
        const Parameters starts[] = {{0.5, 0.1, 0.1}, {0.2, 0.0, 0.5}, {0.8, 0.3, 0.2}};
        double bestValue = INFINITY;
        const int startCount = y.size() > 50000 ? 1 : (y.size() > 5000 ? 2 : 3);
        for (int s = 0; s < startCount; ++s) {
            const auto [p, value] = search(start, starts[s], false);
            if (value < bestValue * (1.0 - 1e-12)) {
                best = p;
                bestValue = value;
            }
        }
        // Two rounds of: best starting states for these parameters, then the
        // best parameters for those states.
        for (int round = 0; round < 2; ++round) {
            refineStart(y, model.period, best, &start);
            best = search(start, best, true).first;
        }
        refineStart(y, model.period, best, &start);
    }
    if (!seasonal) {
        best.gamma = 0.0;
    }
    model.alpha = best.alpha;
    model.beta = best.beta;
    model.gamma = best.gamma;
    runModel(y, model.period, start, best, &ring, &model);

    const qsizetype n = y.size();
    double absolute = 0.0;
    double squares = 0.0;
    double symmetric = 0.0;
    for (qsizetype t = 0; t < n; ++t) {
        const double error = y.at(t) - model.fitted.at(t);
        absolute += std::fabs(error);
        squares += error * error;
        const double size = std::fabs(y.at(t)) + std::fabs(model.fitted.at(t));
        symmetric += size > 0.0 ? 2.0 * std::fabs(error) / size : 0.0;
    }
    model.mae = absolute / double(n);
    model.rmse = std::sqrt(squares / double(n));
    model.smape = symmetric / double(n);
    // MASE: the mean error over the mean error of repeating the value one
    // season (or one step) back.
    const qsizetype lag = model.period >= 2 ? model.period : 1;
    double naive = 0.0;
    for (qsizetype t = lag; t < n; ++t) {
        naive += std::fabs(y.at(t) - y.at(t - lag));
    }
    naive /= double(n - lag);
    model.mase = naive > 0.0 ? model.mae / naive : (model.mae == 0.0 ? 0.0 : std::nan(""));
    return model;
}

double EtsModel::forecast(double ahead) const
{
    const qsizetype n = fitted.size();
    const auto at = [&](qsizetype steps) {
        if (steps < 1) {
            return fitted.last();
        }
        const double seasonal = period >= 2 ? season.at((n - 1 + steps) % period) : 0.0;
        return level + double(steps) * trend + seasonal;
    };
    const qsizetype low = qsizetype(std::floor(ahead));
    const qsizetype high = qsizetype(std::ceil(ahead));
    const double lowValue = at(low);
    return low == high ? lowValue : lowValue + (ahead - double(low)) * (at(high) - lowValue);
}

double EtsModel::interval(double ahead, double confidence) const
{
    const qsizetype steps = std::max<qsizetype>(1, qsizetype(std::ceil(ahead - 1e-9)));
    const double aGain = alpha;
    const double bGain = alpha * beta;
    const double gGain = (1.0 - alpha) * gamma;
    double factor = 1.0;
    for (qsizetype j = 1; j < steps; ++j) {
        double c = aGain + double(j) * bGain;
        if (period >= 2 && j % period == 0) {
            c += gGain;
        }
        factor += c * c;
    }
    return StatsMath::normalQuantile(1.0 - (1.0 - confidence) / 2.0) * rmse * std::sqrt(factor);
}

} // namespace QindaOffice::Calc::Stats
