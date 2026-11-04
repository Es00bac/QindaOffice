// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The workbook's floating charts as the writer hands them over (plan section 7.2): the ones QXlsx's
// single-range chart API can write go through it, the rest travel in the manifest for the post-pass.

#include "workbook.h"
#include "xlsx_manifest.h"

namespace QXlsx {
class Document;
}

namespace QindaOffice::Calc::IO {

void writeCharts(QXlsx::Document *doc, const Workbook &wb, PatchManifest *manifest);

} // namespace QindaOffice::Calc::IO
