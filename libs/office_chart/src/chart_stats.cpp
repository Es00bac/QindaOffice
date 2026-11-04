// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_stats.h"

#include "chart_numfmt.h"

#include <algorithm>
#include <cmath>

namespace QindaOffice::Chart {

namespace {

using Format = std::function<QString(double, const QString &)>;

struct Points {
    QList<double> x, y;
};

Points cleaned(const QList<double> &x, const QList<double> &y, bool needPositiveX, bool needPositiveY)
{
    Points out;
    const int n = int(qMin(x.size(), y.size()));
    for (int i = 0; i < n; ++i) {
        if (!std::isfinite(x.at(i)) || !std::isfinite(y.at(i))) {
            continue;
        }
        if ((needPositiveX && x.at(i) <= 0) || (needPositiveY && y.at(i) <= 0)) {
            continue;
        }
        out.x.append(x.at(i));
        out.y.append(y.at(i));
    }
    return out;
}

// Least squares polynomial c0 + c1 x + ... + cn x^n through the points;
// `fixed0` pins c0. Solved on x scaled to [-1, 1] for conditioning.
bool polyFit(const Points &p, int order, const std::optional<double> &fixed0, QList<double> *coefficients)
{
    const int first = fixed0 ? 1 : 0;
    const int unknowns = order + 1 - first;
    if (p.x.size() < unknowns || unknowns < 1) {
        return false;
    }
    double scale = 0;
    for (const double x : p.x) {
        scale = qMax(scale, std::abs(x));
    }
    if (scale == 0) {
        scale = 1;
    }
    QList<QList<long double>> a(unknowns, QList<long double>(unknowns + 1, 0));
    for (int k = 0; k < p.x.size(); ++k) {
        const long double x = p.x.at(k) / scale;
        const long double y = p.y.at(k) - (fixed0 ? *fixed0 : 0.0);
        QList<long double> powers(2 * order + 1, 1);
        for (int e = 1; e < powers.size(); ++e) {
            powers[e] = powers.at(e - 1) * x;
        }
        for (int r = 0; r < unknowns; ++r) {
            for (int c = 0; c < unknowns; ++c) {
                a[r][c] += powers.at(r + first + c + first);
            }
            a[r][unknowns] += y * powers.at(r + first);
        }
    }
    for (int col = 0; col < unknowns; ++col) {
        int pivot = col;
        for (int r = col + 1; r < unknowns; ++r) {
            if (std::abs(a.at(r).at(col)) > std::abs(a.at(pivot).at(col))) {
                pivot = r;
            }
        }
        if (std::abs(a.at(pivot).at(col)) < 1e-18L) {
            return false;
        }
        std::swap(a[col], a[pivot]);
        for (int r = 0; r < unknowns; ++r) {
            if (r == col) {
                continue;
            }
            const long double f = a.at(r).at(col) / a.at(col).at(col);
            for (int c = col; c <= unknowns; ++c) {
                a[r][c] -= f * a.at(col).at(c);
            }
        }
    }
    coefficients->assign(order + 1, 0.0);
    if (fixed0) {
        (*coefficients)[0] = *fixed0;
    }
    for (int i = 0; i < unknowns; ++i) {
        const int power = i + first;
        (*coefficients)[power] = double(a.at(i).at(unknowns) / a.at(i).at(i) / std::pow(static_cast<long double>(scale), power));
    }
    return true;
}

double rSquaredOf(const Points &p, const std::function<double(double)> &model)
{
    double meanY = 0;
    for (const double y : p.y) {
        meanY += y;
    }
    meanY /= p.y.size();
    double total = 0;
    double residual = 0;
    for (int i = 0; i < p.x.size(); ++i) {
        const double r = p.y.at(i) - model(p.x.at(i));
        residual += r * r;
        total += (p.y.at(i) - meanY) * (p.y.at(i) - meanY);
    }
    return total > 0 ? 1.0 - residual / total : 1.0;
}

QString sign(double value, const Format &format)
{
    const QString text = format ? format(std::abs(value), QString()) : QString::number(std::abs(value), 'g', 5);
    return QStringLiteral(" %1 %2").arg(value < 0 ? QStringLiteral("−") : QStringLiteral("+"), text);
}

QString number(double value, const Format &format)
{
    return format ? format(value, QString()) : QString::number(value, 'g', 5);
}

QString superscript(int n)
{
    static const QChar digits[] = {u'⁰', u'¹', u'²', u'³', u'⁴', u'⁵', u'⁶', u'⁷', u'⁸', u'⁹'};
    QString out;
    for (const QChar d : QString::number(n)) {
        out += digits[d.digitValue()];
    }
    return out;
}

} // namespace

double mean(const QList<double> &values)
{
    double sum = 0;
    int n = 0;
    for (const double v : values) {
        if (std::isfinite(v)) {
            sum += v;
            ++n;
        }
    }
    return n > 0 ? sum / n : 0.0;
}

double standardDeviation(const QList<double> &values)
{
    const double m = mean(values);
    double sum = 0;
    int n = 0;
    for (const double v : values) {
        if (std::isfinite(v)) {
            sum += (v - m) * (v - m);
            ++n;
        }
    }
    return n > 1 ? std::sqrt(sum / (n - 1)) : 0.0;
}

double standardError(const QList<double> &values)
{
    int n = 0;
    for (const double v : values) {
        n += std::isfinite(v) ? 1 : 0;
    }
    return n > 0 ? standardDeviation(values) / std::sqrt(double(n)) : 0.0;
}

Fit fitTrendline(const Trendline &line, const QList<double> &xs, const QList<double> &ys, const Format &format)
{
    Fit fit;
    const QString type = line.type;
    if (type == u"movingAvg") {
        fit.ok = true;
        return fit;
    }
    const bool logX = type == u"log" || type == u"power";
    const bool logY = type == u"exp" || type == u"power";
    const Points p = cleaned(xs, ys, logX, logY);
    if (p.x.size() < 2) {
        return fit;
    }
    if (type == u"linear" || type == u"poly") {
        const int order = type == u"linear" ? 1 : line.order;
        QList<double> c;
        if (!polyFit(p, order, line.intercept, &c)) {
            return fit;
        }
        fit.coefficients = c;
        fit.evaluate = [c](double x) {
            double y = 0;
            for (int i = int(c.size()) - 1; i >= 0; --i) {
                y = y * x + c.at(i);
            }
            return y;
        };
        fit.rSquared = rSquaredOf(p, fit.evaluate);
        QString text = QStringLiteral("y = ");
        bool first = true;
        for (int power = order; power >= 0; --power) {
            const double coefficient = c.at(power);
            if (coefficient == 0 && !(power == 0 && first)) {
                continue;
            }
            QString term;
            if (power == 0) {
                term = number(std::abs(coefficient), format);
            } else {
                const QString x = power == 1 ? QStringLiteral("x") : QStringLiteral("x") + superscript(power);
                term = (std::abs(coefficient) == 1 ? QString() : number(std::abs(coefficient), format)) + x;
            }
            if (first) {
                text += (coefficient < 0 ? QStringLiteral("−") : QString()) + term;
                first = false;
            } else {
                text += QStringLiteral(" %1 %2").arg(coefficient < 0 ? QStringLiteral("−") : QStringLiteral("+"), term);
            }
        }
        fit.equation = text;
        fit.ok = true;
        return fit;
    }
    // The three log-transformed families: a straight line through
    // (f(x), g(y)).
    Points t;
    for (int i = 0; i < p.x.size(); ++i) {
        t.x.append(logX ? std::log(p.x.at(i)) : p.x.at(i));
        t.y.append(logY ? std::log(p.y.at(i)) : p.y.at(i));
    }
    std::optional<double> fixed;
    if (line.intercept) {
        if (logY && *line.intercept <= 0) {
            return fit;
        }
        fixed = logY ? std::log(*line.intercept) : *line.intercept;
    }
    QList<double> c;
    if (!polyFit(t, 1, fixed, &c)) {
        return fit;
    }
    const double a = c.at(0);
    const double b = c.at(1);
    fit.coefficients = {a, b};
    if (type == u"exp") {
        fit.evaluate = [a, b](double x) { return std::exp(a) * std::exp(b * x); };
        fit.equation = QStringLiteral("y = %1e^%2x").arg(number(std::exp(a), format), number(b, format));
    } else if (type == u"log") {
        fit.evaluate = [a, b](double x) { return b * std::log(x) + a; };
        fit.equation = QStringLiteral("y = %1ln(x)%2").arg(number(b, format), sign(a, format));
    } else { // power
        fit.evaluate = [a, b](double x) { return std::exp(a) * std::pow(x, b); };
        fit.equation = QStringLiteral("y = %1x^%2").arg(number(std::exp(a), format), number(b, format));
    }
    // R² of the transformed straight-line fit, as Excel reports it.
    fit.rSquared = rSquaredOf(t, [a, b](double x) { return a + b * x; });
    fit.ok = true;
    return fit;
}

QList<QPointF> trendlinePoints(const Trendline &line, const Fit &fit, const QList<double> &xs, const QList<double> &ys, int steps)
{
    QList<QPointF> out;
    const int n = int(qMin(xs.size(), ys.size()));
    if (line.type == u"movingAvg") {
        const int period = qMax(2, line.period);
        QList<QPointF> pts;
        for (int i = 0; i < n; ++i) {
            if (std::isfinite(xs.at(i)) && std::isfinite(ys.at(i))) {
                pts.append({xs.at(i), ys.at(i)});
            }
        }
        for (int i = period - 1; i < pts.size(); ++i) {
            double sum = 0;
            for (int k = 0; k < period; ++k) {
                sum += pts.at(i - k).y();
            }
            out.append({pts.at(i).x(), sum / period});
        }
        return out;
    }
    if (!fit.ok || !fit.evaluate) {
        return out;
    }
    double lo = std::numeric_limits<double>::infinity();
    double hi = -std::numeric_limits<double>::infinity();
    for (int i = 0; i < n; ++i) {
        if (std::isfinite(xs.at(i))) {
            lo = qMin(lo, xs.at(i));
            hi = qMax(hi, xs.at(i));
        }
    }
    if (!std::isfinite(lo) || !std::isfinite(hi)) {
        return out;
    }
    lo -= line.backward;
    hi += line.forward;
    const bool positiveOnly = line.type == u"log" || line.type == u"power";
    if (positiveOnly && lo <= 0) {
        lo = qMin(hi * 1e-3, 1e-9);
        if (lo <= 0) {
            lo = 1e-9;
        }
    }
    const int segments = qMax(2, steps);
    for (int i = 0; i <= segments; ++i) {
        const double x = lo + (hi - lo) * i / segments;
        const double y = fit.evaluate(x);
        if (std::isfinite(y)) {
            out.append({x, y});
        }
    }
    return out;
}

QString trendlineName(const Trendline &line, const QString &seriesName)
{
    if (!line.name.isEmpty()) {
        return line.name;
    }
    QString kind;
    if (line.type == u"linear") {
        kind = QStringLiteral("Linear");
    } else if (line.type == u"exp") {
        kind = QStringLiteral("Exponential");
    } else if (line.type == u"log") {
        kind = QStringLiteral("Logarithmic");
    } else if (line.type == u"poly") {
        kind = QStringLiteral("Poly. (%1)").arg(seriesName);
        return kind;
    } else if (line.type == u"power") {
        kind = QStringLiteral("Power");
    } else {
        return QStringLiteral("%1 Per. Mov. Avg. (%2)").arg(line.period).arg(seriesName);
    }
    return QStringLiteral("%1 (%2)").arg(kind, seriesName);
}

QString trendlineLabelText(const Trendline &line, const Fit &fit, const Format &format)
{
    QStringList lines;
    if (line.displayEquation && !fit.equation.isEmpty()) {
        lines.append(fit.equation);
    }
    if (line.displayRSquared && fit.ok && line.type != u"movingAvg") {
        lines.append(QStringLiteral("R² = %1").arg(format ? format(fit.rSquared, QString()) : QString::number(fit.rSquared, 'g', 5)));
    }
    return lines.join(QLatin1Char('\n'));
}

ErrorAmounts errorAmounts(const ErrorBars &bars, const QList<double> &values)
{
    ErrorAmounts out;
    const int n = int(values.size());
    out.plus.assign(n, kNaN);
    out.minus.assign(n, kNaN);
    const bool plus = bars.barType != u"minus";
    const bool minus = bars.barType != u"plus";
    double constant = 0;
    if (bars.valueType == u"stdDev") {
        constant = bars.value * standardDeviation(values);
    } else if (bars.valueType == u"stdErr") {
        constant = standardError(values);
    } else if (bars.valueType == u"fixedVal") {
        constant = bars.value;
    }
    for (int i = 0; i < n; ++i) {
        if (!std::isfinite(values.at(i))) {
            continue;
        }
        double amount = constant;
        if (bars.valueType == u"percentage") {
            amount = std::abs(values.at(i)) * bars.value / 100.0;
        }
        if (bars.valueType == u"cust") {
            const double p = i < bars.plus.size() ? bars.plus.at(i) : kNaN;
            const double m = i < bars.minus.size() ? bars.minus.at(i) : kNaN;
            out.plus[i] = plus && std::isfinite(p) ? p : (plus ? 0.0 : kNaN);
            out.minus[i] = minus && std::isfinite(m) ? m : (minus ? 0.0 : kNaN);
            continue;
        }
        out.plus[i] = plus ? amount : kNaN;
        out.minus[i] = minus ? amount : kNaN;
    }
    return out;
}

} // namespace QindaOffice::Chart
