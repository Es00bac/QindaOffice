// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The CSS and text readings behind the HTML clipboard reader (calc_clip_html_
// parse.cpp): colours, declarations, borders, Excel's mso-number-format, the
// rules of a <style> block, and a cell's text read as typed. Internal to the
// clipboard code.

#include "cell_style.h"
#include "value.h"

#include <QHash>
#include <QString>

namespace QindaOffice::Apps::QindaCalc::ClipCss {

namespace CalcEng = QindaOffice::Calc;

// What a cell's CSS and attributes say about its look.
struct Look {
    CalcEng::CellStyle style;
    bool styled = false;
};

[[nodiscard]] std::optional<CalcEng::Rgb> parseColor(QString text);
[[nodiscard]] QHash<QString, QString> parseDeclarations(const QString &css);
void applyDeclarations(const QHash<QString, QString> &css, Look *look);
// The rules of a <style> block that name td / th or a class, merged into `rules`.
void collectRules(const QString &css, QHash<QString, QHash<QString, QString>> *rules);
// A <col> width in pixels (px, pt or a bare number); 0 when it states none.
[[nodiscard]] double widthPx(const QString &text);

// A cell's text read as typed: its value, and the number format its look implies
// ("12%" is 0%, "1,234.50" is #,##0.00; empty: none).
struct Parsed {
    CalcEng::Value value;
    QString format;
};
[[nodiscard]] Parsed readText(const QString &text);

} // namespace QindaOffice::Apps::QindaCalc::ClipCss
