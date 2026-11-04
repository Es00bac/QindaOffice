// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Small conversions the Data-tab dialogs share (M108, D-125): colours and
// ranges as the QML text fields hold them, and a range read from what a user
// typed. Header only; the host files that answer the dialogs include it.

#include "parser.h"
#include "value.h"

#include <QColor>
#include <QString>

#include <optional>

namespace QindaOffice::Apps::QindaCalc::DataSupport {

namespace CalcEng = QindaOffice::Calc;

[[nodiscard]] inline QString colorText(const CalcEng::Rgb &color)
{
    return QColor(color.r, color.g, color.b).name(QColor::HexRgb);
}

// "#rrggbb"; the empty string is no colour ("No Fill" / "Automatic").
[[nodiscard]] inline std::optional<CalcEng::Rgb> colorFromText(const QString &text)
{
    const QColor color(text);
    if (text.isEmpty() || !color.isValid()) {
        return std::nullopt;
    }
    return CalcEng::Rgb{quint8(color.red()), quint8(color.green()), quint8(color.blue())};
}

// "$A$1:$D$20" as a dialog shows it.
[[nodiscard]] inline QString rangeText(const CalcEng::CellRange &range, bool absolute = true)
{
    if (!range.isValid()) {
        return {};
    }
    const QString first = CalcEng::addrText(range.topLeft, absolute, absolute);
    return range.topLeft == range.bottomRight ? first : first + QLatin1Char(':') + CalcEng::addrText(range.bottomRight, absolute, absolute);
}

// A range typed in a dialog ("A1:D20", "$A$1:$D$20", "A:C" not accepted),
// on the sheet it names — `sheetName` is that sheet's name when the text has
// a qualifier (empty otherwise).
[[nodiscard]] inline std::optional<CalcEng::CellRange> parseRange(const QString &text, QString *sheetName = nullptr)
{
    const CalcEng::ParseResult parsed = CalcEng::parseFormula(text.trimmed());
    if (!parsed.root || parsed.root->kind != CalcEng::Node::Kind::Ref || parsed.root->ref.wholeRows || parsed.root->ref.wholeCols) {
        return std::nullopt;
    }
    if (sheetName != nullptr) {
        *sheetName = CalcEng::unquotedSheetName(parsed.root->ref.sheet);
    }
    return parsed.root->ref.range;
}

} // namespace QindaOffice::Apps::QindaCalc::DataSupport
