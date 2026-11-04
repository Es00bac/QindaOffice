// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "style_edit.h"
#include "workbook.h"
#include <memory>

namespace QindaOffice::CalcTransfer
{
namespace CalcEng = QindaOffice::Calc;

// A detached formatting snapshot. No cell contents, validation or annotations.
// Whole-line captures keep defaults and sparse exceptions beyond the viewport.
struct FormatBrush
{
    CalcEng::CellRange source;
    CalcEng::LineKind kind = CalcEng::LineKind::Cells;
    CalcEng::CellStyle plain;
    QHash<quint64, CalcEng::CellStyle> cells;
    QHash<qint32, CalcEng::CellStyle> rows, columns;
    QHash<qint32, CalcEng::NamedStyle> parents; // source indices are never trusted after Undo
    QHash<qint32, qreal> heights, widths;
    qreal defaultWidth = 0;
    QList<CalcEng::CellRange> merges;     // relative to source
    QList<CalcEng::CondFormatRule> rules; // relative ranges, formulas anchored at their source cells
    [[nodiscard]] CalcEng::CellStyle styleAt(CalcEng::CellAddr) const;
};
[[nodiscard]] std::optional<FormatBrush> captureFormatBrush(const CalcEng::Workbook &, qint32 sheet,
                                                            const CalcEng::CellRange &, CalcEng::LineKind,
                                                            QString *error = nullptr);

// Preparation is read-only and cannot evaluate formulas. Apply on the same
// sheet revision after authorization; callers own batching, notifications/Undo.
class PreparedFormatPaint
{
  public:
    struct Data;
    [[nodiscard]] bool changesRowSizes() const;
    [[nodiscard]] bool changesColumnSizes() const;

  private:
    std::shared_ptr<const Data> m_data;
    explicit PreparedFormatPaint(std::shared_ptr<const Data> data) : m_data(std::move(data)) {}
    friend std::optional<PreparedFormatPaint> prepareFormatPaint(const CalcEng::Workbook &, qint32, const FormatBrush &,
                                                                 const QList<CalcEng::CellRange> &, CalcEng::LineKind,
                                                                 QString *);
    friend void applyFormatPaint(CalcEng::Workbook &, const PreparedFormatPaint &);
};
[[nodiscard]] std::optional<PreparedFormatPaint> prepareFormatPaint(const CalcEng::Workbook &, qint32 sheet,
                                                                    const FormatBrush &,
                                                                    const QList<CalcEng::CellRange> &,
                                                                    CalcEng::LineKind, QString *error = nullptr);
void applyFormatPaint(CalcEng::Workbook &, const PreparedFormatPaint &);
} // namespace QindaOffice::CalcTransfer
