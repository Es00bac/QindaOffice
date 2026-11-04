// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "value.h"
#include <QHash>
#include <optional>
namespace QindaOffice::Calc
{
class Sheet;
// Detached style IDs from the same workbook. Capture before insertion, apply
// to its new cells before recalculation. Callers own undo and authorization.
struct InsertionFormats
{
    QHash<qint32, qint32> styles;
    qint32 lineStyle = -1;
    bool whole = false;
    bool down = true;
    CellRange area;
    [[nodiscard]] qint64 explicitCellCount() const;
    void apply(Sheet &) const;
};
[[nodiscard]] std::optional<InsertionFormats> insertionFormats(const Sheet &, const CellRange &, bool down, bool whole,
                                                               bool fromBelow, QString *error = nullptr);
} // namespace QindaOffice::Calc
