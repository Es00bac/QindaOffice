// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "workbook.h"
namespace QindaOffice::Apps::QindaCalc {
[[nodiscard]] QString editRangeReferenceText(const QList<QindaOffice::Calc::CellRange> &areas);
// Pure reference syntax only: local refs, unions, intersections and names
// composed of those. No formula, macro, external or 3-D reference evaluation.
[[nodiscard]] QList<QindaOffice::Calc::CellRange> editRangeReferences(const QindaOffice::Calc::Workbook &,
    qint32 sheet, QString text, QString *error);
} // namespace QindaOffice::Apps::QindaCalc
