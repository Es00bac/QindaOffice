// SPDX-License-Identifier: GPL-3.0-or-later
// The Analysis ToolPak's descriptive tools (toolpak.h, M108, D-125):
// Correlation, Covariance, Descriptive Statistics, Rank and Percentile,
// Histogram and Sampling, laid out as Excel writes them.

#include "toolpak_internal.h"

#include "workbook.h"

#include <algorithm>
#include <random>

namespace QindaOffice::Calc::ToolPak::Detail {

namespace {

Output refuse(const QString &message)
{
    Output out;
    out.error = message;
    return out;
}

// Correlation and Covariance: the lower triangle of the matrix, labelled.
Output matrixTool(Tool tool, const Workbook &book, qint32 sheet, const Params &p)
{
    const Block data = readPaired(book, sheet, p.input, p.byRows, p.labels);
    if (!data.error.isEmpty()) {
        return refuse(data.error);
    }
    if (data.series.isEmpty() || data.series.first().values.size() < 2) {
        return refuse(QStringLiteral("The input range needs at least two observations."));
    }
    Output out;
    Row header{blank()};
    for (const Series &s : data.series) {
        header.append(text(s.label));
    }
    append(&out.grid, header);
    for (qsizetype i = 0; i < data.series.size(); ++i) {
        Row row{text(data.series.at(i).label)};
        for (qsizetype j = 0; j <= i; ++j) {
            row.append(num(tool == Tool::Correlation ? correlation(data.series.at(i).values, data.series.at(j).values)
                                                     : covariance(data.series.at(i).values, data.series.at(j).values, true)));
        }
        append(&out.grid, row);
    }
    return out;
}

Output descriptive(const Workbook &book, qint32 sheet, const Params &p)
{
    const Block data = readSeries(book, sheet, p.input, p.byRows, p.labels);
    if (!data.error.isEmpty()) {
        return refuse(data.error);
    }
    QList<Row> table;
    for (const Series &s : data.series) {
        const QVector<double> &x = s.values;
        const double n = double(x.size());
        if (x.isEmpty()) {
            return refuse(QStringLiteral("A variable of the input range holds no numbers."));
        }
        const double m = mean(x);
        const double var = x.size() > 1 ? variance(x) : std::nan("");
        const double sd = std::sqrt(var);
        QVector<double> sorted = x;
        std::sort(sorted.begin(), sorted.end());
        // Mode: the smallest of the most frequent values, when one repeats.
        Value mode = notAvailable();
        int best = 1;
        for (qsizetype i = 0; i < sorted.size();) {
            qsizetype j = i;
            while (j + 1 < sorted.size() && sorted.at(j + 1) == sorted.at(i)) {
                ++j;
            }
            if (int(j - i + 1) > best) {
                best = int(j - i + 1);
                mode = num(sorted.at(i));
            }
            i = j + 1;
        }
        double skew = std::nan("");
        double kurt = std::nan("");
        if (x.size() > 2 && sd > 0) {
            double z3 = 0.0;
            for (const double v : x) {
                z3 += std::pow((v - m) / sd, 3);
            }
            skew = n / ((n - 1) * (n - 2)) * z3;
        }
        if (x.size() > 3 && sd > 0) {
            double z4 = 0.0;
            for (const double v : x) {
                z4 += std::pow((v - m) / sd, 4);
            }
            kurt = n * (n + 1) / ((n - 1) * (n - 2) * (n - 3)) * z4 - 3 * (n - 1) * (n - 1) / ((n - 2) * (n - 3));
        }
        const auto maybe = [](double v) { return std::isnan(v) ? divZero() : num(v); };
        QList<Row> block;
        block.append({text(s.label), blank()});
        block.append(Row{});
        block.append({text(QStringLiteral("Mean")), num(m)});
        block.append({text(QStringLiteral("Standard Error")), maybe(sd / std::sqrt(n))});
        block.append({text(QStringLiteral("Median")), num(median(x))});
        block.append({text(QStringLiteral("Mode")), mode});
        block.append({text(QStringLiteral("Standard Deviation")), maybe(sd)});
        block.append({text(QStringLiteral("Sample Variance")), maybe(var)});
        block.append({text(QStringLiteral("Kurtosis")), maybe(kurt)});
        block.append({text(QStringLiteral("Skewness")), maybe(skew)});
        block.append({text(QStringLiteral("Range")), num(sorted.last() - sorted.first())});
        block.append({text(QStringLiteral("Minimum")), num(sorted.first())});
        block.append({text(QStringLiteral("Maximum")), num(sorted.last())});
        block.append({text(QStringLiteral("Sum")), num(sum(x))});
        block.append({text(QStringLiteral("Count")), num(n)});
        if (p.kthLargest) {
            block.append({text(QStringLiteral("Largest(%1)").arg(p.kLargest)),
                          p.kLargest >= 1 && p.kLargest <= x.size() ? num(sorted.at(x.size() - p.kLargest)) : Value(Err::Num)});
        }
        if (p.kthSmallest) {
            block.append({text(QStringLiteral("Smallest(%1)").arg(p.kSmallest)),
                          p.kSmallest >= 1 && p.kSmallest <= x.size() ? num(sorted.at(p.kSmallest - 1)) : Value(Err::Num)});
        }
        if (p.confidenceLevel) {
            const double level = p.confidencePercent / 100.0;
            const double half = studentCritical((1.0 - level) / 2.0, n - 1.0) * sd / std::sqrt(n);
            block.append({text(QStringLiteral("Confidence Level(%1%)").arg(QString::number(p.confidencePercent, 'f', 1))),
                          std::isnan(half) ? divZero() : num(half)});
        }
        table = table.isEmpty() ? block : sideBySide(table, block, 0);
    }
    Output out;
    out.grid = table;
    return out;
}

Output rankAndPercentile(const Workbook &book, qint32 sheet, const Params &p)
{
    const Block data = readSeries(book, sheet, p.input, p.byRows, p.labels);
    if (!data.error.isEmpty()) {
        return refuse(data.error);
    }
    Output out;
    QList<Row> table;
    int column = 0;
    for (const Series &s : data.series) {
        const QVector<double> &x = s.values;
        QList<int> order;
        for (int i = 0; i < x.size(); ++i) {
            order.append(i);
        }
        std::stable_sort(order.begin(), order.end(), [&x](int a, int b) { return x.at(a) > x.at(b); });
        QList<Row> block;
        block.append({text(QStringLiteral("Point")), text(s.label), text(QStringLiteral("Rank")), text(QStringLiteral("Percent"))});
        for (const int i : order) {
            int greater = 0;
            int smaller = 0;
            for (const double v : x) {
                greater += v > x.at(i) ? 1 : 0;
                smaller += v < x.at(i) ? 1 : 0;
            }
            const double percent = x.size() > 1 ? double(smaller) / double(x.size() - 1) : 1.0;
            out.formats.insert({int(block.size()), column + 3}, QStringLiteral("0.00%"));
            block.append({num(i + 1), num(x.at(i)), num(greater + 1), num(percent)});
        }
        table = table.isEmpty() ? block : sideBySide(table, block, 0);
        column += 4;
    }
    out.grid = table;
    return out;
}

Output histogram(const Workbook &book, qint32 sheet, const Params &p)
{
    const Block data = readSeries(book, sheet, p.input, p.byRows, p.labels);
    if (!data.error.isEmpty()) {
        return refuse(data.error);
    }
    QVector<double> values;
    for (const Series &s : data.series) {
        values += s.values;
    }
    if (values.isEmpty()) {
        return refuse(QStringLiteral("The input range holds no numbers."));
    }
    // The bins: the Bin Range's numbers (ascending), or evenly spaced from the
    // smallest value to the largest, about √n of them.
    QVector<double> bins;
    if (p.bins.isValid()) {
        const Block given = readSeries(book, sheet, p.bins, p.byRows, p.labels);
        if (!given.error.isEmpty()) {
            return refuse(given.error);
        }
        for (const Series &s : given.series) {
            bins += s.values;
        }
        for (qsizetype i = 1; i < bins.size(); ++i) {
            if (bins.at(i) < bins.at(i - 1)) {
                return refuse(QStringLiteral("The bin range must be in ascending order."));
            }
        }
        if (bins.isEmpty()) {
            return refuse(QStringLiteral("The bin range holds no numbers."));
        }
    } else {
        const auto [lo, hi] = std::minmax_element(values.cbegin(), values.cend());
        const int count = std::max(1, int(std::lround(std::sqrt(double(values.size())))));
        for (int i = 0; i < count; ++i) {
            bins.append(count == 1 ? *hi : *lo + (*hi - *lo) * i / double(count - 1));
        }
    }
    QVector<int> frequency(bins.size() + 1, 0);
    for (const double v : values) {
        qsizetype place = 0;
        while (place < bins.size() && v > bins.at(place)) {
            ++place;
        }
        ++frequency[place];
    }
    const double total = double(values.size());
    Output out;
    const bool cumulative = p.cumulativePercentage;
    Row header{text(QStringLiteral("Bin")), text(QStringLiteral("Frequency"))};
    if (cumulative) {
        header.append(text(QStringLiteral("Cumulative %")));
    }
    QList<Row> main;
    main.append(header);
    double running = 0.0;
    for (qsizetype i = 0; i <= bins.size(); ++i) {
        running += frequency.at(i);
        Row row{i < bins.size() ? num(bins.at(i)) : text(QStringLiteral("More")), num(frequency.at(i))};
        if (cumulative) {
            out.formats.insert({int(main.size()), 2}, QStringLiteral("0.00%"));
            row.append(num(running / total));
        }
        main.append(row);
    }
    if (!p.pareto) {
        out.grid = main;
        return out;
    }
    // Pareto: the same table by descending frequency (the order of the bins
    // breaks ties), to the right of the first.
    QList<int> order;
    for (qsizetype i = 0; i <= bins.size(); ++i) {
        order.append(int(i));
    }
    std::stable_sort(order.begin(), order.end(), [&frequency](int a, int b) { return frequency.at(a) > frequency.at(b); });
    QList<Row> sorted;
    sorted.append(header);
    running = 0.0;
    const int width = cumulative ? 3 : 2;
    for (const int i : order) {
        running += frequency.at(i);
        Row row{i < bins.size() ? num(bins.at(i)) : text(QStringLiteral("More")), num(frequency.at(i))};
        if (cumulative) {
            out.formats.insert({int(sorted.size()), width + 1 + 2}, QStringLiteral("0.00%"));
            row.append(num(running / total));
        }
        sorted.append(row);
    }
    out.grid = sideBySide(main, sorted, 1);
    return out;
}

Output sampling(const Workbook &book, qint32 sheet, const Params &p)
{
    const Block data = readSeries(book, sheet, p.input, p.byRows, p.labels);
    if (!data.error.isEmpty()) {
        return refuse(data.error);
    }
    QVector<double> population;
    for (const Series &s : data.series) {
        population += s.values;
    }
    if (population.isEmpty()) {
        return refuse(QStringLiteral("The input range holds no numbers."));
    }
    Output out;
    if (p.periodic) {
        if (p.period < 1) {
            return refuse(QStringLiteral("The period must be a positive whole number."));
        }
        for (qsizetype i = p.period - 1; i < population.size(); i += p.period) {
            append(&out.grid, {num(population.at(i))});
        }
        return out;
    }
    if (p.sampleSize < 1) {
        return refuse(QStringLiteral("The number of samples must be a positive whole number."));
    }
    std::mt19937_64 engine(p.seed.has_value() ? *p.seed : std::random_device{}());
    std::uniform_int_distribution<qsizetype> pick(0, population.size() - 1);
    for (int i = 0; i < p.sampleSize; ++i) {
        append(&out.grid, {num(population.at(pick(engine)))});
    }
    return out;
}

} // namespace

Output runSummary(Tool tool, const Workbook &book, qint32 sheet, const Params &p)
{
    switch (tool) {
    case Tool::Correlation:
    case Tool::Covariance: return matrixTool(tool, book, sheet, p);
    case Tool::DescriptiveStatistics: return descriptive(book, sheet, p);
    case Tool::RankAndPercentile: return rankAndPercentile(book, sheet, p);
    case Tool::Histogram: return histogram(book, sheet, p);
    default: return sampling(book, sheet, p);
    }
}

} // namespace QindaOffice::Calc::ToolPak::Detail
