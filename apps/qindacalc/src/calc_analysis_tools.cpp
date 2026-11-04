// SPDX-License-Identifier: GPL-3.0-or-later
// Data ▸ Data Analysis: the dialog's answers into ToolPak::Params, the run
// and the placing of the tables (calc_analysis.h, M108, D-125). The tools are
// calc_engine's (toolpak.h).

#include "calc_analysis.h"

#include "calc_data_support.h"
#include "calc_host.h"

#include "sheet.h"
#include "structure.h"
#include "toolpak.h"

#include <QLocale>

#include <algorithm>
#include <cmath>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace DataSupport;
using Tool = ToolPak::Tool;

namespace {

// A number as typed: the locale's, or plain digits. `ok` false when the text
// is not a number; an empty text is `fallback` when one is given.
double numberOf(const QVariantMap &values, const QString &key, double fallback, bool *ok, bool emptyIsFallback = true)
{
    const QVariant v = values.value(key);
    if (!v.isValid() || (v.typeId() == QMetaType::QString && v.toString().trimmed().isEmpty())) {
        *ok = emptyIsFallback;
        return fallback;
    }
    if (v.typeId() != QMetaType::QString) {
        *ok = true;
        return v.toDouble();
    }
    const QString text = v.toString().trimmed();
    bool parsed = false;
    double number = QLocale().toDouble(text, &parsed);
    if (!parsed) {
        number = text.toDouble(&parsed);
    }
    *ok = parsed;
    return number;
}

bool has(const QVariantMap &values, const QString &key)
{
    return values.contains(key);
}

bool isWhole(double value)
{
    return std::floor(value) == value && std::abs(value) < 2147483000.0;
}

// The cells of `rect` that hold something.
std::optional<CellAddr> firstOccupied(const Sheet &sheet, const CellRange &rect)
{
    std::optional<CellAddr> found;
    for (const auto &[key, cell] : sheet.cells().asKeyValueRange()) {
        const CellAddr at{qint32(key & 0xffffffffu), qint32(key >> 32)};
        if (!rect.contains(at) || (isBlank(cell.value) && !cell.ast)) {
            continue;
        }
        if (!found.has_value() || at.row < found->row || (at.row == found->row && at.col < found->col)) {
            found = at;
        }
    }
    return found;
}

// Wide enough for the longest label of the table's first column(s).
void sizeLabelColumns(Sheet *sheet, const CellRange &written, const ToolPak::Output &output)
{
    for (qint32 c = 0; c < std::min(output.labelColumns, qint32(written.bottomRight.col - written.topLeft.col + 1)); ++c) {
        qsizetype longest = 0;
        for (const QList<Value> &row : output.grid) {
            if (c < row.size() && !isNumber(row.at(c))) {
                longest = std::max<qsizetype>(longest, toText(row.at(c)).size());
            }
        }
        const qint32 column = written.topLeft.col + c;
        const qreal wanted = std::clamp<qreal>(qreal(longest) * 7.0 + 18.0, 64.0, 420.0);
        if (wanted > sheet->columnWidth(column)) {
            sheet->setColumnWidth(column, wanted);
        }
    }
}

} // namespace

QString CalcAnalysis::runTool(int toolIndex, const QVariantMap &values)
{
    if (toolIndex < 0 || toolIndex >= ToolPak::kToolCount) {
        return tr("Choose an analysis tool.");
    }
    const Tool tool = Tool(toolIndex);
    SpreadsheetDocument *document = m_host->spreadsheetDocument();
    const QString sheetName = m_host->sheet().name();
    const QString toolName = ToolPak::toolName(tool);

    // ---- the input ranges (on this sheet) ----
    ToolPak::Params p;
    const auto rangeAnswer = [&](const QString &key, CellRange *out, const QString &label, bool required, QString *problem) {
        const QString text = values.value(key).toString().trimmed();
        if (text.isEmpty()) {
            if (required) {
                *problem = tr("The %1 is empty. Type a range such as $A$1:$B$20.").arg(label);
            }
            return;
        }
        QString named;
        const std::optional<CellRange> range = parseRange(text, &named);
        if (!range.has_value() || (!named.isEmpty() && named.compare(sheetName, Qt::CaseInsensitive) != 0)) {
            *problem = tr("The %1 is not a range on this sheet.").arg(label);
            return;
        }
        *out = *range;
    };
    QString problem;
    const bool needsInput = tool != Tool::RandomNumberGeneration;
    if (needsInput) {
        rangeAnswer(QStringLiteral("input"), &p.input, tr("input range"), true, &problem);
    }
    const bool twoRanges = tool == Tool::FTest || tool == Tool::Regression || tool == Tool::TTestPaired || tool == Tool::TTestEqualVariances
        || tool == Tool::TTestUnequalVariances || tool == Tool::ZTest;
    if (problem.isEmpty() && twoRanges) {
        rangeAnswer(QStringLiteral("input2"), &p.input2, tool == Tool::Regression ? tr("Input X Range") : tr("Variable 2 Range"), true, &problem);
    }
    if (problem.isEmpty() && tool == Tool::Histogram) {
        rangeAnswer(QStringLiteral("bins"), &p.bins, tr("Bin Range"), false, &problem);
    }
    if (problem.isEmpty() && tool == Tool::RandomNumberGeneration && values.value(QStringLiteral("distribution")).toInt() == 6) {
        rangeAnswer(QStringLiteral("discrete"), &p.discrete, tr("value and probability range"), true, &problem);
    }
    if (!problem.isEmpty()) {
        return problem;
    }

    // ---- the options ----
    const auto number = [&](const QString &key, double fallback, const QString &label, bool allowEmpty = true) {
        bool good = true;
        const double v = numberOf(values, key, fallback, &good, allowEmpty);
        if (!good && problem.isEmpty()) {
            problem = tr("%1 needs a number.").arg(label);
        }
        return v;
    };
    p.byRows = values.value(QStringLiteral("grouped")).toInt() == 1;
    p.labels = values.value(QStringLiteral("labels")).toBool();
    if (has(values, QStringLiteral("alpha"))) {
        p.alpha = number(QStringLiteral("alpha"), 0.05, tr("Alpha"));
        if (problem.isEmpty() && !(p.alpha > 0.0 && p.alpha < 1.0)) {
            problem = tr("Alpha needs to be a number between 0 and 1.");
        }
    }
    const auto whole = [&](const QString &key, int fallback, const QString &label, int low, int high) {
        const double v = number(key, fallback, label);
        if (problem.isEmpty() && (!isWhole(v) || v < low || v > high)) {
            problem = tr("%1 needs a whole number from %2 to %3.").arg(label).arg(low).arg(high);
        }
        return int(v);
    };
    if (has(values, QStringLiteral("rowsPerSample"))) {
        p.rowsPerSample = whole(QStringLiteral("rowsPerSample"), 2, tr("Rows per sample"), 1, 1048576);
    }
    p.confidenceLevel = values.value(QStringLiteral("confidenceLevel")).toBool();
    if (tool == Tool::DescriptiveStatistics) {
        p.confidencePercent = number(QStringLiteral("confidencePercent"), 95.0, tr("The confidence level"));
        if (problem.isEmpty() && p.confidenceLevel && !(p.confidencePercent > 0.0 && p.confidencePercent < 100.0)) {
            problem = tr("The confidence level needs to be between 0 and 100 percent.");
        }
        p.kthLargest = values.value(QStringLiteral("kthLargest")).toBool();
        p.kthSmallest = values.value(QStringLiteral("kthSmallest")).toBool();
        p.kLargest = p.kthLargest ? whole(QStringLiteral("kLargest"), 1, tr("Kth Largest"), 1, 1048576) : 1;
        p.kSmallest = p.kthSmallest ? whole(QStringLiteral("kSmallest"), 1, tr("Kth Smallest"), 1, 1048576) : 1;
    }
    if (tool == Tool::ExponentialSmoothing) {
        p.damping = number(QStringLiteral("damping"), 0.3, tr("The damping factor"));
    }
    if (tool == Tool::MovingAverage) {
        p.interval = whole(QStringLiteral("interval"), 3, tr("The interval"), 1, 1048576);
    }
    p.standardErrors = values.value(QStringLiteral("standardErrors")).toBool();
    p.inverse = values.value(QStringLiteral("inverse")).toBool();
    p.pareto = values.value(QStringLiteral("pareto")).toBool();
    p.cumulativePercentage = values.value(QStringLiteral("cumulativePercentage")).toBool();
    if (tool == Tool::Regression) {
        p.constantIsZero = values.value(QStringLiteral("constantIsZero")).toBool();
        p.regressionConfidence = p.confidenceLevel ? number(QStringLiteral("regressionConfidence"), 95.0, tr("The confidence level")) : 95.0;
        if (problem.isEmpty() && !(p.regressionConfidence > 0.0 && p.regressionConfidence < 100.0)) {
            problem = tr("The confidence level needs to be between 0 and 100 percent.");
        }
        p.residuals = values.value(QStringLiteral("residuals")).toBool();
        p.standardizedResiduals = values.value(QStringLiteral("standardizedResiduals")).toBool();
    }
    if (has(values, QStringLiteral("hypothesizedDifference"))) {
        p.hypothesizedDifference = number(QStringLiteral("hypothesizedDifference"), 0.0, tr("The hypothesized mean difference"));
    }
    if (tool == Tool::ZTest) {
        p.variance1 = number(QStringLiteral("variance1"), 0.0, tr("The variance of variable 1"), false);
        p.variance2 = number(QStringLiteral("variance2"), 0.0, tr("The variance of variable 2"), false);
    }
    if (tool == Tool::Sampling) {
        p.periodic = values.value(QStringLiteral("method")).toInt() == 0;
        if (p.periodic) {
            p.period = whole(QStringLiteral("period"), 2, tr("The period"), 1, 1048576);
        } else {
            p.sampleSize = whole(QStringLiteral("sampleSize"), 10, tr("The number of samples"), 1, 1048576);
        }
    }
    if (tool == Tool::RandomNumberGeneration) {
        static const QStringList kinds{QStringLiteral("Uniform"), QStringLiteral("Normal"), QStringLiteral("Bernoulli"), QStringLiteral("Binomial"),
                                       QStringLiteral("Poisson"), QStringLiteral("Patterned"), QStringLiteral("Discrete")};
        p.variables = whole(QStringLiteral("variables"), 1, tr("The number of variables"), 1, 16384);
        p.numbers = whole(QStringLiteral("numbers"), 100, tr("The number of random numbers"), 1, 1048576);
        p.distribution = kinds.value(std::clamp(values.value(QStringLiteral("distribution")).toInt(), 0, int(kinds.size()) - 1));
        p.parameter1 = number(QStringLiteral("parameter1"), 0.0, tr("The first parameter"));
        p.parameter2 = number(QStringLiteral("parameter2"), 1.0, tr("The second parameter"));
        p.step = number(QStringLiteral("step"), 1.0, tr("The step"));
        p.repeatNumber = has(values, QStringLiteral("repeatNumber")) ? whole(QStringLiteral("repeatNumber"), 1, tr("The repeat count"), 1, 1048576) : 1;
        p.repeatSequence = has(values, QStringLiteral("repeatSequence")) ? whole(QStringLiteral("repeatSequence"), 1, tr("The sequence repeat count"), 1, 1048576) : 1;
    }
    if (tool == Tool::RandomNumberGeneration || (tool == Tool::Sampling && !p.periodic)) {
        const QString seedText = values.value(QStringLiteral("seed")).toString().trimmed();
        if (!seedText.isEmpty()) {
            const double seed = number(QStringLiteral("seed"), 0.0, tr("The random seed"));
            if (problem.isEmpty() && (!isWhole(seed) || seed < 0)) {
                problem = tr("The random seed needs a whole number of zero or more.");
            }
            p.seed = quint32(std::max(0.0, seed));
        }
    }
    if (!problem.isEmpty()) {
        return problem;
    }

    // ---- where the tables go ----
    const bool newSheet = values.value(QStringLiteral("outputMode"), 1).toInt() == 1;
    CellAddr place{0, 0};
    QString wantedName;
    if (newSheet) {
        wantedName = values.value(QStringLiteral("outputSheet")).toString().trimmed();
        if (document->refuseStructureChange()) {
            return {};
        }
        if (!wantedName.isEmpty() && document->workbook()->sheetIndex(wantedName) >= 0) {
            return tr("There is already a sheet named \"%1\". Choose another name.").arg(wantedName);
        }
    } else {
        CellRange target;
        rangeAnswer(QStringLiteral("outputRange"), &target, tr("Output Range"), true, &problem);
        if (!problem.isEmpty()) {
            return problem;
        }
        place = target.topLeft;
    }

    const qint32 source = document->activeSheet();
    QString error;
    CellRange written;
    document->editWorkbook(
        toolName,
        [&](Workbook &book, qint32 *active) {
            const ToolPak::Output output = ToolPak::run(tool, book, source, p);
            if (!output.error.isEmpty()) {
                return output.error;
            }
            qint32 target = source;
            if (newSheet) {
                QString name = wantedName;
                for (int n = 1; name.isEmpty() || book.sheetIndex(name) >= 0; ++n) {
                    name = QStringLiteral("Sheet%1").arg(n);
                }
                // Before the sheet that is open: where Worksheets.Add puts it.
                if (!insertSheetAt(book, source, name)) {
                    return QObject::tr("The new worksheet could not be added.");
                }
                target = source;
                *active = target;
            } else {
                qint32 width = 0;
                for (const QList<Value> &row : output.grid) {
                    width = std::max(width, qint32(row.size()));
                }
                const CellRange rect{place, {place.row + qint32(output.grid.size()) - 1, place.col + std::max<qint32>(1, width) - 1}};
                if (rect.bottomRight.row >= Sheet::kMaxRows || rect.bottomRight.col >= Sheet::kMaxCols) {
                    return QObject::tr("The results do not fit on the sheet from that cell. Choose an earlier output cell.");
                }
                if (const std::optional<CellAddr> clash = firstOccupied(book.sheetAt(target), rect)) {
                    return QObject::tr("The results would replace the data in %1. Choose an empty place, or a new worksheet.")
                        .arg(addrText(*clash, false, false));
                }
            }
            written = ToolPak::writeToolOutput(book, target, place, output);
            sizeLabelColumns(&book.sheetAt(target), written, output);
            return QString();
        },
        newSheet, &error);
    if (!error.isEmpty()) {
        return error;
    }
    m_host->goToRange(RangeRef{QString(), written});
    m_host->showStatusMessage(tr("%1 wrote its tables to %2.").arg(toolName, rangeText(written, false)), 7000);
    return {};
}

} // namespace QindaOffice::Apps::QindaCalc
