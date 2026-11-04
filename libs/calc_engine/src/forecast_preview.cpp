// SPDX-License-Identifier: GPL-3.0-or-later
// The Forecast Sheet dialog's preview (forecast_sheet.h, M108, D-125).

#include "forecast_sheet.h"

#include "sheet.h"
#include "workbook.h"

#include <cmath>

namespace QindaOffice::Calc {

namespace {

// The cells of a column (or a row) range in order.
QList<CellAddr> cellsInOrder(const CellRange &range)
{
    QList<CellAddr> out;
    if (range.topLeft.row == range.bottomRight.row) {
        for (qint32 c = range.topLeft.col; c <= range.bottomRight.col; ++c) {
            out.append({range.topLeft.row, c});
        }
    } else {
        for (qint32 r = range.topLeft.row; r <= range.bottomRight.row; ++r) {
            out.append({r, range.topLeft.col});
        }
    }
    return out;
}

std::optional<double> numberAt(const Workbook &book, qint32 sheet, qint32 row, qint32 col)
{
    const Value v = book.cellValue(sheet, row, col);
    return isNumber(v) ? std::optional<double>(toNumber(v).value_or(0.0)) : std::nullopt;
}

} // namespace

ForecastPreview forecastPreview(const Workbook &book, qint32 sheet, const ForecastSheetOptions &options)
{
    ForecastPreview out;
    if (sheet < 0 || sheet >= book.sheetCount()) {
        out.error = QStringLiteral("There is no sheet to forecast from.");
        return out;
    }
    const QList<CellAddr> times = cellsInOrder(options.timeline);
    const QList<CellAddr> values = cellsInOrder(options.values);
    if (times.size() != values.size() || times.isEmpty()) {
        out.error = QStringLiteral("The timeline and values ranges need the same number of cells.");
        return out;
    }
    // The two ranges as columns A and B of a scratch workbook (values only: the
    // forecast reads numbers and dates, never formulas).
    Workbook scratch;
    scratch.addSheet(QStringLiteral("Preview"));
    scratch.beginBatch();
    for (qsizetype i = 0; i < times.size(); ++i) {
        scratch.setCellValue(0, {qint32(i), 0}, book.cellValue(sheet, times.at(i).row, times.at(i).col));
        scratch.setCellValue(0, {qint32(i), 1}, book.cellValue(sheet, values.at(i).row, values.at(i).col));
    }
    scratch.endBatch();
    ForecastSheetOptions o = options;
    o.timeline = {{0, 0}, {qint32(times.size() - 1), 0}};
    o.values = {{0, 1}, {qint32(values.size() - 1), 1}};
    const ForecastSheetResult made = makeForecastSheet(scratch, 0, o);
    if (!made.error.isEmpty()) {
        out.error = made.error;
        return out;
    }
    out.forecastRows = made.forecastRows;
    const bool bounds = options.showInterval;
    for (qint32 r = made.table.topLeft.row + 1; r <= made.table.bottomRight.row; ++r) {
        ForecastPreviewRow row;
        row.at = numberAt(scratch, made.sheet, r, 0).value_or(0.0);
        row.history = numberAt(scratch, made.sheet, r, 1);
        row.forecast = numberAt(scratch, made.sheet, r, 2);
        if (bounds) {
            row.lower = numberAt(scratch, made.sheet, r, 3);
            row.upper = numberAt(scratch, made.sheet, r, 4);
        }
        out.rows.append(row);
    }
    return out;
}

} // namespace QindaOffice::Calc
