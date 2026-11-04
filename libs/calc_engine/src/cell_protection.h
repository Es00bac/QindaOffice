// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "value.h"
#include <optional>
namespace QindaOffice::Calc {
class Workbook;
// First locked cell not covered by `exceptions`, in row/column order. Exact
// for sparse cell/row/column formats, including empty cells and whole sheets;
// never enumerates the requested rectangle's cells. Invalid requests return
// an engaged invalid address (a refusal); an unprotected sheet returns nullopt.
[[nodiscard]] std::optional<CellAddr> lockedCellInRange(const Workbook &, qint32 sheet,
    const CellRange &, const QList<CellRange> &exceptions = {});
// Definitions accessible to everyone without authentication. Unknown and
// duplicate titles are denied; descriptor-only ranges follow ISO's no-password
// semantics. Successful password/domain grants are an owner's session state.
[[nodiscard]] QList<CellRange> passwordlessEditAreas(const Workbook &, qint32 sheet);
} // namespace QindaOffice::Calc
