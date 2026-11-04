// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "workbook.h"
namespace QindaOffice::Calc::IO {
// GUI-thread, snapshot-friendly edit. The key is from workbookInventory of
// this revision. Returns a reason without changing any state on failure.
// Enforces object protection. Never executes embedded content or follows an
// external relationship. A retained drawing edit changes only its source part.
[[nodiscard]] QString setObjectDrawingInfo(Workbook &book, qint32 sheet, const QString &key, DrawingInfo info);
} // namespace QindaOffice::Calc::IO
