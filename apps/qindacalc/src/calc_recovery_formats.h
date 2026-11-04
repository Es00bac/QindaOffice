// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The recovery payload's M107 (D-124) state: a workbook's cell styles and
// table styles, and a sheet's default formats of whole rows and columns. Their
// own codec so calc_recovery.cpp keeps its size; every key is optional on
// reading (a payload from before M107 has none of them).

#include "workbook.h"

#include <QHash>
#include <QJsonObject>

namespace QindaOffice::Apps::QindaCalc {

namespace CalcEng = QindaOffice::Calc;

[[nodiscard]] QJsonObject formatsToJson(const CalcEng::WorkbookFormats &formats);
[[nodiscard]] CalcEng::WorkbookFormats formatsFromJson(const QJsonObject &object);

// {rowStyles: [[row, id]…], colStyles: […], defaultColWidth} written into `out`
// when there is something to say, and read back.
void sheetFormatsToJson(const QHash<qint32, qint32> &rowStyles, const QHash<qint32, qint32> &colStyles, qreal defaultColWidth,
                        QJsonObject *out);
void sheetFormatsFromJson(const QJsonObject &object, QHash<qint32, qint32> *rowStyles, QHash<qint32, qint32> *colStyles,
                          qreal *defaultColWidth);

} // namespace QindaOffice::Apps::QindaCalc
