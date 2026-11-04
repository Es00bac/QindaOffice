// SPDX-License-Identifier: GPL-3.0-or-later
// Reading <autoFilter> and <sortState> (xlsx_filter.h, M108, D-125).

#include "xlsx_filter.h"

#include "xlsx_parts.h"
#include "xlsx_rules_internal.h"

namespace QindaOffice::Calc::IO {

namespace {

bool flag(const QXmlStreamAttributes &a, const char *name, bool fallback)
{
    const QStringView value = a.value(QLatin1String(name));
    if (value.isEmpty()) {
        return fallback;
    }
    return value == QLatin1String("1") || value == QLatin1String("true");
}

int intAttr(const QXmlStreamAttributes &a, const char *name, int fallback = 0)
{
    const QStringView value = a.value(QLatin1String(name));
    bool ok = false;
    const int n = value.toInt(&ok);
    return ok ? n : fallback;
}

// The colour a dxf holds for a colour filter / sort: the fill's for a cell
// colour, the font's otherwise; nullopt is "No Fill" / "Automatic".
std::optional<Rgb> dxfColor(const FilterReadContext &context, int dxfId, bool fill)
{
    if (dxfId < 0 || dxfId >= context.dxfs.size()) {
        return std::nullopt;
    }
    const CondFormat format = Rules::decodeDxf(context.dxfs.at(dxfId), context.palette);
    return fill ? format.background : format.foreground;
}

FilterCustom::Op operatorOf(const QStringView name)
{
    using Op = FilterCustom::Op;
    if (name == QLatin1String("lessThan")) return Op::LessThan;
    if (name == QLatin1String("lessThanOrEqual")) return Op::LessThanOrEqual;
    if (name == QLatin1String("notEqual")) return Op::NotEqual;
    if (name == QLatin1String("greaterThanOrEqual")) return Op::GreaterThanOrEqual;
    if (name == QLatin1String("greaterThan")) return Op::GreaterThan;
    return Op::Equal;
}

FilterDateItem::Grouping groupingOf(const QStringView name)
{
    using G = FilterDateItem::Grouping;
    if (name == QLatin1String("year")) return G::Year;
    if (name == QLatin1String("month")) return G::Month;
    if (name == QLatin1String("hour")) return G::Hour;
    if (name == QLatin1String("minute")) return G::Minute;
    if (name == QLatin1String("second")) return G::Second;
    return G::Day;
}

SortCondition::By sortByOf(const QStringView name)
{
    if (name == QLatin1String("cellColor")) return SortCondition::By::CellColor;
    if (name == QLatin1String("fontColor")) return SortCondition::By::FontColor;
    if (name == QLatin1String("icon")) return SortCondition::By::Icon;
    return SortCondition::By::Value;
}

// The reader is on <filterColumn>; read it through its end tag.
FilterColumn readFilterColumn(QXmlStreamReader &reader, const FilterReadContext &context)
{
    FilterColumn column;
    const QXmlStreamAttributes own = reader.attributes();
    column.showButton = flag(own, "showButton", true) && !flag(own, "hiddenButton", false);
    while (!reader.atEnd()) {
        const QXmlStreamReader::TokenType token = reader.readNext();
        if (token == QXmlStreamReader::EndElement && reader.name() == QLatin1String("filterColumn")) {
            break;
        }
        if (token != QXmlStreamReader::StartElement) {
            continue;
        }
        const QStringView name = reader.name();
        const QXmlStreamAttributes a = reader.attributes();
        if (name == QLatin1String("filters")) {
            column.kind = FilterColumn::Kind::Values;
            column.blank = flag(a, "blank", false);
        } else if (name == QLatin1String("filter")) {
            const QString value = a.value(QLatin1String("val")).toString();
            if (!value.isEmpty()) {
                column.values.append(value);
            }
        } else if (name == QLatin1String("dateGroupItem")) {
            FilterDateItem item;
            item.grouping = groupingOf(a.value(QLatin1String("dateTimeGrouping")));
            item.year = intAttr(a, "year");
            item.month = intAttr(a, "month");
            item.day = intAttr(a, "day");
            item.hour = intAttr(a, "hour");
            item.minute = intAttr(a, "minute");
            item.second = intAttr(a, "second");
            column.dates.append(item);
        } else if (name == QLatin1String("top10")) {
            column.kind = FilterColumn::Kind::Top10;
            column.top = flag(a, "top", true);
            column.percent = flag(a, "percent", false);
            column.count = a.value(QLatin1String("val")).toDouble();
            column.cutoff = a.value(QLatin1String("filterVal")).toDouble();
        } else if (name == QLatin1String("customFilters")) {
            column.kind = FilterColumn::Kind::Custom;
            column.customAnd = flag(a, "and", false);
        } else if (name == QLatin1String("customFilter")) {
            column.custom.append(FilterCustom{operatorOf(a.value(QLatin1String("operator"))), a.value(QLatin1String("val")).toString()});
        } else if (name == QLatin1String("dynamicFilter")) {
            column.kind = FilterColumn::Kind::Dynamic;
            column.dynamicType = a.value(QLatin1String("type")).toString();
            column.from = a.value(QLatin1String("val")).toDouble();
            column.to = a.value(QLatin1String("maxVal")).toDouble();
            if (column.dynamicType == QLatin1String("null")) {
                column.kind = FilterColumn::Kind::None;
            }
        } else if (name == QLatin1String("colorFilter")) {
            column.kind = FilterColumn::Kind::Color;
            column.cellColor = flag(a, "cellColor", true);
            column.dxfId = intAttr(a, "dxfId", -1);
            column.color = dxfColor(context, column.dxfId, column.cellColor);
        } else if (name == QLatin1String("iconFilter")) {
            column.kind = FilterColumn::Kind::Icon;
            column.iconSet = a.value(QLatin1String("iconSet")).toString();
            column.iconId = intAttr(a, "iconId", -1);
        }
    }
    return column;
}

} // namespace

SortState readSortStateElement(QXmlStreamReader &reader, const FilterReadContext &context)
{
    SortState state;
    const QXmlStreamAttributes own = reader.attributes();
    state.ref = rangeFromText(own.value(QLatin1String("ref")).toString()).value_or(CellRange{});
    state.columnSort = flag(own, "columnSort", false);
    state.caseSensitive = flag(own, "caseSensitive", false);
    const QString method = own.value(QLatin1String("sortMethod")).toString();
    state.sortMethod = method == QLatin1String("none") ? QString() : method;
    while (!reader.atEnd()) {
        const QXmlStreamReader::TokenType token = reader.readNext();
        if (token == QXmlStreamReader::EndElement && reader.name() == QLatin1String("sortState")) {
            break;
        }
        if (token != QXmlStreamReader::StartElement || reader.name() != QLatin1String("sortCondition")) {
            continue;
        }
        const QXmlStreamAttributes a = reader.attributes();
        SortCondition condition;
        condition.ref = rangeFromText(a.value(QLatin1String("ref")).toString()).value_or(CellRange{});
        condition.descending = flag(a, "descending", false);
        condition.by = sortByOf(a.value(QLatin1String("sortBy")));
        condition.customList = a.value(QLatin1String("customList")).toString();
        condition.dxfId = intAttr(a, "dxfId", -1);
        if (condition.by == SortCondition::By::CellColor || condition.by == SortCondition::By::FontColor) {
            condition.color = dxfColor(context, condition.dxfId, condition.by == SortCondition::By::CellColor);
        }
        condition.iconSet = a.value(QLatin1String("iconSet")).toString();
        condition.iconId = intAttr(a, "iconId");
        if (condition.ref.isValid()) {
            state.conditions.append(condition);
        }
    }
    return state;
}

AutoFilter readAutoFilterElement(QXmlStreamReader &reader, const FilterReadContext &context)
{
    AutoFilter out;
    const std::optional<CellRange> range = rangeFromText(reader.attributes().value(QLatin1String("ref")).toString());
    if (range.has_value()) {
        out.range = *range;
        out.active = true;
    }
    while (!reader.atEnd()) {
        const QXmlStreamReader::TokenType token = reader.readNext();
        if (token == QXmlStreamReader::EndElement && reader.name() == QLatin1String("autoFilter")) {
            break;
        }
        if (token != QXmlStreamReader::StartElement) {
            continue;
        }
        if (reader.name() == QLatin1String("filterColumn")) {
            // colId is relative to the filter range's first column.
            const int colId = intAttr(reader.attributes(), "colId");
            const FilterColumn column = readFilterColumn(reader, context);
            if (range.has_value() && (column.isActive() || !column.showButton)) {
                out.columns.insert(colId, column);
            }
        } else if (reader.name() == QLatin1String("sortState")) {
            const SortState state = readSortStateElement(reader, context);
            if (state.ref.isValid() && !state.conditions.isEmpty()) {
                out.sortState = state;
            }
        }
    }
    return out;
}

AutoFilter readAutoFilter(const QByteArray &xml)
{
    return readAutoFilter(xml, FilterReadContext{});
}

AutoFilter readAutoFilter(const QByteArray &xml, const FilterReadContext &context)
{
    QXmlStreamReader reader(xml);
    int depth = 0;
    while (!reader.atEnd()) {
        const QXmlStreamReader::TokenType token = reader.readNext();
        if (token == QXmlStreamReader::StartElement) {
            ++depth;
            // The worksheet's child (depth 2), or the root of a fragment —
            // never a Custom View's copy deeper in the part.
            if (depth <= 2 && reader.name() == QLatin1String("autoFilter")) {
                return readAutoFilterElement(reader, context);
            }
        } else if (token == QXmlStreamReader::EndElement) {
            --depth;
        }
    }
    return {};
}

std::optional<SortState> readSheetSortState(const QByteArray &sheetXml, const FilterReadContext &context)
{
    QXmlStreamReader reader(sheetXml);
    int depth = 0;
    while (!reader.atEnd()) {
        const QXmlStreamReader::TokenType token = reader.readNext();
        if (token == QXmlStreamReader::StartElement) {
            ++depth;
            if (depth == 2 && reader.name() == QLatin1String("sortState")) {
                const SortState state = readSortStateElement(reader, context);
                --depth; // the element's end was consumed
                if (state.ref.isValid() && !state.conditions.isEmpty()) {
                    return state;
                }
            }
        } else if (token == QXmlStreamReader::EndElement) {
            --depth;
        }
    }
    return std::nullopt;
}

} // namespace QindaOffice::Calc::IO
