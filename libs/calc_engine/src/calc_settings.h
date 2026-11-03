// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The workbook's calculation settings (M104, D-121): Excel's Formulas ▸
// Calculation Options and File ▸ Options ▸ Formulas / Advanced, kept as the
// file's <calcPr> element — calcMode, calcOnSave, iterate, iterateCount,
// iterateDelta, fullPrecision — so a workbook opens and saves in the mode it
// was set to. Attributes the model does not hold (calcId, concurrentCalc,
// refMode, …) ride along in `kept` and are written back as read.
//
// AGENT-CONTRACT (with libs/calc_io xlsx_formulas.cpp and apps/qindacalc
// calc_formulas_calc.cpp): the defaults here are the file's defaults
// (ECMA-376 CT_CalcPr), which are also Excel's for a new workbook; a
// <calcPr> that omits an attribute means the default, and the writer omits
// an attribute at its default.

#include <QList>
#include <QPair>
#include <QString>

namespace QindaOffice::Calc {

struct CalcSettings {
    // Excel's three: Automatic, Automatic Except for Data Tables, Manual.
    enum class Mode : quint8 { Automatic, AutomaticExceptTables, Manual };

    Mode mode = Mode::Automatic;
    // "Recalculate workbook before saving" (matters in manual mode).
    bool calcOnSave = true;
    // File ▸ Options ▸ Formulas ▸ Enable iterative calculation, with its
    // Maximum Iterations and Maximum Change.
    bool iterate = false;
    int iterateCount = 100;
    double iterateDelta = 0.001;
    // False is Advanced ▸ "Set precision as displayed": every number is
    // kept as its number format shows it (calc_engine rounds on write).
    bool fullPrecision = true;
    // <calcPr> attributes read and written back untouched.
    QList<QPair<QString, QString>> kept;

    [[nodiscard]] bool operator==(const CalcSettings &) const = default;
};

} // namespace QindaOffice::Calc
