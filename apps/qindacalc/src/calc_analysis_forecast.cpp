// SPDX-License-Identifier: GPL-3.0-or-later
// Data ▸ Forecast Sheet's dialog model (calc_analysis.h, M108, D-125). The
// forecasting is calc_engine's (forecast_sheet.h); this file reads the
// selection into the two ranges, turns the dialog's answers into options and
// makes the new sheet as one undo step.

#include "calc_analysis.h"

#include "calc_data_support.h"
#include "calc_host.h"

#include "forecast_sheet.h"
#include "functions/functions.h"
#include "sheet.h"
#include "sort_range.h"

#include <QDate>
#include <QLocale>

#include <cmath>
#include <limits>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace DataSupport;

namespace {

// A range typed in the dialog, on the active sheet (a qualifier naming
// another sheet is Excel's "reference is not valid" here too: the new sheet
// reads the history from where the dialog was opened).
std::optional<CellRange> sheetRange(const QString &text, const QString &activeName)
{
    QString sheetName;
    const std::optional<CellRange> range = parseRange(text, &sheetName);
    if (!range.has_value() || (!sheetName.isEmpty() && sheetName.compare(activeName, Qt::CaseInsensitive) != 0)) {
        return std::nullopt;
    }
    return range;
}

bool isLine(const CellRange &range)
{
    return range.topLeft.row == range.bottomRight.row || range.topLeft.col == range.bottomRight.col;
}

QVariant optionalNumber(const std::optional<double> &value)
{
    return value.has_value() ? QVariant(*value) : QVariant();
}

} // namespace

double CalcAnalysis::timeFromText(const QString &text) const
{
    const QString trimmed = text.trimmed();
    bool ok = false;
    const double number = QLocale().toDouble(trimmed, &ok);
    if (ok) {
        return number;
    }
    const double plain = trimmed.toDouble(&ok);
    if (ok) {
        return plain;
    }
    QDate date = QDate::fromString(trimmed, Qt::ISODate);
    const QLocale locale;
    for (const QLocale::FormatType format : {QLocale::ShortFormat, QLocale::LongFormat}) {
        if (!date.isValid()) {
            date = locale.toDate(trimmed, format);
        }
    }
    for (const char *pattern : {"M/d/yyyy", "d MMM yyyy", "MMM d, yyyy", "d/M/yyyy", "yyyy/M/d"}) {
        if (!date.isValid()) {
            date = QDate::fromString(trimmed, QString::fromLatin1(pattern));
        }
    }
    return date.isValid() ? serialFromDate(date) : std::numeric_limits<double>::quiet_NaN();
}

QString CalcAnalysis::timeToText(double serial, bool dates) const
{
    if (dates) {
        return dateFromSerial(std::floor(serial)).toString(Qt::ISODate);
    }
    return QString::number(serial, 'g', 15);
}

QVariantMap CalcAnalysis::forecastDefaults(const QString &timelineText, const QString &valuesText) const
{
    QVariantMap out{{QStringLiteral("ok"), false}, {QStringLiteral("timeline"), timelineText}, {QStringLiteral("values"), valuesText}};
    const std::optional<CellRange> timeline = sheetRange(timelineText, m_host->sheet().name());
    const std::optional<CellRange> values = sheetRange(valuesText, m_host->sheet().name());
    if (!timeline.has_value() || !values.has_value() || !isLine(*timeline) || !isLine(*values)) {
        out.insert(QStringLiteral("error"), tr("Give the timeline and the values each as one row or one column of cells."));
        return out;
    }
    const ForecastDefaults d = CalcEng::forecastDefaults(*m_host->spreadsheetDocument()->workbook(), m_host->spreadsheetDocument()->activeSheet(),
                                                         *timeline, *values);
    if (!d.error.isEmpty()) {
        out.insert(QStringLiteral("error"), d.error);
        return out;
    }
    out.insert(QStringLiteral("ok"), true);
    out.insert(QStringLiteral("dates"), d.dates);
    out.insert(QStringLiteral("last"), d.last);
    out.insert(QStringLiteral("lastText"), timeToText(d.last, d.dates));
    out.insert(QStringLiteral("end"), d.end);
    out.insert(QStringLiteral("endText"), timeToText(d.end, d.dates));
    out.insert(QStringLiteral("step"), d.step);
    out.insert(QStringLiteral("monthly"), d.monthly);
    out.insert(QStringLiteral("points"), d.points);
    out.insert(QStringLiteral("seasonality"), d.seasonality);
    return out;
}

QVariantMap CalcAnalysis::forecastState() const
{
    const Workbook &book = *m_host->spreadsheetDocument()->workbook();
    const qint32 sheetIndex = m_host->spreadsheetDocument()->activeSheet();
    CellRange region = m_host->selection();
    if (region.cellCount() <= 1) {
        region = sortRangeAround(book, sheetIndex, m_host->cursor());
    }
    const qint32 rows = region.bottomRight.row - region.topLeft.row + 1;
    const qint32 cols = region.bottomRight.col - region.topLeft.col + 1;
    CellRange timeline;
    CellRange values;
    if (rows == 2 && cols > 2) {
        // Two rows: the timeline over the values.
        timeline = {region.topLeft, {region.topLeft.row, region.bottomRight.col}};
        values = {{region.bottomRight.row, region.topLeft.col}, region.bottomRight};
    } else if (cols >= 2 && rows >= 3) {
        // Two columns: the timeline first, then the values.
        timeline = {region.topLeft, {region.bottomRight.row, region.topLeft.col}};
        values = {{region.topLeft.row, region.topLeft.col + 1}, {region.bottomRight.row, region.topLeft.col + 1}};
    } else {
        return {{QStringLiteral("ok"), false},
                {QStringLiteral("timeline"), QString()},
                {QStringLiteral("values"), QString()},
                {QStringLiteral("error"), tr("Select two columns (or two rows) of data: the dates or numbers of the timeline first, then the values.")}};
    }
    return forecastDefaults(rangeText(timeline), rangeText(values));
}

namespace {

// The dialog's answers as engine options; "" or what is wrong.
QString optionsFrom(const QVariantMap &answer, const CalcAnalysis &analysis, const QString &sheetName, ForecastSheetOptions *out)
{
    const std::optional<CellRange> timeline = sheetRange(answer.value(QStringLiteral("timeline")).toString(), sheetName);
    const std::optional<CellRange> values = sheetRange(answer.value(QStringLiteral("values")).toString(), sheetName);
    if (!timeline.has_value() || !values.has_value() || !isLine(*timeline) || !isLine(*values)) {
        return QObject::tr("Give the timeline and the values each as one row or one column of cells on this sheet.");
    }
    out->timeline = *timeline;
    out->values = *values;
    const double end = analysis.timeFromText(answer.value(QStringLiteral("end")).toString());
    if (std::isnan(end)) {
        return QObject::tr("The Forecast End needs a date or a number.");
    }
    out->forecastEnd = end;
    const QString start = answer.value(QStringLiteral("start")).toString().trimmed();
    if (!start.isEmpty()) {
        const double at = analysis.timeFromText(start);
        if (std::isnan(at)) {
            return QObject::tr("The Forecast Start needs a date or a number.");
        }
        out->forecastStart = at;
    }
    out->showInterval = answer.value(QStringLiteral("interval"), true).toBool();
    out->confidence = answer.value(QStringLiteral("confidence"), 95.0).toDouble() / 100.0;
    // Seasonality: detect automatically (1) or set manually (0 none, n >= 2).
    out->seasonality = answer.value(QStringLiteral("seasonalityAuto"), true).toBool()
        ? 1
        : answer.value(QStringLiteral("seasonality"), 0).toInt();
    out->statistics = answer.value(QStringLiteral("statistics")).toBool();
    out->dataCompletion = answer.value(QStringLiteral("completion"), 1).toInt() == 0 ? 0 : 1;
    out->aggregation = qBound(1, answer.value(QStringLiteral("aggregation"), 1).toInt(), 7);
    out->columnChart = answer.value(QStringLiteral("columnChart")).toBool();
    return {};
}

} // namespace

QVariantMap CalcAnalysis::forecastPreview(const QVariantMap &answer) const
{
    ForecastSheetOptions options;
    const QString problem = optionsFrom(answer, *this, m_host->sheet().name(), &options);
    if (!problem.isEmpty()) {
        return {{QStringLiteral("error"), problem}};
    }
    const ForecastPreview preview = CalcEng::forecastPreview(*m_host->spreadsheetDocument()->workbook(), m_host->spreadsheetDocument()->activeSheet(),
                                                             options);
    if (!preview.error.isEmpty()) {
        return {{QStringLiteral("error"), preview.error}};
    }
    QVariantList at;
    QVariantList history;
    QVariantList forecast;
    QVariantList lower;
    QVariantList upper;
    for (const ForecastPreviewRow &row : preview.rows) {
        at.append(row.at);
        history.append(optionalNumber(row.history));
        forecast.append(optionalNumber(row.forecast));
        lower.append(optionalNumber(row.lower));
        upper.append(optionalNumber(row.upper));
    }
    return {{QStringLiteral("error"), QString()}, {QStringLiteral("at"), at},         {QStringLiteral("history"), history},
            {QStringLiteral("forecast"), forecast}, {QStringLiteral("lower"), lower}, {QStringLiteral("upper"), upper},
            {QStringLiteral("forecastRows"), preview.forecastRows}};
}

QString CalcAnalysis::createForecast(const QVariantMap &answer)
{
    SpreadsheetDocument *document = m_host->spreadsheetDocument();
    ForecastSheetOptions options;
    QString problem = optionsFrom(answer, *this, m_host->sheet().name(), &options);
    if (!problem.isEmpty()) {
        return problem;
    }
    // A protected workbook structure refuses a new sheet (Excel: "Protect Workbook").
    if (document->refuseStructureChange()) {
        return {};
    }
    const qint32 source = document->activeSheet();
    QString error;
    document->editWorkbook(
        tr("Forecast Sheet"),
        [&options, source](Workbook &book, qint32 *active) {
            const ForecastSheetResult made = makeForecastSheet(book, source, options);
            if (!made.error.isEmpty()) {
                return made.error;
            }
            *active = made.sheet;
            return QString();
        },
        true, &error);
    if (error.isEmpty()) {
        m_host->showStatusMessage(tr("Forecast Sheet made a new sheet with the history and the forecast."), 7000);
    }
    return error;
}

} // namespace QindaOffice::Apps::QindaCalc
