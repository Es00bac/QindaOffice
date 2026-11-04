// SPDX-License-Identifier: GPL-3.0-or-later
// Writing <autoFilter> and <sortState> (xlsx_filter.h, M108, D-125), the way
// Excel spells them: operator omitted for equal, `and` only when set, the
// date groups as <dateGroupItem> with dateTimeGrouping, a colour criterion by
// the id of a dxf, a hidden button as hiddenButton="1".

#include "xlsx_filter.h"

#include "filter_dates.h"
#include "functions/functions.h"
#include "xlsx_rules.h"

#include <QXmlStreamWriter>

namespace QindaOffice::Calc::IO {

namespace {

QString number(double value)
{
    return QString::number(value, 'g', 15);
}

QString rangeAttr(const CellRange &range)
{
    return range.topLeft == range.bottomRight ? addrText(range.topLeft)
                                              : addrText(range.topLeft) + QLatin1Char(':') + addrText(range.bottomRight);
}

const char *operatorName(FilterCustom::Op op)
{
    switch (op) {
    case FilterCustom::Op::Equal: return "equal";
    case FilterCustom::Op::LessThan: return "lessThan";
    case FilterCustom::Op::LessThanOrEqual: return "lessThanOrEqual";
    case FilterCustom::Op::NotEqual: return "notEqual";
    case FilterCustom::Op::GreaterThanOrEqual: return "greaterThanOrEqual";
    case FilterCustom::Op::GreaterThan: return "greaterThan";
    }
    return "equal";
}

const char *groupingName(FilterDateItem::Grouping g)
{
    switch (g) {
    case FilterDateItem::Grouping::Year: return "year";
    case FilterDateItem::Grouping::Month: return "month";
    case FilterDateItem::Grouping::Day: return "day";
    case FilterDateItem::Grouping::Hour: return "hour";
    case FilterDateItem::Grouping::Minute: return "minute";
    case FilterDateItem::Grouping::Second: return "second";
    }
    return "day";
}

const char *sortByName(SortCondition::By by)
{
    switch (by) {
    case SortCondition::By::Value: return "value";
    case SortCondition::By::CellColor: return "cellColor";
    case SortCondition::By::FontColor: return "fontColor";
    case SortCondition::By::Icon: return "icon";
    }
    return "value";
}

// The dxf a colour criterion names: the save's table when there is one, else
// the id the criterion was read with.
int colorDxf(DxfTable *dxfs, const std::optional<Rgb> &color, bool fill, int sourceId)
{
    return dxfs != nullptr ? dxfs->idForColor(color, fill, sourceId) : sourceId;
}

void writeFilterColumn(QXmlStreamWriter &w, qint32 colId, const FilterColumn &c, DxfTable *dxfs)
{
    w.writeStartElement(QStringLiteral("filterColumn"));
    w.writeAttribute(QStringLiteral("colId"), QString::number(colId));
    if (!c.showButton) {
        w.writeAttribute(QStringLiteral("hiddenButton"), QStringLiteral("1"));
    }
    switch (c.kind) {
    case FilterColumn::Kind::None:
        break;
    case FilterColumn::Kind::Values:
        w.writeStartElement(QStringLiteral("filters"));
        if (c.blank) {
            w.writeAttribute(QStringLiteral("blank"), QStringLiteral("1"));
        }
        for (const QString &value : c.values) {
            w.writeEmptyElement(QStringLiteral("filter"));
            w.writeAttribute(QStringLiteral("val"), value);
        }
        for (const FilterDateItem &item : c.dates) {
            w.writeEmptyElement(QStringLiteral("dateGroupItem"));
            w.writeAttribute(QStringLiteral("year"), QString::number(item.year));
            using G = FilterDateItem::Grouping;
            if (item.grouping != G::Year) {
                w.writeAttribute(QStringLiteral("month"), QString::number(item.month));
            }
            if (item.grouping != G::Year && item.grouping != G::Month) {
                w.writeAttribute(QStringLiteral("day"), QString::number(item.day));
            }
            if (item.grouping == G::Hour || item.grouping == G::Minute || item.grouping == G::Second) {
                w.writeAttribute(QStringLiteral("hour"), QString::number(item.hour));
            }
            if (item.grouping == G::Minute || item.grouping == G::Second) {
                w.writeAttribute(QStringLiteral("minute"), QString::number(item.minute));
            }
            if (item.grouping == G::Second) {
                w.writeAttribute(QStringLiteral("second"), QString::number(item.second));
            }
            w.writeAttribute(QStringLiteral("dateTimeGrouping"), QString::fromLatin1(groupingName(item.grouping)));
        }
        w.writeEndElement();
        break;
    case FilterColumn::Kind::Custom:
        w.writeStartElement(QStringLiteral("customFilters"));
        if (c.customAnd) {
            w.writeAttribute(QStringLiteral("and"), QStringLiteral("1"));
        }
        for (const FilterCustom &custom : c.custom.mid(0, 2)) {
            w.writeEmptyElement(QStringLiteral("customFilter"));
            if (custom.op != FilterCustom::Op::Equal) {
                w.writeAttribute(QStringLiteral("operator"), QString::fromLatin1(operatorName(custom.op)));
            }
            w.writeAttribute(QStringLiteral("val"), custom.value);
        }
        w.writeEndElement();
        break;
    case FilterColumn::Kind::Top10:
        w.writeEmptyElement(QStringLiteral("top10"));
        if (!c.top) {
            w.writeAttribute(QStringLiteral("top"), QStringLiteral("0"));
        }
        if (c.percent) {
            w.writeAttribute(QStringLiteral("percent"), QStringLiteral("1"));
        }
        w.writeAttribute(QStringLiteral("val"), number(c.count));
        if (c.cutoff != 0.0) {
            w.writeAttribute(QStringLiteral("filterVal"), number(c.cutoff));
        }
        break;
    case FilterColumn::Kind::Dynamic: {
        w.writeEmptyElement(QStringLiteral("dynamicFilter"));
        w.writeAttribute(QStringLiteral("type"), c.dynamicType);
        // A date period carries the days it covered when written, as Excel's
        // does (the last day plus one is maxVal); Reapply recomputes them.
        if (const auto days = datePeriodDays(c.dynamicType, QDate::currentDate())) {
            w.writeAttribute(QStringLiteral("val"), number(serialFromDate(days->first)));
            w.writeAttribute(QStringLiteral("maxVal"), number(serialFromDate(days->second.addDays(1))));
        } else if (c.from != 0.0) {
            w.writeAttribute(QStringLiteral("val"), number(c.from));
        }
        break;
    }
    case FilterColumn::Kind::Color: {
        w.writeEmptyElement(QStringLiteral("colorFilter"));
        const int dxf = colorDxf(dxfs, c.color, c.cellColor, c.dxfId);
        if (dxf >= 0) {
            w.writeAttribute(QStringLiteral("dxfId"), QString::number(dxf));
        }
        if (!c.cellColor) {
            w.writeAttribute(QStringLiteral("cellColor"), QStringLiteral("0"));
        }
        break;
    }
    case FilterColumn::Kind::Icon:
        w.writeEmptyElement(QStringLiteral("iconFilter"));
        w.writeAttribute(QStringLiteral("iconSet"), c.iconSet);
        if (c.iconId >= 0) {
            w.writeAttribute(QStringLiteral("iconId"), QString::number(c.iconId));
        }
        break;
    }
    w.writeEndElement();
}

void writeSortState(QXmlStreamWriter &w, const SortState &state, DxfTable *dxfs)
{
    w.writeStartElement(QStringLiteral("sortState"));
    if (state.columnSort) {
        w.writeAttribute(QStringLiteral("columnSort"), QStringLiteral("1"));
    }
    if (state.caseSensitive) {
        w.writeAttribute(QStringLiteral("caseSensitive"), QStringLiteral("1"));
    }
    if (!state.sortMethod.isEmpty()) {
        w.writeAttribute(QStringLiteral("sortMethod"), state.sortMethod);
    }
    w.writeAttribute(QStringLiteral("ref"), rangeAttr(state.ref));
    for (const SortCondition &c : state.conditions) {
        w.writeEmptyElement(QStringLiteral("sortCondition"));
        if (c.descending) {
            w.writeAttribute(QStringLiteral("descending"), QStringLiteral("1"));
        }
        if (c.by != SortCondition::By::Value) {
            w.writeAttribute(QStringLiteral("sortBy"), QString::fromLatin1(sortByName(c.by)));
        }
        w.writeAttribute(QStringLiteral("ref"), rangeAttr(c.ref));
        if (!c.customList.isEmpty()) {
            w.writeAttribute(QStringLiteral("customList"), c.customList);
        }
        if (c.by == SortCondition::By::CellColor || c.by == SortCondition::By::FontColor) {
            const int dxf = colorDxf(dxfs, c.color, c.by == SortCondition::By::CellColor, c.dxfId);
            if (dxf >= 0) {
                w.writeAttribute(QStringLiteral("dxfId"), QString::number(dxf));
            }
        }
        if (c.by == SortCondition::By::Icon) {
            w.writeAttribute(QStringLiteral("iconSet"), c.iconSet);
            w.writeAttribute(QStringLiteral("iconId"), QString::number(c.iconId));
        }
    }
    w.writeEndElement();
}

// The criteria by colId: the legacy checklist (absolute columns), overridden
// by the model's own, and the columns whose only setting is a hidden button.
QMap<qint32, FilterColumn> columnsOf(const AutoFilter &filter, const CellRange &range)
{
    QMap<qint32, FilterColumn> all;
    for (auto it = filter.allowed.constBegin(); it != filter.allowed.constEnd(); ++it) {
        if (it.key() >= range.topLeft.col && it.key() <= range.bottomRight.col) {
            FilterColumn column;
            column.kind = FilterColumn::Kind::Values;
            column.blank = it.value().contains(QString());
            for (const QString &value : it.value()) {
                if (!value.isEmpty()) {
                    column.values.append(value);
                }
            }
            all.insert(it.key() - range.topLeft.col, column);
        }
    }
    for (auto it = filter.columns.constBegin(); it != filter.columns.constEnd(); ++it) {
        if (it.key() >= 0 && it.key() <= range.bottomRight.col - range.topLeft.col) {
            all.insert(it.key(), it.value());
        }
    }
    return all;
}

QByteArray autoFilterOver(const AutoFilter &filter, const CellRange &range, DxfTable *dxfs)
{
    QByteArray xml;
    QXmlStreamWriter w(&xml);
    w.writeStartElement(QStringLiteral("autoFilter"));
    w.writeAttribute(QStringLiteral("ref"), rangeAttr(range));
    const QMap<qint32, FilterColumn> columns = columnsOf(filter, range);
    for (auto it = columns.constBegin(); it != columns.constEnd(); ++it) {
        if (it.value().isActive() || !it.value().showButton) {
            writeFilterColumn(w, it.key(), it.value(), dxfs);
        }
    }
    if (filter.sortState.has_value()) {
        writeSortState(w, *filter.sortState, dxfs);
    }
    w.writeEndElement();
    return xml;
}

} // namespace

QByteArray sortStateXml(const SortState &state, DxfTable *dxfs)
{
    QByteArray xml;
    QXmlStreamWriter w(&xml);
    writeSortState(w, state, dxfs);
    return xml;
}

QByteArray autoFilterXml(const AutoFilter &filter, DxfTable *dxfs)
{
    if (!filter.active || !filter.range.isValid()) {
        return filter.sortState.has_value() ? sortStateXml(*filter.sortState, dxfs) : QByteArray();
    }
    return autoFilterOver(filter, filter.range, dxfs);
}

QByteArray tableAutoFilterXml(const TableSpec &table, DxfTable *dxfs)
{
    if (!table.autoFilter || !table.headerRow) {
        return table.filter.sortState.has_value() ? sortStateXml(*table.filter.sortState, dxfs) : QByteArray();
    }
    CellRange filtered = table.range;
    if (table.totalsRow && filtered.bottomRight.row > filtered.topLeft.row) {
        --filtered.bottomRight.row;
    }
    return autoFilterOver(table.filter, filtered, dxfs);
}

} // namespace QindaOffice::Calc::IO
