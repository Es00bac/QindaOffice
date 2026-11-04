// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetItem's share of the everyday editing tools (M106, D-123): where a
// range lies on screen for the floating Paste Options and AutoFill Options
// buttons.

#include "spreadsheet_item.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

QRectF SpreadsheetItem::rangeItemRect(int row0, int col0, int row1, int col1) const
{
    const QRectF first = cellRect(CellAddr{qint32(row0), qint32(col0)});
    const QRectF last = cellRect(CellAddr{qint32(row1), qint32(col1)});
    return QRectF(first.topLeft(), last.bottomRight()).translated(headerWidth(), headerHeight());
}

} // namespace QindaOffice::Apps::QindaCalc
