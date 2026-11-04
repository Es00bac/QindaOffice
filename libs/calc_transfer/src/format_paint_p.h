// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "format_brush.h"
namespace QindaOffice::CalcTransfer
{
using namespace QindaOffice::Calc;
struct PreparedFormatPaint::Data
{
    qint32 sheet;
    QUuid identity;
    QList<CellRange> areas;
    QHash<quint64, CellStyle> cells;
    QHash<qint32, CellStyle> rows, columns;
    QHash<qint32, NamedStyle> parents;
    QHash<qint32, std::optional<qreal>> heights, widths;
    std::optional<qreal> defaultWidth;
    bool wholeStyles = false, wholeRows = false, wholeColumns = false;
    QList<CellRange> merges;
    QList<CondFormatRule> rules;
};
[[nodiscard]] QString preparePaintMetadata(const Sheet &, const FormatBrush &, PreparedFormatPaint::Data &);
[[nodiscard]] bool paintChangesProtection(const Workbook &, qint32 sheet, const PreparedFormatPaint::Data &);
} // namespace QindaOffice::CalcTransfer
