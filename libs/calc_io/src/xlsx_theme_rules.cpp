// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_theme.h"
#include "xlsx_theme_internal.h"
#include "xlsx_cf_theme.h"
#include "cond_theme.h"
#include "workbook.h"
#include <algorithm>
namespace QindaOffice::Calc::IO {
void rehydrateThemeMetadata(Workbook &book)
{
    bool needed = false;
    for (int s = 0; s < book.sheetCount(); ++s)
        for (const auto &rule : book.sheetAt(s).condFormats()) needed = needed || !rule.themeColorsInitialized;
    if (!needed) return;
    const auto source = book.source.carried.isEmpty() ? std::shared_ptr<const Ooxml::Package>{}
                                                    : Ooxml::Package::fromData(book.source.carried);
    const auto resources = book.source.themeXml.isEmpty() ? workbookThemeResources(book.source) : ThemeResources{};
    const auto originalTheme = resources.package ? resources.package->data(resources.themePart) : book.source.themeXml;
    const auto palette = themePaletteFromXml(originalTheme);
    const Rules::RuleContext context{book.source.dxfs, palette, {}};
    for (int s = 0; s < book.sheetCount(); ++s) {
        auto &sheet = book.sheetAt(s);
        auto rules = sheet.condFormats();
        if (std::none_of(rules.cbegin(), rules.cend(), [](const auto &rule) { return !rule.themeColorsInitialized; })) continue;
        Sheet original;
        if (source && !sheet.source().part.isEmpty()) readSheetRules(source->data(sheet.source().part), book.source.dxfs, palette, &original);
        for (auto &rule : rules) {
            if (rule.themeColorsInitialized) continue;
            Rules::captureCfThemeColors(rule, {}, context); // dxf colors also work without a carried worksheet
            if (rule.priority > 0) for (const auto &old : original.condFormats()) {
                if (old.priority != rule.priority || old.op != rule.op) continue;
                for (auto it = old.themeColors.cbegin(); it != old.themeColors.cend(); ++it)
                    if (conditionalRuleColor(rule, it.key()) == std::optional<Rgb>(static_cast<const Rgb &>(*it)))
                        rule.themeColors.insert(it.key(), *it);
                break;
            }
            rule.themeColorsInitialized = true;
        }
        sheet.setCondFormats(rules);
    }
}
void refreshThemeColorCriteria(Workbook &book, const QByteArray &oldTheme, const QByteArray &newTheme)
{
    const auto before = themePaletteFromXml(oldTheme), after = themePaletteFromXml(newTheme);
    QHash<int, QPair<CondFormat, CondFormat>> formats;
    const auto color = [&](int id, bool fill, std::optional<Rgb> &value) {
        if (id < 0 || id >= book.source.dxfs.size()) return;
        if (!formats.contains(id)) formats.insert(id, {Rules::decodeDxf(book.source.dxfs.at(id), before),
                                                       Rules::decodeDxf(book.source.dxfs.at(id), after)});
        const auto &pair = formats[id];
        const auto old = fill ? pair.first.background : pair.first.foreground;
        if (value == old || !value) value = fill ? pair.second.background : pair.second.foreground;
    };
    const auto filter = [&](AutoFilter &value) {
        for (auto it = value.columns.begin(); it != value.columns.end(); ++it)
            if (it->kind == FilterColumn::Kind::Color) color(it->dxfId, it->cellColor, it->color);
        if (value.sortState) for (auto &condition : value.sortState->conditions) {
            if (condition.by == SortCondition::By::CellColor || condition.by == SortCondition::By::FontColor)
                color(condition.dxfId, condition.by == SortCondition::By::CellColor, condition.color);
        }
    };
    for (int s = 0; s < book.sheetCount(); ++s) {
        auto &sheet = book.sheetAt(s);
        auto value = sheet.autoFilter(); filter(value); sheet.setAutoFilter(value);
        auto tables = sheet.tables(); for (auto &table : tables) filter(table.filter); sheet.setTables(tables);
        auto views = sheet.customViews(); for (auto &view : views) filter(view.autoFilter); sheet.setCustomViews(views);
    }
    // Like a data edit, changing a theme does not silently reapply filters
    // or sort rows. Their saved criteria follow the new colors when Reapply runs.
}
}
