// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "chart_refs.h"
namespace QindaOffice::Calc {
class Workbook;
// Sheet-scoped variant of chart_data.h's legacy first-sheet resolver. The
// callback borrows book; callers keep it alive and synchronize mutations.
[[nodiscard]] Chart::Resolver chartResolver(const Workbook &book, qint32 ownerSheet);
// Validate/resolve a range, name, table source or formula array without
// materializing worksheet ranges. Calculated sources use the workbook's
// ordinary evaluator over cached cell values; user-function callbacks and
// random-producing expressions are unavailable. External ranges use caches.
[[nodiscard]] bool chartSourceAvailable(const Workbook &book, const QString &formula, qint32 ownerSheet);
}
