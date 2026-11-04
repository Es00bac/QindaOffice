// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "xlsx_inventory.h"
#include "ooxml_package.h"
namespace QindaOffice::Calc::IO {
void inventoryDrawings(const Workbook &book, qint32 sheet, const Ooxml::Package *package, SheetInventory *out);
} // namespace QindaOffice::Calc::IO
