// SPDX-License-Identifier: GPL-3.0-or-later
// The Analysis ToolPak's Random Number Generation (toolpak.h, M108, D-125):
// Uniform, Normal, Bernoulli, Binomial, Poisson, Patterned and Discrete
// distributions into a block of `variables` columns by `numbers` rows. A
// Random Seed makes the block repeatable (Mersenne Twister, 64 bit): the same
// seed and parameters give the same numbers on every machine.

#include "toolpak_internal.h"

#include "workbook.h"

#include <cmath>
#include <random>

namespace QindaOffice::Calc::ToolPak::Detail {

namespace {

Output refuse(const QString &message)
{
    Output out;
    out.error = message;
    return out;
}

} // namespace

Output runRandom(const Workbook &book, qint32 sheet, const Params &p)
{
    if (p.variables < 1 || p.variables > 16384) {
        return refuse(QStringLiteral("The number of variables must be between 1 and 16384."));
    }
    if (p.numbers < 1 || p.numbers > 1048576) {
        return refuse(QStringLiteral("The number of random numbers must be between 1 and 1,048,576."));
    }
    std::mt19937_64 engine(p.seed.has_value() ? *p.seed : std::random_device{}());
    const QString kind = p.distribution;
    const double a = p.parameter1;
    const double b = p.parameter2;
    std::function<double()> draw;
    QVector<double> pattern;
    if (kind == QLatin1String("Uniform")) {
        if (!(b >= a)) {
            return refuse(QStringLiteral("The upper limit of a Uniform distribution must not be below the lower."));
        }
        std::uniform_real_distribution<double> dist(a, std::nextafter(b, b + 1.0));
        draw = [dist, &engine]() mutable { return dist(engine); };
    } else if (kind == QLatin1String("Normal")) {
        if (b < 0.0) {
            return refuse(QStringLiteral("The standard deviation cannot be negative."));
        }
        std::normal_distribution<double> dist(a, b == 0.0 ? 1e-300 : b);
        draw = [dist, &engine, a, b]() mutable { return b == 0.0 ? a : dist(engine); };
    } else if (kind == QLatin1String("Bernoulli")) {
        if (a < 0.0 || a > 1.0) {
            return refuse(QStringLiteral("The probability must be between 0 and 1."));
        }
        std::bernoulli_distribution dist(a);
        draw = [dist, &engine]() mutable { return dist(engine) ? 1.0 : 0.0; };
    } else if (kind == QLatin1String("Binomial")) {
        if (a < 0.0 || a > 1.0 || b < 1.0 || std::floor(b) != b) {
            return refuse(QStringLiteral("A Binomial distribution needs a probability from 0 to 1 and a whole number of trials."));
        }
        std::binomial_distribution<int> dist(int(b), a);
        draw = [dist, &engine]() mutable { return double(dist(engine)); };
    } else if (kind == QLatin1String("Poisson")) {
        if (!(a > 0.0)) {
            return refuse(QStringLiteral("The Poisson lambda must be positive."));
        }
        std::poisson_distribution<int> dist(a);
        draw = [dist, &engine]() mutable { return double(dist(engine)); };
    } else if (kind == QLatin1String("Patterned")) {
        if (p.step == 0.0 || (b - a) / p.step < 0.0) {
            return refuse(QStringLiteral("The step of a Patterned distribution must lead from its start to its end."));
        }
        for (double v = a; p.step > 0 ? v <= b + 1e-12 : v >= b - 1e-12; v += p.step) {
            for (int k = 0; k < std::max(1, p.repeatNumber); ++k) {
                pattern.append(v);
            }
            if (pattern.size() > 4194304) {
                return refuse(QStringLiteral("The pattern is too long."));
            }
        }
        QVector<double> once = pattern;
        for (int k = 1; k < std::max(1, p.repeatSequence); ++k) {
            pattern += once;
        }
    } else if (kind == QLatin1String("Discrete")) {
        if (!p.discrete.isValid() || p.discrete.bottomRight.col - p.discrete.topLeft.col != 1) {
            return refuse(QStringLiteral("The Discrete input range needs two columns: values and their probabilities."));
        }
        QVector<double> values;
        QVector<double> weights;
        double total = 0.0;
        for (qint32 r = p.discrete.topLeft.row; r <= p.discrete.bottomRight.row; ++r) {
            const Value v = book.cellValue(sheet, r, p.discrete.topLeft.col);
            const Value w = book.cellValue(sheet, r, p.discrete.topLeft.col + 1);
            if (!isNumber(v) || !isNumber(w) || std::get<double>(w) < 0.0) {
                return refuse(QStringLiteral("The Discrete input range needs numbers and non-negative probabilities."));
            }
            values.append(std::get<double>(v));
            weights.append(std::get<double>(w));
            total += std::get<double>(w);
        }
        if (values.isEmpty() || std::abs(total - 1.0) > 1e-6) {
            return refuse(QStringLiteral("The probabilities of the Discrete distribution must add up to 1."));
        }
        std::discrete_distribution<int> dist(weights.cbegin(), weights.cend());
        draw = [dist, values, &engine]() mutable { return values.at(dist(engine)); };
    } else {
        return refuse(QStringLiteral("Unknown distribution."));
    }
    Output out;
    for (int r = 0; r < p.numbers; ++r) {
        Row row;
        for (int c = 0; c < p.variables; ++c) {
            if (!pattern.isEmpty()) {
                row.append(num(pattern.at((qsizetype(r)) % pattern.size())));
            } else {
                row.append(num(draw()));
            }
        }
        append(&out.grid, row);
    }
    return out;
}

} // namespace QindaOffice::Calc::ToolPak::Detail
