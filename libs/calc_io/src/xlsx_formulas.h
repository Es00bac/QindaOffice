// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The Formulas tab's file state (M104, D-121): the workbook's <calcPr>
// (calculation mode, iteration, precision, recalculation before save — the
// model is calc_settings.h), and per worksheet <sheetView showFormulas>,
// <ignoredErrors> (Error Checking ▸ Ignore Error) and <cellWatches> (the Watch
// Window). Read from the package the way Excel writes it and written back in
// the schema's places; defined names' `comment` attribute is
// xlsx_read_book / xlsx_write_book's.
//
// AGENT-CONTRACT (with xlsx_post.cpp, xlsx_post_m78.cpp, xlsx_carry_types.h):
// <ignoredErrors> is modelled here, so the carry stage does not carry the
// source's (it used to); <calcPr> is written whole from the model, with
// fullCalcOnLoad="1" always (the cached values are the engine's), and the
// attributes the model does not hold are kept as read.

#include "workbook.h"

#include <QByteArray>

namespace QindaOffice::Calc::IO {

// <calcPr> into the workbook's settings; a file without one keeps the
// defaults.
void readCalcSettings(const QByteArray &workbookXml, Workbook *wb);
// <sheetView showFormulas>, <ignoredErrors> and <cellWatches> of one
// worksheet part into `sheet`.
void readSheetAuditState(const QByteArray &sheetXml, Sheet *sheet);

// The <calcPr …/> element for the settings, attributes at their defaults
// left out.
[[nodiscard]] QByteArray calcPrXml(const CalcSettings &settings);
// <ignoredErrors>…</ignoredErrors> / <cellWatches>…</cellWatches> for a
// sheet; empty when it has none.
[[nodiscard]] QByteArray ignoredErrorsXml(const Sheet &sheet);
[[nodiscard]] QByteArray cellWatchesXml(const Sheet &sheet);

} // namespace QindaOffice::Calc::IO
