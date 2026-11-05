// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "xlsx_carry_context.h"

namespace QindaOffice::Calc::IO::Carry {
// Copy a newly generated chart's original asset graph. This includes
// implicit style/color relationships as well as explicit XML r:ids.
// copiedDestination selects a part made by Context rather than post-pass.
bool carryChartAssets(Context &ctx, const QString &destination, const QString &source,
                      bool copiedDestination, QString *error);
} // namespace QindaOffice::Calc::IO::Carry
