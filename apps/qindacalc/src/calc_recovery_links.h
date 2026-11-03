// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The M103 (D-119) part of the crash-recovery payload: the workbook's links
// to other workbooks (calc_engine's external_links.h) — each one's source
// file, sheet names, defined names, cached cells, status and the tie to the
// carried package part. calc_recovery.cpp owns the envelope.
//
// AGENT-CONTRACT (D-012): everything a save writes is carried, so a
// recovered workbook shows the same values for its linked cells and writes
// the same parts. Absent keys (an older payload) read as "no links".

#include "external_links.h"

#include <QJsonArray>

namespace CalcEng = QindaOffice::Calc;
namespace QindaOffice::Apps::QindaCalc {

[[nodiscard]] QJsonArray externalLinksToJson(const QList<CalcEng::ExternalLink> &links);
[[nodiscard]] QList<CalcEng::ExternalLink> externalLinksFromJson(const QJsonArray &array);

} // namespace QindaOffice::Apps::QindaCalc
