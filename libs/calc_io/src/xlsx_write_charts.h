// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Chart part generators for the post-pass: a whole chart part for a
// series-authored ChartSpec (QXlsx's chart API only expresses one
// contiguous range, so imported multi-range charts cannot go through it),
// and the graphicFrame anchor that places it in a sheet's drawing.

#include "chart_spec.h"

#include <QByteArray>
#include <QString>

namespace QXlsx {
class Document;
}

namespace QindaOffice::Calc {
class Workbook;
}

namespace QindaOffice::Calc::IO {

struct PatchManifest;

// Floating charts of a workbook (xlsx_write_chart_objects.cpp, M105): the
// manifest carries, patches or writes each one; QXlsx gets the ones it can.
void writeCharts(QXlsx::Document *doc, const Workbook &wb, PatchManifest *manifest);

// A chart part (c:chartSpace) from a ChartSpec with a non-empty series list.
[[nodiscard]] QByteArray chartPartXml(const ChartSpec &spec);

// A graphicFrame with placement, protection and visibility from the model.
[[nodiscard]] QByteArray graphicFrameAnchorXml(const QString &rid, quint32 cNvPrId,
                                               const DrawingAnchor &anchor, const QRectF &frame, bool extended = false);

// Compatibility overload for explicit two-cell corners.
// The corners' offsets (EMU) into their cells are 0 unless given (M105).
[[nodiscard]] QByteArray graphicFrameAnchorXml(const QString &rid, quint32 cNvPrId,
                                               int fromCol, int fromRow, int toCol, int toRow,
                                               int fromColOff = 0, int fromRowOff = 0, int toColOff = 0, int toRowOff = 0,
                                               const DrawingInfo &info = {}, bool extended = false);

} // namespace QindaOffice::Calc::IO
