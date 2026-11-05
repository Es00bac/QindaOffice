// SPDX-License-Identifier: GPL-3.0-or-later
#include "cond_theme.h"
#include "theme_colors.h"
namespace QindaOffice::Calc {
namespace {
int scaleIndex(QStringView key)
{
    bool ok = false; const int index = key.startsWith(u"scale") ? key.mid(5).toInt(&ok) : -1;
    return ok && index >= 0 ? index : -1;
}
void setColor(CondFormatRule &rule, QStringView key, const Rgb &value)
{
    if (key == u"foreground") rule.format.foreground = value;
    else if (key == u"background") rule.format.background = value;
    else if (key == u"bar") rule.barColor = value;
    else if (key == u"border") rule.bar.border = value;
    else if (key == u"negative") rule.bar.negativeColor = value;
    else if (key == u"negativeBorder") rule.bar.negativeBorder = value;
    else if (key == u"axis") rule.bar.axisColor = value;
    else if (const int index = scaleIndex(key); index >= 0 && index < rule.colors.size()) rule.colors[index] = value;
}
}
std::optional<Rgb> conditionalRuleColor(const CondFormatRule &rule, QStringView key)
{
    if (key == u"foreground") return rule.format.foreground;
    if (key == u"background") return rule.format.background;
    if (key == u"bar") return rule.barColor;
    if (key == u"border") return rule.bar.border;
    if (key == u"negative") return rule.bar.negativeColor;
    if (key == u"negativeBorder") return rule.bar.negativeBorder;
    if (key == u"axis") return rule.bar.axisColor;
    if (const int index = scaleIndex(key); index >= 0 && index < rule.colors.size()) return rule.colors.at(index);
    return {};
}
std::optional<StyleColor> conditionalThemeColor(const CondFormatRule &rule, QStringView key)
{
    const auto it = rule.themeColors.constFind(key.toString());
    const auto value = conditionalRuleColor(rule, key);
    if (it == rule.themeColors.cend() || it->kind != StyleColor::Kind::Theme || !value
        || *value != static_cast<const Rgb &>(*it)) return {};
    return *it;
}
void resolveConditionalTheme(CondFormatRule &rule, const QVector<Rgb> &palette)
{
    for (auto it = rule.themeColors.begin(); it != rule.themeColors.end();) {
        const auto value = conditionalRuleColor(rule, it.key());
        if (!value || it->kind != StyleColor::Kind::Theme || *value != static_cast<const Rgb &>(*it)) {
            it = rule.themeColors.erase(it); continue;
        }
        const auto resolved = themeColor(palette, it->index, it->tint, *it);
        setColor(rule, it.key(), resolved); static_cast<Rgb &>(*it) = resolved; ++it;
    }
}
}
