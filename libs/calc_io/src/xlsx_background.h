// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "sheet_background.h"
#include <QHash>
namespace QXlsx { class ZipReader; }
namespace QindaOffice::Calc { class Workbook; }
namespace QindaOffice::Calc::IO {
SheetBackground readSheetBackground(QXlsx::ZipReader &zip, const QString &sheetPart, QString *error = nullptr);
// Recovery from journals predating native background storage. Missing data stays
// uninitialized, retaining the source package for lossless save.
void rehydrateSheetBackgrounds(Workbook &book);
bool writeSheetBackground(QHash<QString, QByteArray> *parts, const QString &sheetPart,
                          const SheetBackground &background, QString *error = nullptr);
}
