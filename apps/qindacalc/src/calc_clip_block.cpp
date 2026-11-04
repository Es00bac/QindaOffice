// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_clip_block.h"
#include "spreadsheet_document.h"
#include <QCoreApplication>
namespace QindaOffice::Apps::QindaCalc {
QString clipDocumentId(const SpreadsheetDocument *document)
{
    return QStringLiteral("%1:%2").arg(QCoreApplication::applicationPid()).arg(quintptr(document));
}
ClipBlock captureClip(const SpreadsheetDocument &document, const CalcEng::CellRange &range, ClipShape shape)
{
    return CalcTransfer::captureClip(*document.workbook(), document.activeSheet(), range, shape, clipDocumentId(&document));
}
} // namespace QindaOffice::Apps::QindaCalc
