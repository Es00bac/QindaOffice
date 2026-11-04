// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Home ▸ Clipboard ▸ Format Painter (M107, D-124). A click picks up the
// selection's formatting — number format, font, alignment, borders, fill,
// protection and the conditional formats on it, and the row heights or
// column widths when whole rows or columns were picked — and the next
// selection made with the mouse gets it, once. A double click keeps the
// brush until Esc or another click on the button. A selection larger than the
// source is painted tile by tile, a smaller one takes the whole block from
// its top-left cell; every paint is one undo step.
//
// Cell contents, data validation and comments stay at the destination.
// Merges, conditional rules and complete sparse line formats follow the brush.

#include "format_brush.h"

#include <QElapsedTimer>
#include <QObject>

#include <optional>

namespace QindaOffice::Quick {
class ActionModel;
}

namespace QindaOffice::Apps::QindaCalc {

namespace CalcEng = QindaOffice::Calc;

class CalcHost;
class SpreadsheetItem;

class CalcFormatPainter final : public QObject {
    Q_OBJECT
public:
    explicit CalcFormatPainter(CalcHost *host);

    void createActions(Quick::ActionModel *model);
    // The grid to paint on and to hear Esc from (CalcHost::attachGrid).
    void attachGrid(SpreadsheetItem *grid);

    [[nodiscard]] bool armed() const { return m_source.has_value(); }
    [[nodiscard]] bool locked() const { return m_locked; }
    // Picks up the selection's formatting (lock: the brush stays after a paint).
    bool pickUp(bool lock);
    void putDown();
    // Paints `selection` (what the user selected); false when nothing is held.
    bool paint(const CalcEng::CellRange &selection, CalcEng::LineKind kind);
    bool paintAreas(const QList<CalcEng::CellRange> &, CalcEng::LineKind);

private:
    CalcHost *m_host;
    std::optional<QindaOffice::CalcTransfer::FormatBrush> m_source;
    bool m_locked = false;
    QElapsedTimer m_lastClick;
};

} // namespace QindaOffice::Apps::QindaCalc
