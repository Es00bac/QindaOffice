// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Recovery JSON for the AutoFilter criteria and sort state (M108, D-125): the
// filter model of filter_model.h as the crash-recovery payload carries it.
// calc_recovery_rules.cpp puts the result inside the AutoFilter and table
// objects it already writes; payloads without these keys read as "no
// criteria, no sort".

#include "sheet_rules.h"
#include "text_query.h"

#include <QJsonArray>
#include <QJsonObject>

namespace CalcEng = QindaOffice::Calc;
namespace QindaOffice::Apps::QindaCalc {

// The criteria by colId and the sort state, as the keys "filters" and "sort"
// of `object`.
void filterExtrasToJson(const CalcEng::AutoFilter &filter, QJsonObject *object);
void filterExtrasFromJson(const QJsonObject &object, CalcEng::AutoFilter *filter);

// The workbook's text queries (Data ▸ From Text/CSV, text_query.h): the
// connections that Refresh reads again, with the settings it reads them by.
// Payloads without the key read as "no queries".
[[nodiscard]] QJsonArray textQueriesToJson(const QList<CalcEng::TextQuery> &queries);
[[nodiscard]] QList<CalcEng::TextQuery> textQueriesFromJson(const QJsonArray &array);

} // namespace QindaOffice::Apps::QindaCalc
