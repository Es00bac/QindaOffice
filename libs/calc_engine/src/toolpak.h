// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Data ▸ Analysis ▸ Data Analysis (M108, D-125): Excel's Analysis ToolPak.
// Each tool reads its input ranges and options as the ToolPak's dialog does
// and answers the table Excel writes, label for label, as STATIC values and
// text (the ToolPak writes numbers, not formulas): Anova (Single Factor, Two-
// Factor With and Without Replication), Correlation, Covariance, Descriptive
// Statistics, Exponential Smoothing, F-Test Two-Sample for Variances, Fourier
// Analysis, Histogram (Pareto, cumulative percentage), Moving Average, Random
// Number Generation (Uniform, Normal, Bernoulli, Binomial, Poisson, Patterned,
// Discrete; a seed), Rank and Percentile, Regression (residuals, standardized
// residuals), Sampling (periodic, random), the three t-Tests and the z-Test.
//
// The distributions come from the statistical functions' own kernels
// (functions/stats_math.h, M101), regression from LINEST's fit
// (functions/regression_fit.h), so a table agrees with the worksheet
// functions that compute the same quantity.
//
// AGENT-CONTRACT: run() only reads; the caller writes the grid
// (writeToolOutput) inside its own undo step. Nothing here recalculates.
//
// Qt Core only.

#include "value.h"

#include <QList>
#include <QMap>
#include <QPair>
#include <QString>
#include <QStringList>

#include <optional>

namespace QindaOffice::Calc {

class Workbook;

namespace ToolPak {

enum class Tool : quint8 {
    AnovaSingleFactor,
    AnovaTwoFactorWithReplication,
    AnovaTwoFactorWithoutReplication,
    Correlation,
    Covariance,
    DescriptiveStatistics,
    ExponentialSmoothing,
    FTest,
    FourierAnalysis,
    Histogram,
    MovingAverage,
    RandomNumberGeneration,
    RankAndPercentile,
    Regression,
    Sampling,
    TTestPaired,
    TTestEqualVariances,
    TTestUnequalVariances,
    ZTest,
};
inline constexpr int kToolCount = 19;

// The tool's name as Excel's list shows it ("Anova: Single Factor", "t-Test:
// Paired Two Sample for Means" …) and its title in the output.
[[nodiscard]] QString toolName(Tool tool);

// Every field of the tools' dialogs; each tool reads the ones it has.
struct Params {
    CellRange input;            // Input Range / Variable 1 Range / Input Y Range
    CellRange input2;           // Variable 2 Range / Input X Range
    CellRange bins;             // Histogram's Bin Range (invalid: automatic bins)
    bool byRows = false;        // Grouped By: Rows (else Columns)
    bool labels = false;        // Labels in First Row (Column when grouped by rows)
    double alpha = 0.05;
    // Anova: Two-Factor With Replication
    int rowsPerSample = 1;
    // Descriptive Statistics
    bool confidenceLevel = false;
    double confidencePercent = 95.0;
    bool kthLargest = false;
    int kLargest = 1;
    bool kthSmallest = false;
    int kSmallest = 1;
    // Exponential Smoothing / Moving Average
    double damping = 0.3;
    int interval = 3;
    bool standardErrors = false;
    // Fourier Analysis
    bool inverse = false;
    // Histogram
    bool pareto = false;
    bool cumulativePercentage = false;
    // Regression
    bool constantIsZero = false;
    double regressionConfidence = 95.0;
    bool residuals = false;
    bool standardizedResiduals = false;
    // t-Tests and the z-Test
    double hypothesizedDifference = 0.0;
    double variance1 = 0.0; // z-Test's known variances
    double variance2 = 0.0;
    // Sampling
    bool periodic = false;
    int period = 1;
    int sampleSize = 1;
    // Random Number Generation
    int variables = 1;
    int numbers = 100;
    QString distribution = QStringLiteral("Uniform"); // Uniform Normal Bernoulli Binomial Poisson Patterned Discrete
    double parameter1 = 0.0;   // Uniform: between; Normal: mean; Bernoulli/Binomial: p; Poisson: lambda; Patterned: from
    double parameter2 = 1.0;   // Uniform: and; Normal: standard deviation; Binomial: trials; Patterned: to
    double step = 1.0;         // Patterned: step
    int repeatNumber = 1;      // Patterned: repeat each number n times
    int repeatSequence = 1;    // … and the sequence n times
    CellRange discrete;        // Discrete: value and probability input range
    std::optional<quint32> seed; // Random Seed
};

struct Output {
    QString error;                  // Excel's refusal; the grid is empty then
    QList<QList<Value>> grid;       // rows of cells; an empty Value is a blank cell
    // Columns whose width should grow to the longest label: the first of each
    // table. (The caller sizes them.)
    int labelColumns = 1;
    // Cells shown as percentages (Histogram's cumulative %, Rank's Percent):
    // (row, column) → the number format code.
    QMap<QPair<int, int>, QString> formats;
};

[[nodiscard]] Output run(Tool tool, const Workbook &book, qint32 sheet, const Params &params);

// Writes the grid with its top-left cell at `at` on `sheet` (a new sheet's
// cells included), static values. Returns the range written.
CellRange writeToolOutput(Workbook &book, qint32 sheet, const CellAddr &at, const Output &output);

} // namespace ToolPak
} // namespace QindaOffice::Calc
