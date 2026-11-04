// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The crash-recovery form of a workbook's VBA project (M114, D-131): the
// modules' names, kinds and code, the state, and whether a save writes the
// project again — so code edited in the Visual Basic editor survives a
// crash. Absent in payloads written before M114 (no project).
//
// AGENT-NOTE: the project rides as "vba" inside the payload's "source"
// object (withVba / vbaFromSource wrap sourceToJson / sourceFromJson in
// calc_recovery.cpp), which keeps that file within its 500 lines.

#include "vba_store.h"

#include <QJsonObject>

namespace QindaOffice::Apps::QindaCalc {

[[nodiscard]] QJsonObject vbaToJson(const QindaOffice::Calc::WorkbookVba &vba);
[[nodiscard]] QindaOffice::Calc::WorkbookVba vbaFromJson(const QJsonObject &object);
// `source` with the project added as "vba"; and `source` as it is, after
// reading its "vba" into `*vba`.
[[nodiscard]] QJsonObject withVba(QJsonObject source, const QindaOffice::Calc::WorkbookVba &vba);
[[nodiscard]] QJsonObject vbaFromSource(const QJsonObject &source, QindaOffice::Calc::WorkbookVba *vba);

} // namespace QindaOffice::Apps::QindaCalc
