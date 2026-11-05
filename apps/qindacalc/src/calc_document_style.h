// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QColor>
#include <QFont>
namespace QindaOffice::Calc { class Workbook; }
namespace QindaOffice::Apps::QindaCalc {
// The workbook's Normal font is document state. App font preferences are
// only the fallback for an unformatted new workbook, never its theme.
QFont documentCellFont(const Calc::Workbook &book, const QFont &fallback);
QColor documentCellInk(const Calc::Workbook &book, const QColor &fallback);
QColor documentLinkInk(const Calc::Workbook &book, const QColor &fallback);
}
