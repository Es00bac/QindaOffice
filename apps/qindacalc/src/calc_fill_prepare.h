// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "calc_fill_ops.h"
#include "cell_paste.h"
namespace QindaOffice::Apps::QindaCalc
{
struct FillPaste {
    CalcEng::CellRange target;
    CalcTransfer::ClipBlock clip;
    CalcTransfer::PasteOptions options;
};
struct FillValues {
    CalcEng::CellAddr origin;
    qint32 rowStep = 1, columnStep = 0;
    QList<CalcEng::Value> values;
    std::optional<qint32> style;
    [[nodiscard]] CalcEng::CellRange range() const;
};
// Detached preparation reads cached values, never evaluates a formula/UDF or
// mutates a workbook. It captures all source data before authorization prompts.
struct PreparedFill {
    FillOutcome outcome;
    QList<FillPaste> pastes;
    QList<FillValues> values;
    QList<CalcEng::CellRange> contentChecks;
};
[[nodiscard]] std::optional<PreparedFill> prepareAutoFill(const CalcEng::Workbook &, qint32 sheet, const FillRequest &,
                                                          const QString &documentId, QString *error);
[[nodiscard]] std::optional<PreparedFill> prepareSeriesFill(const CalcEng::Workbook &, qint32 sheet,
                                                            const CalcEng::CellRange &, const CalcEng::SeriesSpec &,
                                                            bool byRows, QString *error);
[[nodiscard]] std::optional<PreparedFill> prepareJustify(const CalcEng::Workbook &, qint32 sheet,
                                                         const CalcEng::CellRange &, QString *error);
} // namespace QindaOffice::Apps::QindaCalc
