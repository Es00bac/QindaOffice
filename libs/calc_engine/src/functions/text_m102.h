// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Helpers shared by the M102 (D-118) text functions: the width conversions
// (text_width.cpp) and BAHTTEXT's number spelling (bahttext.cpp). Internal
// to calc_engine.

#include <QString>

namespace QindaOffice::Calc {

// ASC: full-width ASCII, the ideographic space and full-width katakana /
// punctuation become half-width (a voiced katakana becomes its base and the
// half-width voiced mark: ガ → ｶﾞ). Everything else is unchanged.
[[nodiscard]] QString toHalfWidth(const QString &text);
// JIS / DBCS: the reverse — ASCII and half-width katakana become full-width
// (ｶﾞ → ガ).
[[nodiscard]] QString toFullWidth(const QString &text);

// BAHTTEXT: `value` spelled in Thai as baht and satang, rounded to the
// satang; "ถ้วน" after a whole number of baht, "ลบ" before a negative.
[[nodiscard]] QString thaiBahtText(double value);

} // namespace QindaOffice::Calc
