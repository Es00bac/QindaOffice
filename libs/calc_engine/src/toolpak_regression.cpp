// SPDX-License-Identifier: GPL-3.0-or-later
// The Analysis ToolPak's Regression tool (toolpak.h, M108, D-125): SUMMARY
// OUTPUT with the regression statistics, the ANOVA table, the coefficient
// table (the 95% interval always, and the chosen level beside it) and, when
// asked, RESIDUAL OUTPUT with the predictions, residuals and standardized
// residuals — over the same least-squares fit LINEST uses.

#include "toolpak_internal.h"

#include "functions/regression_fit.h"
#include "workbook.h"

namespace QindaOffice::Calc::ToolPak::Detail {

namespace {

Output refuse(const QString &message)
{
    Output out;
    out.error = message;
    return out;
}

Value maybe(double v)
{
    return std::isnan(v) || std::isinf(v) ? Value(Err::Num) : num(v);
}

} // namespace

Output runRegression(const Workbook &book, qint32 sheet, const Params &p)
{
    if (!p.input.isValid() || !p.input2.isValid()) {
        return refuse(QStringLiteral("Choose an Input Y Range and an Input X Range."));
    }
    if (p.input.topLeft.col != p.input.bottomRight.col) {
        return refuse(QStringLiteral("The Input Y Range must be a single column."));
    }
    const Block ys = readPaired(book, sheet, p.input, false, p.labels);
    const Block xs = readPaired(book, sheet, p.input2, false, p.labels);
    if (!ys.error.isEmpty() || !xs.error.isEmpty()) {
        return refuse(!ys.error.isEmpty() ? ys.error : xs.error);
    }
    const QVector<double> &y = ys.series.first().values;
    const int k = int(xs.series.size());
    const qsizetype n = y.size();
    if (xs.series.first().values.size() != n) {
        return refuse(QStringLiteral("The Input Y Range and the Input X Range must have the same number of rows."));
    }
    const bool constant = !p.constantIsZero;
    if (n <= k + (constant ? 1 : 0)) {
        return refuse(QStringLiteral("There are not enough observations for this many X variables."));
    }
    QVector<QVector<double>> columns;
    for (const Series &s : xs.series) {
        columns.append(s.values);
    }
    const Stats::LinearFit fit = Stats::fitLeastSquares(y, columns, constant);
    if (fit.retained < k) {
        return refuse(QStringLiteral("The X variables are collinear: one is a combination of the others."));
    }
    const double dfResidual = double(fit.df);
    const double ssResidual = fit.ssResidual;
    const double ssTotal = fit.ssTotal;
    const double ssRegression = ssTotal - ssResidual;
    const double r2 = fit.rSquared();
    const double totalDf = double(n) - (constant ? 1.0 : 0.0);
    const double msRegression = ssRegression / double(k);
    const double msResidual = ssResidual / dfResidual;
    const double f = msRegression / msResidual;
    const double adjusted = 1.0 - (1.0 - r2) * totalDf / dfResidual;

    Output out;
    append(&out.grid, {text(QStringLiteral("SUMMARY OUTPUT"))});
    append(&out.grid, {});
    append(&out.grid, {text(QStringLiteral("Regression Statistics"))});
    append(&out.grid, {text(QStringLiteral("Multiple R")), num(std::sqrt(r2))});
    append(&out.grid, {text(QStringLiteral("R Square")), num(r2)});
    append(&out.grid, {text(QStringLiteral("Adjusted R Square")), num(adjusted)});
    append(&out.grid, {text(QStringLiteral("Standard Error")), num(std::sqrt(msResidual))});
    append(&out.grid, {text(QStringLiteral("Observations")), num(double(n))});
    append(&out.grid, {});
    append(&out.grid, {text(QStringLiteral("ANOVA"))});
    append(&out.grid, {blank(), text(QStringLiteral("df")), text(QStringLiteral("SS")), text(QStringLiteral("MS")), text(QStringLiteral("F")),
                       text(QStringLiteral("Significance F"))});
    append(&out.grid, {text(QStringLiteral("Regression")), num(k), num(ssRegression), num(msRegression), num(f), num(fRight(f, k, dfResidual))});
    append(&out.grid, {text(QStringLiteral("Residual")), num(dfResidual), num(ssResidual), num(msResidual)});
    append(&out.grid, {text(QStringLiteral("Total")), num(totalDf), num(ssTotal)});
    append(&out.grid, {});

    // The coefficient table: the intercept, then the X variables.
    const double level = p.regressionConfidence / 100.0;
    const double crit95 = studentCritical(0.025, dfResidual);
    const double critLevel = studentCritical((1.0 - level) / 2.0, dfResidual);
    const QString levelText = QString::number(p.regressionConfidence, 'f', 1);
    append(&out.grid, {blank(), text(QStringLiteral("Coefficients")), text(QStringLiteral("Standard Error")), text(QStringLiteral("t Stat")),
                       text(QStringLiteral("P-value")), text(QStringLiteral("Lower 95%")), text(QStringLiteral("Upper 95%")),
                       text(QStringLiteral("Lower %1%").arg(levelText)), text(QStringLiteral("Upper %1%").arg(levelText))});
    const auto coefficientRow = [&](const QString &name, int index, bool isConstant) {
        if (isConstant && !constant) {
            return Row{text(name), num(0.0), notAvailable(), notAvailable(), notAvailable(), notAvailable(), notAvailable(), notAvailable(),
                       notAvailable()};
        }
        const double b = fit.coefficient.at(index);
        const double se = fit.standardError.at(index);
        const double t = b / se;
        const double pvalue = 2.0 * studentRight(std::abs(t), dfResidual);
        return Row{text(name), num(b), maybe(se), maybe(t), maybe(pvalue), maybe(b - crit95 * se), maybe(b + crit95 * se),
                   maybe(b - critLevel * se), maybe(b + critLevel * se)};
    };
    append(&out.grid, coefficientRow(QStringLiteral("Intercept"), k, true));
    for (int j = 0; j < k; ++j) {
        append(&out.grid, coefficientRow(p.labels ? xs.series.at(j).label : QStringLiteral("X Variable %1").arg(j + 1), j, false));
    }

    if (p.residuals || p.standardizedResiduals) {
        append(&out.grid, {});
        append(&out.grid, {});
        append(&out.grid, {text(QStringLiteral("RESIDUAL OUTPUT"))});
        append(&out.grid, {});
        Row header{text(QStringLiteral("Observation")),
                   text(p.labels ? QStringLiteral("Predicted %1").arg(ys.series.first().label) : QStringLiteral("Predicted Y")),
                   text(QStringLiteral("Residuals"))};
        if (p.standardizedResiduals) {
            header.append(text(QStringLiteral("Standard Residuals")));
        }
        append(&out.grid, header);
        const double sd = std::sqrt(ssResidual / (double(n) - 1.0));
        for (qsizetype i = 0; i < n; ++i) {
            QVector<double> point;
            for (int j = 0; j < k; ++j) {
                point.append(columns.at(j).at(i));
            }
            const double predicted = fit.predict(point);
            Row row{num(double(i + 1)), num(predicted), num(y.at(i) - predicted)};
            if (p.standardizedResiduals) {
                row.append(num((y.at(i) - predicted) / sd));
            }
            append(&out.grid, row);
        }
    }
    return out;
}

} // namespace QindaOffice::Calc::ToolPak::Detail
