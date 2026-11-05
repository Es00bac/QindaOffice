// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "sheet_rules.h"
namespace QindaOffice::Calc {
// Stable keys for the theme-linked color channels of one conditional rule:
// foreground/background, bar/border/negative/negativeBorder/axis, scale0..2.
// A reference is valid only while its cached RGB still matches the field;
// editing that field to an explicit color therefore severs the old link.
std::optional<Rgb> conditionalRuleColor(const CondFormatRule &rule, QStringView key);
std::optional<StyleColor> conditionalThemeColor(const CondFormatRule &rule, QStringView key);
void resolveConditionalTheme(CondFormatRule &rule, const QVector<Rgb> &palette);
}
