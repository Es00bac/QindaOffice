// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A cell format and the rich text of a cell as JSON (M99, D-115): the one
// codec the crash-recovery journal (calc_recovery.cpp) and the clipboard
// (calc_clipboard.cpp) share, so what survives a crash and what survives a
// copy and paste are the same fields. Compact keys, defaults left out, and
// every older payload still readable: a colour that is a plain RGB stays the
// three-number array it always was, a border written as the old presence
// mask ("borders": 5) reads back as thin edges, and an underline written as
// a boolean reads back as a single one.

#include "cell_style.h"

#include <QJsonObject>

namespace QindaOffice::Apps::QindaCalc {

namespace CalcEng = QindaOffice::Calc;

[[nodiscard]] QJsonObject styleToJson(const CalcEng::CellStyle &style);
[[nodiscard]] CalcEng::CellStyle styleFromJson(const QJsonObject &object);

// A cell's runs and phonetic guides. richFromJson answers null for an object
// that holds none.
[[nodiscard]] QJsonObject richToJson(const CalcEng::RichText &rich);
[[nodiscard]] CalcEng::RichTextPtr richFromJson(const QJsonObject &object);

// A StyleColor (the tab colour travels with the sheet).
[[nodiscard]] QJsonValue colorToJson(const CalcEng::StyleColor &color);
[[nodiscard]] std::optional<CalcEng::StyleColor> colorFromJson(const QJsonValue &value);

} // namespace QindaOffice::Apps::QindaCalc
