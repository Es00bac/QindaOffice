// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The recovery payload's M104 (D-121) parts: the calculation settings and,
// per sheet, Show Formulas, the errors Ignore Error silenced and the Watch
// Window's cells; also the plain named ranges, which moved here from
// calc_recovery.cpp (it was at the size limit) to sit with the names work.
// Absent in a payload written before M104: the defaults, none.

#include "workbook.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>

namespace QindaOffice::Apps::QindaCalc {

namespace CalcEng = QindaOffice::Calc;

[[nodiscard]] QJsonObject calcSettingsToJson(const CalcEng::CalcSettings &settings);
[[nodiscard]] CalcEng::CalcSettings calcSettingsFromJson(const QJsonObject &object);
[[nodiscard]] QJsonArray ignoredErrorsToJson(const QList<CalcEng::IgnoredError> &errors);
[[nodiscard]] QList<CalcEng::IgnoredError> ignoredErrorsFromJson(const QJsonArray &array);
[[nodiscard]] QJsonArray watchesToJson(const QList<CalcEng::CellAddr> &watches);
[[nodiscard]] QList<CalcEng::CellAddr> watchesFromJson(const QJsonArray &array);
// A sheet's Show Formulas, ignored errors and watches (the keys "showFormulas", "ignoredErrors", "watches").
void auditStateToJson(const bool showFormulas, const QList<CalcEng::IgnoredError> &ignored, const QList<CalcEng::CellAddr> &watches,
                      QJsonObject *sheet);
void auditStateFromJson(const QJsonObject &sheet, bool *showFormulas, QList<CalcEng::IgnoredError> *ignored,
                        QList<CalcEng::CellAddr> *watches);
// Named ranges keep their canonical text form ("Sheet1!$A$1:$A$5"), which the engine's own
// reference parser reads back; a name whose text is not a reference is dropped.
[[nodiscard]] QJsonObject plainNamesToJson(const QHash<QString, CalcEng::RangeRef> &names);
[[nodiscard]] QHash<QString, CalcEng::RangeRef> plainNamesFromJson(const QJsonObject &object);

} // namespace QindaOffice::Apps::QindaCalc
