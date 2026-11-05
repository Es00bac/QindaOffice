// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "xlsx_rules_internal.h"
namespace QindaOffice::Calc::IO::Rules {
void captureCfThemeColors(CondFormatRule &rule, const RawNode &node, const RuleContext &context);
bool dxfThemeColorsMatch(const QString &xml, const CondFormatRule &rule);
QByteArray restoreDxfThemeColors(const QByteArray &xml, const CondFormatRule &rule);
}
