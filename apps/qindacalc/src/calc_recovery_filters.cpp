// SPDX-License-Identifier: GPL-3.0-or-later
// Recovery JSON for the AutoFilter criteria and sort state
// (calc_recovery_filters.h, M108, D-125).

#include "calc_recovery_filters.h"

#include <QJsonArray>

namespace QindaOffice::Apps::QindaCalc {

namespace {

using CalcEng::FilterColumn;
using CalcEng::SortCondition;

QJsonValue colorToJson(const std::optional<CalcEng::Rgb> &color)
{
    return color ? QJsonValue(QJsonArray{int(color->r), int(color->g), int(color->b)}) : QJsonValue();
}

std::optional<CalcEng::Rgb> colorFromJson(const QJsonValue &value)
{
    const QJsonArray rgb = value.toArray();
    if (rgb.size() != 3) {
        return std::nullopt;
    }
    return CalcEng::Rgb{quint8(rgb.at(0).toInt()), quint8(rgb.at(1).toInt()), quint8(rgb.at(2).toInt())};
}

QJsonArray rangeToArray(const CalcEng::CellRange &range)
{
    return {range.topLeft.row, range.topLeft.col, range.bottomRight.row, range.bottomRight.col};
}

CalcEng::CellRange rangeFromArray(const QJsonValue &value)
{
    const QJsonArray quad = value.toArray();
    return quad.size() == 4 ? CalcEng::CellRange{{quad.at(0).toInt(), quad.at(1).toInt()}, {quad.at(2).toInt(), quad.at(3).toInt()}}
                            : CalcEng::CellRange{};
}

QJsonObject columnToJson(const FilterColumn &c)
{
    QJsonObject o{{QStringLiteral("kind"), int(c.kind)}, {QStringLiteral("showButton"), c.showButton}};
    switch (c.kind) {
    case FilterColumn::Kind::None:
        break;
    case FilterColumn::Kind::Values: {
        QJsonArray dates;
        for (const CalcEng::FilterDateItem &d : c.dates) {
            dates.append(QJsonArray{int(d.grouping), d.year, d.month, d.day, d.hour, d.minute, d.second});
        }
        o.insert(QStringLiteral("values"), QJsonArray::fromStringList(c.values));
        o.insert(QStringLiteral("blank"), c.blank);
        o.insert(QStringLiteral("dates"), dates);
        break;
    }
    case FilterColumn::Kind::Custom: {
        QJsonArray conditions;
        for (const CalcEng::FilterCustom &custom : c.custom) {
            conditions.append(QJsonArray{int(custom.op), custom.value});
        }
        o.insert(QStringLiteral("custom"), conditions);
        o.insert(QStringLiteral("and"), c.customAnd);
        break;
    }
    case FilterColumn::Kind::Top10:
        o.insert(QStringLiteral("top"), c.top);
        o.insert(QStringLiteral("percent"), c.percent);
        o.insert(QStringLiteral("count"), c.count);
        o.insert(QStringLiteral("cutoff"), c.cutoff);
        break;
    case FilterColumn::Kind::Dynamic:
        o.insert(QStringLiteral("type"), c.dynamicType);
        o.insert(QStringLiteral("from"), c.from);
        o.insert(QStringLiteral("to"), c.to);
        break;
    case FilterColumn::Kind::Color:
        o.insert(QStringLiteral("cellColor"), c.cellColor);
        o.insert(QStringLiteral("color"), colorToJson(c.color));
        o.insert(QStringLiteral("dxf"), c.dxfId);
        break;
    case FilterColumn::Kind::Icon:
        o.insert(QStringLiteral("set"), c.iconSet);
        o.insert(QStringLiteral("id"), c.iconId);
        break;
    }
    return o;
}

FilterColumn columnFromJson(const QJsonObject &o)
{
    FilterColumn c;
    c.kind = FilterColumn::Kind(qBound(0, o.value(QStringLiteral("kind")).toInt(), int(FilterColumn::Kind::Icon)));
    c.showButton = o.value(QStringLiteral("showButton")).toBool(true);
    for (const QJsonValue &v : o.value(QStringLiteral("values")).toArray()) {
        c.values.append(v.toString());
    }
    c.blank = o.value(QStringLiteral("blank")).toBool();
    for (const QJsonValue &v : o.value(QStringLiteral("dates")).toArray()) {
        const QJsonArray d = v.toArray();
        CalcEng::FilterDateItem item;
        item.grouping = CalcEng::FilterDateItem::Grouping(qBound(0, d.at(0).toInt(), 5));
        item.year = d.at(1).toInt();
        item.month = d.at(2).toInt();
        item.day = d.at(3).toInt();
        item.hour = d.at(4).toInt();
        item.minute = d.at(5).toInt();
        item.second = d.at(6).toInt();
        c.dates.append(item);
    }
    for (const QJsonValue &v : o.value(QStringLiteral("custom")).toArray()) {
        const QJsonArray pair = v.toArray();
        c.custom.append(CalcEng::FilterCustom{CalcEng::FilterCustom::Op(qBound(0, pair.at(0).toInt(), 5)), pair.at(1).toString()});
    }
    c.customAnd = o.value(QStringLiteral("and")).toBool();
    c.top = o.value(QStringLiteral("top")).toBool(true);
    c.percent = o.value(QStringLiteral("percent")).toBool();
    c.count = o.value(QStringLiteral("count")).toDouble(10.0);
    c.cutoff = o.value(QStringLiteral("cutoff")).toDouble();
    c.dynamicType = o.value(QStringLiteral("type")).toString();
    c.from = o.value(QStringLiteral("from")).toDouble();
    c.to = o.value(QStringLiteral("to")).toDouble();
    c.cellColor = o.value(QStringLiteral("cellColor")).toBool(true);
    c.color = colorFromJson(o.value(QStringLiteral("color")));
    c.dxfId = o.value(QStringLiteral("dxf")).toInt(-1);
    c.iconSet = o.value(QStringLiteral("set")).toString();
    c.iconId = o.value(QStringLiteral("id")).toInt();
    return c;
}

QJsonObject sortToJson(const CalcEng::SortState &state)
{
    QJsonArray conditions;
    for (const SortCondition &c : state.conditions) {
        conditions.append(QJsonObject{{QStringLiteral("ref"), rangeToArray(c.ref)},
                                      {QStringLiteral("desc"), c.descending},
                                      {QStringLiteral("by"), int(c.by)},
                                      {QStringLiteral("list"), c.customList},
                                      {QStringLiteral("color"), colorToJson(c.color)},
                                      {QStringLiteral("dxf"), c.dxfId},
                                      {QStringLiteral("set"), c.iconSet},
                                      {QStringLiteral("id"), c.iconId}});
    }
    return QJsonObject{{QStringLiteral("ref"), rangeToArray(state.ref)},
                       {QStringLiteral("columnSort"), state.columnSort},
                       {QStringLiteral("caseSensitive"), state.caseSensitive},
                       {QStringLiteral("method"), state.sortMethod},
                       {QStringLiteral("conditions"), conditions}};
}

CalcEng::SortState sortFromJson(const QJsonObject &o)
{
    CalcEng::SortState state;
    state.ref = rangeFromArray(o.value(QStringLiteral("ref")));
    state.columnSort = o.value(QStringLiteral("columnSort")).toBool();
    state.caseSensitive = o.value(QStringLiteral("caseSensitive")).toBool();
    state.sortMethod = o.value(QStringLiteral("method")).toString();
    for (const QJsonValue &v : o.value(QStringLiteral("conditions")).toArray()) {
        const QJsonObject c = v.toObject();
        SortCondition condition;
        condition.ref = rangeFromArray(c.value(QStringLiteral("ref")));
        condition.descending = c.value(QStringLiteral("desc")).toBool();
        condition.by = SortCondition::By(qBound(0, c.value(QStringLiteral("by")).toInt(), 3));
        condition.customList = c.value(QStringLiteral("list")).toString();
        condition.color = colorFromJson(c.value(QStringLiteral("color")));
        condition.dxfId = c.value(QStringLiteral("dxf")).toInt(-1);
        condition.iconSet = c.value(QStringLiteral("set")).toString();
        condition.iconId = c.value(QStringLiteral("id")).toInt();
        state.conditions.append(condition);
    }
    return state;
}

} // namespace

void filterExtrasToJson(const CalcEng::AutoFilter &filter, QJsonObject *object)
{
    QJsonObject columns;
    for (auto it = filter.columns.constBegin(); it != filter.columns.constEnd(); ++it) {
        columns.insert(QString::number(it.key()), columnToJson(it.value()));
    }
    if (!columns.isEmpty()) {
        object->insert(QStringLiteral("filters"), columns);
    }
    if (filter.sortState.has_value()) {
        object->insert(QStringLiteral("sort"), sortToJson(*filter.sortState));
    }
}

void filterExtrasFromJson(const QJsonObject &object, CalcEng::AutoFilter *filter)
{
    const QJsonObject columns = object.value(QStringLiteral("filters")).toObject();
    for (auto it = columns.constBegin(); it != columns.constEnd(); ++it) {
        filter->columns.insert(it.key().toInt(), columnFromJson(it.value().toObject()));
    }
    if (object.contains(QStringLiteral("sort"))) {
        filter->sortState = sortFromJson(object.value(QStringLiteral("sort")).toObject());
    }
}

QJsonArray textQueriesToJson(const QList<CalcEng::TextQuery> &queries)
{
    QJsonArray array;
    for (const CalcEng::TextQuery &q : queries) {
        const CalcEng::TextFormat &f = q.format;
        array.append(QJsonObject{
            {QStringLiteral("id"), q.id},
            {QStringLiteral("name"), q.name},
            {QStringLiteral("description"), q.description},
            {QStringLiteral("file"), q.sourceFile},
            {QStringLiteral("codePage"), f.codePage},
            {QStringLiteral("tab"), f.tab},
            {QStringLiteral("semicolon"), f.semicolon},
            {QStringLiteral("comma"), f.comma},
            {QStringLiteral("space"), f.space},
            {QStringLiteral("other"), f.other},
            {QStringLiteral("consecutive"), f.consecutive},
            {QStringLiteral("qualifier"), f.qualifier},
            {QStringLiteral("firstRow"), f.firstRow},
            {QStringLiteral("header"), f.header},
            {QStringLiteral("detection"), f.detection},
            {QStringLiteral("fieldTypes"), QJsonArray::fromStringList(q.fieldTypes)},
            {QStringLiteral("fieldCount"), q.fieldCount},
            {QStringLiteral("onOpen"), q.refreshOnOpen},
            {QStringLiteral("minutes"), q.refreshMinutes},
        });
    }
    return array;
}

QList<CalcEng::TextQuery> textQueriesFromJson(const QJsonArray &array)
{
    QList<CalcEng::TextQuery> queries;
    for (const QJsonValue &entry : array) {
        const QJsonObject o = entry.toObject();
        CalcEng::TextQuery q;
        q.id = o.value(QStringLiteral("id")).toInt();
        if (q.id <= 0) {
            continue;
        }
        q.name = o.value(QStringLiteral("name")).toString();
        q.description = o.value(QStringLiteral("description")).toString();
        q.sourceFile = o.value(QStringLiteral("file")).toString();
        CalcEng::TextFormat &f = q.format;
        f.codePage = o.value(QStringLiteral("codePage")).toInt(65001);
        f.tab = o.value(QStringLiteral("tab")).toBool();
        f.semicolon = o.value(QStringLiteral("semicolon")).toBool();
        f.comma = o.value(QStringLiteral("comma")).toBool(true);
        f.space = o.value(QStringLiteral("space")).toBool();
        f.other = o.value(QStringLiteral("other")).toString();
        f.consecutive = o.value(QStringLiteral("consecutive")).toBool();
        f.qualifier = o.value(QStringLiteral("qualifier")).toString(QStringLiteral("\""));
        f.firstRow = o.value(QStringLiteral("firstRow")).toInt(1);
        f.header = o.value(QStringLiteral("header")).toBool(true);
        f.detection = o.value(QStringLiteral("detection")).toInt(1);
        for (const QJsonValue &type : o.value(QStringLiteral("fieldTypes")).toArray()) {
            q.fieldTypes.append(type.toString());
        }
        q.fieldCount = o.value(QStringLiteral("fieldCount")).toInt();
        q.refreshOnOpen = o.value(QStringLiteral("onOpen")).toBool();
        q.refreshMinutes = o.value(QStringLiteral("minutes")).toInt();
        queries.append(q);
    }
    return queries;
}

} // namespace QindaOffice::Apps::QindaCalc
