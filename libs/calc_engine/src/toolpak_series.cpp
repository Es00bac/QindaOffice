// SPDX-License-Identifier: GPL-3.0-or-later
// The Analysis ToolPak's single-series tools (toolpak.h, M108, D-125):
// Exponential Smoothing, Moving Average and Fourier Analysis.

#include "toolpak_internal.h"

#include "functions/complex_number.h"
#include "workbook.h"

#include <complex>

namespace QindaOffice::Calc::ToolPak::Detail {

namespace {

Output refuse(const QString &message)
{
    Output out;
    out.error = message;
    return out;
}

// The one variable of a single column or row.
Block singleSeries(const Workbook &book, qint32 sheet, const Params &p)
{
    Block block;
    if (!p.input.isValid()) {
        block.error = QStringLiteral("Input range is not valid.");
        return block;
    }
    const bool column = p.input.topLeft.col == p.input.bottomRight.col;
    const bool row = p.input.topLeft.row == p.input.bottomRight.row;
    if (!column && !row) {
        block.error = QStringLiteral("The input range must be a single column or a single row.");
        return block;
    }
    return readSeries(book, sheet, p.input, row && !column, p.labels);
}

Output smoothing(const Workbook &book, qint32 sheet, const Params &p)
{
    if (p.damping < 0.0 || p.damping >= 1.0) {
        return refuse(QStringLiteral("The damping factor must be at least 0 and less than 1."));
    }
    const Block data = singleSeries(book, sheet, p);
    if (!data.error.isEmpty()) {
        return refuse(data.error);
    }
    const QVector<double> &y = data.series.first().values;
    if (y.size() < 2) {
        return refuse(QStringLiteral("The input range needs at least two values."));
    }
    // F1 = #N/A, F2 = y1, Ft = (1 - d) y(t-1) + d F(t-1): the forecast OF each point.
    QVector<double> f(y.size(), std::nan(""));
    f[1] = y.at(0);
    for (qsizetype t = 2; t < y.size(); ++t) {
        f[t] = (1.0 - p.damping) * y.at(t - 1) + p.damping * f.at(t - 1);
    }
    Output out;
    for (qsizetype t = 0; t < y.size(); ++t) {
        Row row{std::isnan(f.at(t)) ? notAvailable() : num(f.at(t))};
        if (p.standardErrors) {
            double se = std::nan("");
            if (t >= 3) {
                double total = 0.0;
                for (qsizetype j = t - 2; j <= t; ++j) {
                    total += (y.at(j) - f.at(j)) * (y.at(j) - f.at(j));
                }
                se = std::sqrt(total / 3.0);
            }
            row.append(std::isnan(se) ? notAvailable() : num(se));
        }
        append(&out.grid, row);
    }
    return out;
}

Output moving(const Workbook &book, qint32 sheet, const Params &p)
{
    if (p.interval < 1) {
        return refuse(QStringLiteral("The interval must be a positive whole number."));
    }
    const Block data = singleSeries(book, sheet, p);
    if (!data.error.isEmpty()) {
        return refuse(data.error);
    }
    const QVector<double> &y = data.series.first().values;
    const qsizetype n = p.interval;
    if (y.size() < n) {
        return refuse(QStringLiteral("The interval is longer than the input range."));
    }
    QVector<double> average(y.size(), std::nan(""));
    for (qsizetype t = n - 1; t < y.size(); ++t) {
        double total = 0.0;
        for (qsizetype j = t - n + 1; j <= t; ++j) {
            total += y.at(j);
        }
        average[t] = total / double(n);
    }
    Output out;
    for (qsizetype t = 0; t < y.size(); ++t) {
        Row row{std::isnan(average.at(t)) ? notAvailable() : num(average.at(t))};
        if (p.standardErrors) {
            double se = std::nan("");
            if (t >= 2 * n - 2) {
                double total = 0.0;
                for (qsizetype j = t - n + 1; j <= t; ++j) {
                    total += (y.at(j) - average.at(j)) * (y.at(j) - average.at(j));
                }
                se = std::sqrt(total / double(n));
            }
            row.append(std::isnan(se) ? notAvailable() : num(se));
        }
        append(&out.grid, row);
    }
    return out;
}

Output fourier(const Workbook &book, qint32 sheet, const Params &p)
{
    if (!p.input.isValid() || (p.input.topLeft.col != p.input.bottomRight.col && p.input.topLeft.row != p.input.bottomRight.row)) {
        return refuse(QStringLiteral("The input range must be a single column or a single row."));
    }
    const bool row = p.input.topLeft.row == p.input.bottomRight.row && p.input.topLeft.col != p.input.bottomRight.col;
    std::vector<std::complex<double>> x;
    const qint32 length = row ? p.input.bottomRight.col - p.input.topLeft.col + 1 : p.input.bottomRight.row - p.input.topLeft.row + 1;
    for (qint32 k = p.labels ? 1 : 0; k < length; ++k) {
        const Value v = row ? book.cellValue(sheet, p.input.topLeft.row, p.input.topLeft.col + k)
                            : book.cellValue(sheet, p.input.topLeft.row + k, p.input.topLeft.col);
        if (isNumber(v)) {
            x.emplace_back(std::get<double>(v), 0.0);
        } else if (const auto parsed = Complex::parse(toText(v)); parsed.has_value() && !isBlank(v)) {
            x.emplace_back(parsed->re, parsed->im);
        } else {
            return refuse(QStringLiteral("Input range contains non-numeric data."));
        }
    }
    const size_t n = x.size();
    if (n < 2 || n > 4096 || (n & (n - 1)) != 0) {
        return refuse(QStringLiteral("The number of values must be a power of 2 (2, 4, 8 … 4096)."));
    }
    // Iterative radix-2: bit reversal, then the butterflies.
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(x[i], x[j]);
        }
    }
    const double sign = p.inverse ? 1.0 : -1.0;
    for (size_t len = 2; len <= n; len <<= 1) {
        const double angle = sign * 2.0 * M_PI / double(len);
        const std::complex<double> step(std::cos(angle), std::sin(angle));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w(1.0, 0.0);
            for (size_t k = 0; k < len / 2; ++k) {
                const std::complex<double> u = x[i + k];
                const std::complex<double> v = x[i + k + len / 2] * w;
                x[i + k] = u + v;
                x[i + k + len / 2] = u - v;
                w *= step;
                // Re-anchor the twiddle so long transforms keep their accuracy.
                if ((k & 63) == 63) {
                    w = std::polar(1.0, angle * double(k + 1));
                }
            }
        }
    }
    Output out;
    for (size_t k = 0; k < n; ++k) {
        const std::complex<double> value = p.inverse ? x[k] / double(n) : x[k];
        // Rounding noise of 1e-15 in a part is not a result.
        const auto clean = [&value](double part) { return std::abs(part) < 1e-12 * (1.0 + std::abs(value)) ? 0.0 : part; };
        append(&out.grid, {text(Complex::format(clean(value.real()), clean(value.imag()), 'i'))});
    }
    return out;
}

} // namespace

Output runSeries(Tool tool, const Workbook &book, qint32 sheet, const Params &p)
{
    switch (tool) {
    case Tool::ExponentialSmoothing: return smoothing(book, sheet, p);
    case Tool::MovingAverage: return moving(book, sheet, p);
    default: return fourier(book, sheet, p);
    }
}

} // namespace QindaOffice::Calc::ToolPak::Detail
