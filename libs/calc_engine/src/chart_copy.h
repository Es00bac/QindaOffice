// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "workbook.h"
#include <QHash>

namespace QindaOffice::Calc {
// Call after the destination sheet's cells and pivots have been copied and
// sheet insertion has remapped existing drawing sheet indices. Appends
// independent charts, requalifying references to the source sheet only.
// Copied pivot names map old name -> new name; pivots on other sheets keep
// their source. Source part provenance remains available for asset copying,
// but source anchor ownership is cleared. Invalid indices change nothing.
// Returns the number of charts appended; does not recalculate the workbook.
[[nodiscard]] int copySheetCharts(Workbook &book, qint32 sourceSheet, qint32 targetSheet,
                                  const QHash<QString, QString> &copiedPivotNames = {});
} // namespace QindaOffice::Calc
