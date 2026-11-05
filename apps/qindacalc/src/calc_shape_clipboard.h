// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "value.h"
#include <QString>
#include <QUuid>
class QMimeData;
namespace QindaOffice::Apps::QindaCalc {
class SpreadsheetDocument;
const char *shapeMimeType();
bool clipboardHasShape(const QMimeData *);
bool copyShapeToClipboard(SpreadsheetDocument *, const QUuid &, bool cut, QString *error = nullptr);
void cancelPendingShapeCut();
QUuid pasteShapeFromClipboard(SpreadsheetDocument *, Calc::CellAddr, QString *error = nullptr);
}
