// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The charts of the crash-recovery payload: a ChartSpec's placement and, since
// M105 (D-122), its DrawingML tree (a chart is its tree) with the source it was
// read from. calc_recovery.cpp owns the envelope.
//
// AGENT-CONTRACT (D-012): what the payload leaves out, a recovered workbook
// loses. An absent "part" key (a payload written before M105) reads as a
// chart made from the older fields.

#include "chart_spec.h"

#include <QJsonObject>

namespace QindaOffice::Apps::QindaCalc {

[[nodiscard]] QJsonObject chartToJson(const QindaOffice::Calc::ChartSpec &chart);
[[nodiscard]] QindaOffice::Calc::ChartSpec chartFromJson(const QJsonObject &object);

} // namespace QindaOffice::Apps::QindaCalc
