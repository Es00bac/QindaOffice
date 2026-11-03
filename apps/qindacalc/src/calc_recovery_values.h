// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A cell value in the crash-recovery payload, typed and never display text:
// toText() of the string "007" and of the number 7 both read "007"/"7", so a
// text cell that looks numeric would come back as a number. Each variant
// alternative gets its own key; a blank is {}. Shared by the cells
// (calc_recovery.cpp) and the cached cells of links to other workbooks
// (calc_recovery_links.cpp, M103).

#include "value.h"

#include <QJsonObject>

namespace CalcEng = QindaOffice::Calc;
namespace QindaOffice::Apps::QindaCalc {

[[nodiscard]] QJsonObject valueToJson(const CalcEng::Value &value);
[[nodiscard]] CalcEng::Value valueFromJson(const QJsonObject &object);

} // namespace QindaOffice::Apps::QindaCalc
