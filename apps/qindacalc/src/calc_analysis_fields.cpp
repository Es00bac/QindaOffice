// SPDX-License-Identifier: GPL-3.0-or-later
// Data ▸ Data Analysis: the fields of each tool's dialog, as descriptors the
// generic parameter dialog (DataAnalysisParamsDialog.qml) renders
// (calc_analysis.h, M108, D-125). One function per kind of dialog; Excel's
// labels and defaults. The answers become ToolPak::Params in
// calc_analysis_tools.cpp under the same keys.

#include "calc_analysis.h"

#include "calc_data_support.h"
#include "calc_host.h"

#include "sheet.h"
#include "sort_range.h"
#include "toolpak.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace DataSupport;
using Tool = ToolPak::Tool;

namespace {

using Fields = QVariantList;

// What the selection offers the dialogs: the whole block, its first two
// columns (Variable 1 / Variable 2, Y / X), a first cell that is a label, and
// an empty place to the right for the output.
struct Defaults {
    QString block;
    QString first;
    QString second;
    QString output;
    bool labels = false;
};

Defaults defaultsFor(const Workbook &book, qint32 sheetIndex, CellRange block, const CellAddr &cursor)
{
    if (block.cellCount() <= 1) {
        block = sortRangeAround(book, sheetIndex, cursor);
    }
    Defaults d;
    d.block = rangeText(block);
    d.first = rangeText({block.topLeft, {block.bottomRight.row, block.topLeft.col}});
    const qint32 secondCol = std::min(block.topLeft.col + 1, block.bottomRight.col);
    d.second = rangeText({{block.topLeft.row, secondCol}, {block.bottomRight.row, secondCol}});
    d.output = rangeText({{block.topLeft.row, block.bottomRight.col + 2}, {block.topLeft.row, block.bottomRight.col + 2}});
    // A text cell over a number: the first row holds labels.
    d.labels = block.bottomRight.row > block.topLeft.row && !isNumber(book.cellValue(sheetIndex, block.topLeft.row, block.topLeft.col))
        && !toText(book.cellValue(sheetIndex, block.topLeft.row, block.topLeft.col)).isEmpty()
        && isNumber(book.cellValue(sheetIndex, block.topLeft.row + 1, block.bottomRight.col));
    return d;
}

QVariant answer(const QVariantMap &values, const QString &key, const QVariant &fallback)
{
    return values.contains(key) ? values.value(key) : fallback;
}

QVariantMap make(const char *kind, const QString &key, const QString &label, const QVariant &value)
{
    return {{QStringLiteral("kind"), QString::fromLatin1(kind)}, {QStringLiteral("key"), key}, {QStringLiteral("label"), label}, {QStringLiteral("value"), value}};
}

QVariantMap section(const QString &label)
{
    return {{QStringLiteral("kind"), QStringLiteral("section")}, {QStringLiteral("key"), QString()}, {QStringLiteral("label"), label}};
}

QVariantMap rangeField(const QVariantMap &values, const QString &key, const QString &label, const QString &fallback, const QString &hint = {})
{
    QVariantMap f = make("range", key, label, answer(values, key, fallback));
    f.insert(QStringLiteral("hint"), hint);
    return f;
}

QVariantMap checkField(const QVariantMap &values, const QString &key, const QString &label, bool fallback)
{
    return make("check", key, label, answer(values, key, fallback));
}

QVariantMap numberField(const QVariantMap &values, const QString &key, const QString &label, const QString &fallback)
{
    return make("number", key, label, answer(values, key, fallback));
}

// `refresh`: choosing re-asks for the fields (the ones after depend on it).
QVariantMap choiceField(const QVariantMap &values, const QString &key, const QString &label, const QStringList &choices, int fallback, bool refresh = false)
{
    QVariantMap f = make("choice", key, label, answer(values, key, fallback));
    f.insert(QStringLiteral("choices"), choices);
    f.insert(QStringLiteral("refresh"), refresh);
    return f;
}

bool byRows(const QVariantMap &values)
{
    return answer(values, QStringLiteral("grouped"), 0).toInt() == 1;
}

// Grouped By, and the labels box that names its first row (column).
void groupedAndLabels(Fields *out, const QVariantMap &values, const Defaults &d)
{
    out->append(choiceField(values, QStringLiteral("grouped"), QObject::tr("Grouped By"), {QObject::tr("Columns"), QObject::tr("Rows")}, 0, true));
    out->append(checkField(values, QStringLiteral("labels"),
                           byRows(values) ? QObject::tr("Labels in first column") : QObject::tr("Labels in first row"), d.labels));
}

void labelsOnly(Fields *out, const QVariantMap &values, const Defaults &d, const QString &text = {})
{
    out->append(checkField(values, QStringLiteral("labels"), text.isEmpty() ? QObject::tr("Labels") : text, d.labels));
}

void alpha(Fields *out, const QVariantMap &values)
{
    out->append(numberField(values, QStringLiteral("alpha"), QObject::tr("Alpha"), QStringLiteral("0.05")));
}

void twoVariables(Fields *out, const QVariantMap &values, const Defaults &d, const QString &one, const QString &two)
{
    out->append(rangeField(values, QStringLiteral("input"), one, d.first));
    out->append(rangeField(values, QStringLiteral("input2"), two, d.second));
}

// The parameters a distribution asks for, by Excel's names.
void distributionFields(Fields *out, const QVariantMap &values)
{
    const int kind = answer(values, QStringLiteral("distribution"), 0).toInt();
    switch (kind) {
    case 0: // Uniform
        out->append(numberField(values, QStringLiteral("parameter1"), QObject::tr("Between"), QStringLiteral("0")));
        out->append(numberField(values, QStringLiteral("parameter2"), QObject::tr("and"), QStringLiteral("1")));
        break;
    case 1: // Normal
        out->append(numberField(values, QStringLiteral("parameter1"), QObject::tr("Mean"), QStringLiteral("0")));
        out->append(numberField(values, QStringLiteral("parameter2"), QObject::tr("Standard deviation"), QStringLiteral("1")));
        break;
    case 2: // Bernoulli
        out->append(numberField(values, QStringLiteral("parameter1"), QObject::tr("p Value = "), QStringLiteral("0.5")));
        break;
    case 3: // Binomial
        out->append(numberField(values, QStringLiteral("parameter1"), QObject::tr("p Value = "), QStringLiteral("0.5")));
        out->append(numberField(values, QStringLiteral("parameter2"), QObject::tr("Number of trials ="), QStringLiteral("10")));
        break;
    case 4: // Poisson
        out->append(numberField(values, QStringLiteral("parameter1"), QObject::tr("Lambda"), QStringLiteral("1")));
        break;
    case 5: // Patterned
        out->append(numberField(values, QStringLiteral("parameter1"), QObject::tr("Parameters: from"), QStringLiteral("1")));
        out->append(numberField(values, QStringLiteral("parameter2"), QObject::tr("to"), QStringLiteral("10")));
        out->append(numberField(values, QStringLiteral("step"), QObject::tr("in steps of"), QStringLiteral("1")));
        out->append(numberField(values, QStringLiteral("repeatNumber"), QObject::tr("Repeating each number"), QStringLiteral("1")));
        out->append(numberField(values, QStringLiteral("repeatSequence"), QObject::tr("Repeating each sequence"), QStringLiteral("1")));
        break;
    default: // Discrete
        out->append(rangeField(values, QStringLiteral("discrete"), QObject::tr("Value and probability input range"), QString(),
                               QObject::tr("Values in the first column, their probabilities in the second.")));
        break;
    }
}

void outputOptions(Fields *out, const QVariantMap &values, const Defaults &d)
{
    out->append(section(QObject::tr("Output options")));
    out->append(choiceField(values, QStringLiteral("outputMode"), QObject::tr("Place the results"),
                            {QObject::tr("Output Range"), QObject::tr("New Worksheet Ply")}, 1, true));
    if (answer(values, QStringLiteral("outputMode"), 1).toInt() == 0) {
        out->append(rangeField(values, QStringLiteral("outputRange"), QObject::tr("Output Range"), d.output));
    } else {
        out->append(make("text", QStringLiteral("outputSheet"), QObject::tr("New worksheet name"), answer(values, QStringLiteral("outputSheet"), QString())));
    }
}

} // namespace

QVariantList CalcAnalysis::toolFields(int toolIndex, const QVariantMap &values) const
{
    Fields out;
    if (toolIndex < 0 || toolIndex >= ToolPak::kToolCount) {
        return out;
    }
    const Tool tool = Tool(toolIndex);
    const Defaults d = defaultsFor(*m_host->spreadsheetDocument()->workbook(), m_host->spreadsheetDocument()->activeSheet(), m_host->selection(),
                                   m_host->cursor());
    const auto input = [&](const QString &label = QObject::tr("Input Range")) {
        out.append(section(QObject::tr("Input")));
        out.append(rangeField(values, QStringLiteral("input"), label, d.block));
    };
    switch (tool) {
    case Tool::AnovaSingleFactor:
        input();
        groupedAndLabels(&out, values, d);
        alpha(&out, values);
        break;
    case Tool::AnovaTwoFactorWithReplication:
        input();
        out.append(numberField(values, QStringLiteral("rowsPerSample"), QObject::tr("Rows per sample"), QStringLiteral("2")));
        alpha(&out, values);
        break;
    case Tool::AnovaTwoFactorWithoutReplication:
        input();
        labelsOnly(&out, values, d);
        alpha(&out, values);
        break;
    case Tool::Correlation:
    case Tool::Covariance:
    case Tool::RankAndPercentile:
        input();
        groupedAndLabels(&out, values, d);
        break;
    case Tool::DescriptiveStatistics:
        input();
        groupedAndLabels(&out, values, d);
        out.append(section(QObject::tr("Statistics")));
        out.append(checkField(values, QStringLiteral("confidenceLevel"), QObject::tr("Confidence Level for Mean (%)"), false));
        out.append(numberField(values, QStringLiteral("confidencePercent"), QObject::tr("Confidence level"), QStringLiteral("95")));
        out.append(checkField(values, QStringLiteral("kthLargest"), QObject::tr("Kth Largest"), false));
        out.append(numberField(values, QStringLiteral("kLargest"), QObject::tr("k"), QStringLiteral("1")));
        out.append(checkField(values, QStringLiteral("kthSmallest"), QObject::tr("Kth Smallest"), false));
        out.append(numberField(values, QStringLiteral("kSmallest"), QObject::tr("k"), QStringLiteral("1")));
        break;
    case Tool::ExponentialSmoothing:
        input();
        out.append(numberField(values, QStringLiteral("damping"), QObject::tr("Damping factor"), QStringLiteral("0.3")));
        labelsOnly(&out, values, d);
        out.append(checkField(values, QStringLiteral("standardErrors"), QObject::tr("Standard Errors"), false));
        break;
    case Tool::FTest:
        out.append(section(QObject::tr("Input")));
        twoVariables(&out, values, d, QObject::tr("Variable 1 Range"), QObject::tr("Variable 2 Range"));
        labelsOnly(&out, values, d);
        alpha(&out, values);
        break;
    case Tool::FourierAnalysis:
        input();
        labelsOnly(&out, values, d);
        out.append(checkField(values, QStringLiteral("inverse"), QObject::tr("Inverse transform"), false));
        break;
    case Tool::Histogram:
        input();
        out.append(rangeField(values, QStringLiteral("bins"), QObject::tr("Bin Range"), QString(),
                              QObject::tr("Leave empty for bins of equal width between the smallest and the largest value.")));
        labelsOnly(&out, values, d);
        out.append(checkField(values, QStringLiteral("pareto"), QObject::tr("Pareto (sorted histogram)"), false));
        out.append(checkField(values, QStringLiteral("cumulativePercentage"), QObject::tr("Cumulative Percentage"), false));
        break;
    case Tool::MovingAverage:
        input();
        labelsOnly(&out, values, d);
        out.append(numberField(values, QStringLiteral("interval"), QObject::tr("Interval"), QStringLiteral("3")));
        out.append(checkField(values, QStringLiteral("standardErrors"), QObject::tr("Standard Errors"), false));
        break;
    case Tool::RandomNumberGeneration:
        out.append(section(QObject::tr("Parameters")));
        out.append(numberField(values, QStringLiteral("variables"), QObject::tr("Number of Variables"), QStringLiteral("1")));
        out.append(numberField(values, QStringLiteral("numbers"), QObject::tr("Number of Random Numbers"), QStringLiteral("100")));
        out.append(choiceField(values, QStringLiteral("distribution"), QObject::tr("Distribution"),
                               {QObject::tr("Uniform"), QObject::tr("Normal"), QObject::tr("Bernoulli"), QObject::tr("Binomial"),
                                QObject::tr("Poisson"), QObject::tr("Patterned"), QObject::tr("Discrete")}, 0, true));
        distributionFields(&out, values);
        out.append(numberField(values, QStringLiteral("seed"), QObject::tr("Random Seed (empty: any)"), QString()));
        break;
    case Tool::Regression:
        out.append(section(QObject::tr("Input")));
        out.append(rangeField(values, QStringLiteral("input"), QObject::tr("Input Y Range"), d.first));
        out.append(rangeField(values, QStringLiteral("input2"), QObject::tr("Input X Range"), d.second));
        labelsOnly(&out, values, d);
        out.append(checkField(values, QStringLiteral("constantIsZero"), QObject::tr("Constant is Zero"), false));
        out.append(checkField(values, QStringLiteral("confidenceLevel"), QObject::tr("Confidence Level"), false));
        out.append(numberField(values, QStringLiteral("regressionConfidence"), QObject::tr("Confidence level (%)"), QStringLiteral("95")));
        out.append(section(QObject::tr("Residuals")));
        out.append(checkField(values, QStringLiteral("residuals"), QObject::tr("Residuals"), false));
        out.append(checkField(values, QStringLiteral("standardizedResiduals"), QObject::tr("Standardized Residuals"), false));
        break;
    case Tool::Sampling: {
        input();
        labelsOnly(&out, values, d);
        out.append(choiceField(values, QStringLiteral("method"), QObject::tr("Sampling Method"), {QObject::tr("Periodic"), QObject::tr("Random")}, 0, true));
        if (answer(values, QStringLiteral("method"), 0).toInt() == 0) {
            out.append(numberField(values, QStringLiteral("period"), QObject::tr("Period"), QStringLiteral("2")));
        } else {
            out.append(numberField(values, QStringLiteral("sampleSize"), QObject::tr("Number of Samples"), QStringLiteral("10")));
            out.append(numberField(values, QStringLiteral("seed"), QObject::tr("Random Seed (empty: any)"), QString()));
        }
        break;
    }
    case Tool::TTestPaired:
    case Tool::TTestEqualVariances:
    case Tool::TTestUnequalVariances:
        out.append(section(QObject::tr("Input")));
        twoVariables(&out, values, d, QObject::tr("Variable 1 Range"), QObject::tr("Variable 2 Range"));
        out.append(numberField(values, QStringLiteral("hypothesizedDifference"), QObject::tr("Hypothesized Mean Difference"), QStringLiteral("0")));
        labelsOnly(&out, values, d);
        alpha(&out, values);
        break;
    case Tool::ZTest:
        out.append(section(QObject::tr("Input")));
        twoVariables(&out, values, d, QObject::tr("Variable 1 Range"), QObject::tr("Variable 2 Range"));
        out.append(numberField(values, QStringLiteral("hypothesizedDifference"), QObject::tr("Hypothesized Mean Difference"), QStringLiteral("0")));
        out.append(numberField(values, QStringLiteral("variance1"), QObject::tr("Variable 1 Variance (known)"), QString()));
        out.append(numberField(values, QStringLiteral("variance2"), QObject::tr("Variable 2 Variance (known)"), QString()));
        labelsOnly(&out, values, d);
        alpha(&out, values);
        break;
    }
    outputOptions(&out, values, d);
    return out;
}

} // namespace QindaOffice::Apps::QindaCalc
