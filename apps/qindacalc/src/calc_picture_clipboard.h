// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "value.h"
#include <QString>
#include <QUuid>
class QMimeData;
namespace QindaOffice::Apps::QindaCalc {
class SpreadsheetDocument;
const char *pictureMimeType();
// Native pictures take precedence over raster previews; native cells and
// HTML tables take precedence over another spreadsheet's accompanying image.
bool clipboardHasPicture(const QMimeData *);
bool copyPictureToClipboard(SpreadsheetDocument *, const QUuid &, bool cut, QString *error = nullptr);
void cancelPendingPictureCut();
// A cut retains its source until both document edits have been prepared.
// Cross-window moves create one independently undoable step in each window.
QUuid pastePictureFromClipboard(SpreadsheetDocument *, Calc::CellAddr, QString *error = nullptr);
} // namespace QindaOffice::Apps::QindaCalc
