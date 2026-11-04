// SPDX-License-Identifier: GPL-3.0-or-later
// The arithmetic AutoFill and the Series dialog share (fill_series.h): rounding
// to Excel's 15 digits, the least-squares line, numeric trends, calendar steps.

#include "fill_math.h"

#include "functions/functions.h"

#include <QDate>

#include <cmath>

namespace QindaOffice::Calc::FillMath {

double clean(double value)
{
    if (!std::isfinite(value)) {
        return value;
    }
    return QString::number(value, 'g', 15).toDouble();
}

Value numberValue(double value)
{
    return Value(clean(value));
}

// ---- regression ----------------------------------------------------------------

// Least squares through (0, y0), (1, y1), ...; one point is a flat line.
Line fitLine(const QList<double> &y)
{
    Line line;
    const double n = double(y.size());
    if (y.isEmpty()) {
        return line;
    }
    if (y.size() == 1) {
        line.intercept = y.first();
        return line;
    }
    double sx = 0;
    double sy = 0;
    double sxy = 0;
    double sxx = 0;
    for (qsizetype i = 0; i < y.size(); ++i) {
        sx += double(i);
        sy += y.at(i);
        sxy += double(i) * y.at(i);
        sxx += double(i) * double(i);
    }
    const double denominator = n * sxx - sx * sx;
    line.slope = denominator == 0 ? 0 : (n * sxy - sx * sy) / denominator;
    line.intercept = (sy - line.slope * sx) / n;
    return line;
}


QList<Value> numberTrend(const QList<double> &y, qint32 count, bool growth, double singleStep)
{
    QList<Value> out;
    const qint32 n = qint32(y.size());
    if (n == 1) {
        for (qint32 i = 1; i <= count; ++i) {
            out.append(numberValue(growth ? y.first() * std::pow(singleStep, i) : y.first() + singleStep * i));
        }
        return out;
    }
    bool positive = true;
    for (const double v : y) {
        positive = positive && v > 0;
    }
    if (growth && positive) {
        QList<double> logs;
        for (const double v : y) {
            logs.append(std::log(v));
        }
        const Line line = fitLine(logs);
        for (qint32 i = 0; i < count; ++i) {
            out.append(numberValue(std::exp(line.at(double(n + i)))));
        }
        return out;
    }
    const Line line = fitLine(y);
    for (qint32 i = 0; i < count; ++i) {
        out.append(numberValue(line.at(double(n + i))));
    }
    return out;
}


// Whole months between two dates on the same day of the month (or both on a
// month's last day); nullopt otherwise.
std::optional<int> wholeMonthsBetween(double a, double b)
{
    const QDate da = dateFromSerial(a);
    const QDate db = dateFromSerial(b);
    const bool lastA = da.day() == da.daysInMonth();
    const bool lastB = db.day() == db.daysInMonth();
    if (da.day() != db.day() && !(lastA && lastB)) {
        return std::nullopt;
    }
    return (db.year() - da.year()) * 12 + (db.month() - da.month());
}

QDate addWeekdays(QDate date, int steps)
{
    const int direction = steps < 0 ? -1 : 1;
    int remaining = std::abs(steps);
    while (remaining > 0) {
        date = date.addDays(direction);
        if (date.dayOfWeek() < 6) {
            --remaining;
        }
    }
    return date;
}

// start + n units of `unit`, keeping the time of day.
double dateAdvance(double start, FillKind unit, qint64 n)
{
    const double whole = std::floor(start);
    const double fraction = start - whole;
    const QDate date = dateFromSerial(whole);
    QDate result;
    switch (unit) {
    case FillKind::Weekdays:
        result = addWeekdays(date, int(n));
        break;
    case FillKind::Months:
        result = date.addMonths(int(n));
        break;
    case FillKind::Years:
        result = date.addYears(int(n));
        break;
    default:
        return clean(start + double(n));
    }
    return serialFromDate(result) + fraction;
}


} // namespace QindaOffice::Calc::FillMath
