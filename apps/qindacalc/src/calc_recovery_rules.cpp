// SPDX-License-Identifier: GPL-3.0-or-later
// Crash-recovery serialization for the per-sheet RULES: conditional
// formats, data validation, the autofilter and cell comments. Split from
// calc_recovery.cpp to keep both files inside the line budget.
//
// AGENT-CONTRACT (D-012): the journal payload is the document's own state.
// A rule the payload does not carry is a rule the user loses on recovery,
// silently — which is worse than not offering the feature.

#include "calc_recovery_rules.h"

#include "calc_recovery_filters.h"

#include "calc_recovery_m78.h"

#include <QJsonArray>
#include <QJsonObject>

namespace QindaOffice::Apps::QindaCalc {

namespace {

QJsonArray rangeToJson(const CalcEng::CellRange &range)
{
    return QJsonArray{range.topLeft.row, range.topLeft.col, range.bottomRight.row,
                      range.bottomRight.col};
}

CalcEng::CellRange rangeFromJson(const QJsonArray &quad)
{
    if (quad.size() != 4) {
        return {};
    }
    return {{quad.at(0).toInt(), quad.at(1).toInt()},
            {quad.at(2).toInt(), quad.at(3).toInt()}};
}

QJsonValue rgbToJson(const std::optional<CalcEng::Rgb> &rgb)
{
    if (!rgb.has_value()) {
        return QJsonValue(QJsonValue::Null);
    }
    return QJsonArray{rgb->r, rgb->g, rgb->b};
}

std::optional<CalcEng::Rgb> rgbFromJson(const QJsonValue &value)
{
    const QJsonArray triple = value.toArray();
    if (triple.size() != 3) {
        return std::nullopt;
    }
    return CalcEng::Rgb{quint8(triple.at(0).toInt()), quint8(triple.at(1).toInt()),
                        quint8(triple.at(2).toInt())};
}

QJsonValue boolToJson(const std::optional<bool> &flag)
{
    return flag.has_value() ? QJsonValue(*flag) : QJsonValue(QJsonValue::Null);
}

std::optional<bool> boolFromJson(const QJsonValue &value)
{
    return value.isBool() ? std::optional<bool>(value.toBool()) : std::nullopt;
}

} // namespace

QJsonObject condFormatsToJson(const QList<CalcEng::CondFormatRule> &rules)
{
    QJsonArray array;
    for (const CalcEng::CondFormatRule &rule : rules) {
        QJsonObject item{
            {QStringLiteral("range"), rangeToJson(rule.range)},
            {QStringLiteral("op"), int(rule.op)},
            {QStringLiteral("first"), rule.first},
            {QStringLiteral("second"), rule.second},
            {QStringLiteral("text"), rule.text},
            {QStringLiteral("formula"), rule.formula},
            {QStringLiteral("bar"),
             QJsonArray{rule.barColor.r, rule.barColor.g, rule.barColor.b}},
            {QStringLiteral("stop"), rule.stopIfTrue},
            {QStringLiteral("bg"), rgbToJson(rule.format.background)},
            {QStringLiteral("fg"), rgbToJson(rule.format.foreground)},
            {QStringLiteral("bold"), boolToJson(rule.format.bold)},
            {QStringLiteral("italic"), boolToJson(rule.format.italic)},
        };
        condRuleExtrasToJson(rule, &item); // M78 (D-087)
        array.append(item);
    }
    return QJsonObject{{QStringLiteral("rules"), array}};
}

QList<CalcEng::CondFormatRule> condFormatsFromJson(const QJsonObject &object)
{
    QList<CalcEng::CondFormatRule> rules;
    for (const QJsonValue &entry : object.value(QStringLiteral("rules")).toArray()) {
        const QJsonObject item = entry.toObject();
        CalcEng::CondFormatRule rule;
        rule.range = rangeFromJson(item.value(QStringLiteral("range")).toArray());
        // Bound the stored enum: a corrupt payload must not index past the
        // switch in condRuleMatches.
        const int op = item.value(QStringLiteral("op")).toInt();
        rule.op = CalcEng::CondFormatRule::Op(
            qBound(0, op, int(CalcEng::CondFormatRule::Op::IconSet)));
        rule.first = item.value(QStringLiteral("first")).toDouble();
        rule.second = item.value(QStringLiteral("second")).toDouble();
        rule.text = item.value(QStringLiteral("text")).toString();
        rule.formula = item.value(QStringLiteral("formula")).toString();
        const QJsonArray bar = item.value(QStringLiteral("bar")).toArray();
        if (bar.size() == 3) {
            rule.barColor = CalcEng::Rgb{quint8(bar.at(0).toInt()), quint8(bar.at(1).toInt()),
                                         quint8(bar.at(2).toInt())};
        }
        rule.stopIfTrue = item.value(QStringLiteral("stop")).toBool(false);
        rule.format.background = rgbFromJson(item.value(QStringLiteral("bg")));
        rule.format.foreground = rgbFromJson(item.value(QStringLiteral("fg")));
        rule.format.bold = boolFromJson(item.value(QStringLiteral("bold")));
        rule.format.italic = boolFromJson(item.value(QStringLiteral("italic")));
        condRuleExtrasFromJson(item, &rule); // M78 (D-087)
        if (!rule.range.isValid()) {
            continue;
        }
        // An Expression rule whose formula does not reparse is dropped, like
        // an unreadable one on import — a rule that can never match must not
        // ride the document forever.
        if (CalcEng::prepareCondRule(rule)) {
            rules.append(rule);
        }
    }
    return rules;
}

QJsonObject validationsToJson(const QList<CalcEng::ValidationRule> &rules)
{
    QJsonArray array;
    for (const CalcEng::ValidationRule &rule : rules) {
        QJsonObject item{
            {QStringLiteral("range"), rangeToJson(rule.range)},
            {QStringLiteral("kind"), int(rule.kind)},
            {QStringLiteral("min"), rule.min},
            {QStringLiteral("max"), rule.max},
            {QStringLiteral("list"), QJsonArray::fromStringList(rule.list)},
            {QStringLiteral("source"), rule.listSource},
            {QStringLiteral("message"), rule.message},
        };
        validationExtrasToJson(rule, &item); // M78 (D-087)
        array.append(item);
    }
    return QJsonObject{{QStringLiteral("rules"), array}};
}

QList<CalcEng::ValidationRule> validationsFromJson(const QJsonObject &object)
{
    QList<CalcEng::ValidationRule> rules;
    for (const QJsonValue &entry : object.value(QStringLiteral("rules")).toArray()) {
        const QJsonObject item = entry.toObject();
        CalcEng::ValidationRule rule;
        rule.range = rangeFromJson(item.value(QStringLiteral("range")).toArray());
        const int kind = item.value(QStringLiteral("kind")).toInt();
        rule.kind = CalcEng::ValidationRule::Kind(
            qBound(0, kind, int(CalcEng::ValidationRule::Kind::Any)));
        rule.min = item.value(QStringLiteral("min")).toDouble();
        rule.max = item.value(QStringLiteral("max")).toDouble();
        for (const QJsonValue &listed : item.value(QStringLiteral("list")).toArray()) {
            rule.list.append(listed.toString());
        }
        rule.listSource = item.value(QStringLiteral("source")).toString();
        rule.message = item.value(QStringLiteral("message")).toString();
        validationExtrasFromJson(item, &rule); // M78 (D-087)
        if (rule.range.isValid()) {
            rules.append(rule);
        }
    }
    return rules;
}

QJsonObject autoFilterToJson(const CalcEng::AutoFilter &filter)
{
    QJsonArray columns;
    for (const auto &[column, allowed] : filter.allowed.asKeyValueRange()) {
        columns.append(QJsonObject{{QStringLiteral("col"), column},
                                   {QStringLiteral("allowed"),
                                    QJsonArray::fromStringList(allowed)}});
    }
    QJsonObject object{{QStringLiteral("range"), rangeToJson(filter.range)},
                       {QStringLiteral("active"), filter.active},
                       {QStringLiteral("columns"), columns}};
    filterExtrasToJson(filter, &object); // M108: the criteria and the sort state
    return object;
}

CalcEng::AutoFilter autoFilterFromJson(const QJsonObject &object)
{
    CalcEng::AutoFilter filter;
    filter.range = rangeFromJson(object.value(QStringLiteral("range")).toArray());
    filter.active = object.value(QStringLiteral("active")).toBool();
    for (const QJsonValue &entry : object.value(QStringLiteral("columns")).toArray()) {
        const QJsonObject item = entry.toObject();
        QStringList allowed;
        for (const QJsonValue &value : item.value(QStringLiteral("allowed")).toArray()) {
            allowed.append(value.toString());
        }
        filter.allowed.insert(item.value(QStringLiteral("col")).toInt(), allowed);
    }
    filterExtrasFromJson(object, &filter);
    return filter;
}

QJsonArray commentsToJson(const QHash<quint64, CalcEng::CellComment> &comments)
{
    QJsonArray array;
    for (const auto &[packed, comment] : comments.asKeyValueRange()) {
        array.append(QJsonObject{{QStringLiteral("row"), int(packed & 0xffffffffu)},
                                 {QStringLiteral("col"), int(packed >> 32)},
                                 {QStringLiteral("author"), comment.author},
                                 {QStringLiteral("text"), comment.text}});
    }
    return array;
}

QHash<quint64, CalcEng::CellComment> commentsFromJson(const QJsonArray &array)
{
    QHash<quint64, CalcEng::CellComment> comments;
    for (const QJsonValue &entry : array) {
        const QJsonObject item = entry.toObject();
        const CalcEng::CellAddr addr{item.value(QStringLiteral("row")).toInt(),
                                     item.value(QStringLiteral("col")).toInt()};
        if (!addr.isValid()) {
            continue;
        }
        comments.insert(addr.key(),
                        CalcEng::CellComment{item.value(QStringLiteral("author")).toString(),
                                             item.value(QStringLiteral("text")).toString()});
    }
    return comments;
}

QJsonArray tablesToJson(const QList<CalcEng::TableSpec> &tables)
{
    QJsonArray array;
    for (const CalcEng::TableSpec &table : tables) {
        QJsonObject filterObject;
        filterExtrasToJson(table.filter, &filterObject); // M108
        array.append(QJsonObject{
            {QStringLiteral("filter"), filterObject},
            {QStringLiteral("name"), table.name},
            {QStringLiteral("range"), rangeToJson(table.range)},
            {QStringLiteral("header"), table.headerRow},
            {QStringLiteral("totals"), table.totalsRow},
            {QStringLiteral("style"), table.styleName},
            {QStringLiteral("rowStripes"), table.rowStripes},
            {QStringLiteral("colStripes"), table.colStripes},
            {QStringLiteral("firstColumn"), table.firstColumn}, // M107 (D-124)
            {QStringLiteral("lastColumn"), table.lastColumn},
            {QStringLiteral("columns"), QJsonArray::fromStringList(table.columnNames)},
            {QStringLiteral("sourcePart"), table.sourcePart}, // M66: its query table travels
            // M69 (D-078): calculated columns and the filter buttons.
            {QStringLiteral("calculated"), QJsonArray::fromStringList(table.calculatedColumns)},
            {QStringLiteral("autoFilter"), table.autoFilter},
            {QStringLiteral("queryId"), table.queryId}, // M108: its text query
        });
    }
    return array;
}

QList<CalcEng::TableSpec> tablesFromJson(const QJsonArray &array)
{
    QList<CalcEng::TableSpec> tables;
    for (const QJsonValue &entry : array) {
        const QJsonObject item = entry.toObject();
        CalcEng::TableSpec table;
        table.name = item.value(QStringLiteral("name")).toString();
        table.range = rangeFromJson(item.value(QStringLiteral("range")).toArray());
        table.headerRow = item.value(QStringLiteral("header")).toBool(true);
        table.totalsRow = item.value(QStringLiteral("totals")).toBool(false);
        table.styleName = item.value(QStringLiteral("style")).toString();
        table.rowStripes = item.value(QStringLiteral("rowStripes")).toBool(true);
        table.colStripes = item.value(QStringLiteral("colStripes")).toBool(false);
        table.firstColumn = item.value(QStringLiteral("firstColumn")).toBool(false); // absent before M107
        table.lastColumn = item.value(QStringLiteral("lastColumn")).toBool(false);
        table.sourcePart = item.value(QStringLiteral("sourcePart")).toString();
        for (const QJsonValue &column : item.value(QStringLiteral("columns")).toArray()) {
            table.columnNames.append(column.toString());
        }
        // Absent before M69: no calculated columns, filter buttons shown.
        for (const QJsonValue &formula : item.value(QStringLiteral("calculated")).toArray()) {
            table.calculatedColumns.append(formula.toString());
        }
        table.autoFilter = item.value(QStringLiteral("autoFilter")).toBool(true);
        table.queryId = item.value(QStringLiteral("queryId")).toInt(0);
        filterExtrasFromJson(item.value(QStringLiteral("filter")).toObject(), &table.filter);
        if (table.range.isValid() && !table.name.isEmpty()) {
            tables.append(table);
        }
    }
    return tables;
}

QJsonArray definedNamesToJson(const QList<CalcEng::DefinedName> &names)
{
    QJsonArray array;
    for (const CalcEng::DefinedName &name : names) {
        array.append(QJsonObject{
            {QStringLiteral("name"), name.name},
            {QStringLiteral("sheet"), name.sheet},
            {QStringLiteral("formula"), name.formula},
            {QStringLiteral("hidden"), name.hidden},
            {QStringLiteral("comment"), name.comment},
        });
    }
    return array;
}

QList<CalcEng::DefinedName> definedNamesFromJson(const QJsonArray &array)
{
    QList<CalcEng::DefinedName> names;
    for (const QJsonValue &entry : array) {
        const QJsonObject item = entry.toObject();
        CalcEng::DefinedName name;
        name.name = item.value(QStringLiteral("name")).toString();
        name.sheet = item.value(QStringLiteral("sheet")).toInt(-1);
        name.formula = item.value(QStringLiteral("formula")).toString();
        name.hidden = item.value(QStringLiteral("hidden")).toBool();
        name.comment = item.value(QStringLiteral("comment")).toString();
        if (!name.name.isEmpty()) {
            names.append(name); // the body is parsed by Workbook::setDefinedNames
        }
    }
    return names;
}

QJsonObject stylesKeptToJson(const CalcEng::StylesKept &kept)
{
    QJsonObject numFmts;
    for (auto it = kept.numFmts.constBegin(); it != kept.numFmts.constEnd(); ++it) {
        numFmts.insert(QString::number(it.key()), it.value());
    }
    return QJsonObject{
        {QStringLiteral("fonts"), QJsonArray::fromStringList(kept.fonts)},
        {QStringLiteral("fills"), QJsonArray::fromStringList(kept.fills)},
        {QStringLiteral("borders"), QJsonArray::fromStringList(kept.borders)},
        {QStringLiteral("colors"), kept.colors},
        {QStringLiteral("extLst"), kept.extLst},
        {QStringLiteral("numFmts"), numFmts},
    };
}

CalcEng::StylesKept stylesKeptFromJson(const QJsonObject &object)
{
    CalcEng::StylesKept kept;
    const auto list = [&object](const char *name) {
        QStringList out;
        for (const QJsonValue &entry : object.value(QString::fromLatin1(name)).toArray()) {
            out.append(entry.toString());
        }
        return out;
    };
    kept.fonts = list("fonts");
    kept.fills = list("fills");
    kept.borders = list("borders");
    kept.colors = object.value(QStringLiteral("colors")).toString();
    kept.extLst = object.value(QStringLiteral("extLst")).toString();
    const QJsonObject numFmts = object.value(QStringLiteral("numFmts")).toObject();
    for (auto it = numFmts.constBegin(); it != numFmts.constEnd(); ++it) {
        kept.numFmts.insert(it.key().toInt(), it.value().toString());
    }
    return kept;
}

QJsonObject sourceToJson(const CalcEng::WorkbookSource &source)
{
    return QJsonObject{
        {QStringLiteral("windowView"), QJsonObject{{QStringLiteral("horizontalScroll"), source.view.horizontalScroll},
            {QStringLiteral("verticalScroll"), source.view.verticalScroll}, {QStringLiteral("sheetTabs"), source.view.sheetTabs}}},
        {QStringLiteral("theme"), QString::fromLatin1(source.themeXml.toBase64())},
        {QStringLiteral("themeResources"), QString::fromLatin1(source.themeResources.toBase64())},
        {QStringLiteral("title"), source.title},
        {QStringLiteral("subject"), source.subject},
        {QStringLiteral("creator"), source.creator},
        {QStringLiteral("keywords"), source.keywords},
        {QStringLiteral("description"), source.description},
        {QStringLiteral("category"), source.category},
        {QStringLiteral("created"), source.created.toString(Qt::ISODate)},
        // M66 (D-075): the parts a save carries, so a recovered workbook
        // still saves its pivot tables, slicers, controls and macros.
        {QStringLiteral("carried"), QString::fromLatin1(source.carried.toBase64())},
        {QStringLiteral("codeName"), source.codeName},
        {QStringLiteral("macroEnabled"), source.macroEnabled},
        // M74 (D-083): the pivot parts the model took over.
        {QStringLiteral("pivotParts"), QJsonArray::fromStringList(source.pivotParts)},
        {QStringLiteral("selectorCacheParts"), QJsonArray::fromStringList(source.selectorCacheParts)},
        {QStringLiteral("selectorReservedViews"), QJsonArray::fromStringList(source.selectorReservedViewNames)},
        {QStringLiteral("selectorIdentityKinds"), int(source.selectorViewIdentityKinds)},
        {QStringLiteral("selectorViewParts"), [&source] {
            QJsonObject parts;
            for (const auto &[part, names] : source.selectorViewParts.asKeyValueRange()) parts.insert(part, QJsonArray::fromStringList(names));
            return parts;
        }()},
        // M108 (D-125): the text-query connections the model took over.
        {QStringLiteral("textConnections"), [&source] {
             QJsonArray ids;
             for (const qint32 id : source.textConnections) {
                 ids.append(id);
             }
             return ids;
         }()},
        // M78 (D-087): the source's dxf table, which kept rules name.
        {QStringLiteral("dxfs"), QJsonArray::fromStringList(source.dxfs)},
        // M99 (D-115): the styles part's font, fill and border tables and
        // the named cell styles, which a save gives back as written.
        {QStringLiteral("styles"), stylesKeptToJson(source.styles)},
    };
}

CalcEng::WorkbookSource sourceFromJson(const QJsonObject &object)
{
    CalcEng::WorkbookSource source;
    const auto view = object.value(QStringLiteral("windowView")).toObject();
    source.view = {view.value(QStringLiteral("horizontalScroll")).toBool(true),
        view.value(QStringLiteral("verticalScroll")).toBool(true), view.value(QStringLiteral("sheetTabs")).toBool(true)};
    source.themeXml = QByteArray::fromBase64(object.value(QStringLiteral("theme")).toString().toLatin1());
    source.themeResources = QByteArray::fromBase64(object.value(QStringLiteral("themeResources")).toString().toLatin1());
    source.title = object.value(QStringLiteral("title")).toString();
    source.subject = object.value(QStringLiteral("subject")).toString();
    source.creator = object.value(QStringLiteral("creator")).toString();
    source.keywords = object.value(QStringLiteral("keywords")).toString();
    source.description = object.value(QStringLiteral("description")).toString();
    source.category = object.value(QStringLiteral("category")).toString();
    source.created = QDateTime::fromString(object.value(QStringLiteral("created")).toString(), Qt::ISODate);
    source.carried = QByteArray::fromBase64(object.value(QStringLiteral("carried")).toString().toLatin1());
    source.codeName = object.value(QStringLiteral("codeName")).toString();
    source.macroEnabled = object.value(QStringLiteral("macroEnabled")).toBool(false);
    for (const QJsonValue &part : object.value(QStringLiteral("pivotParts")).toArray()) {
        source.pivotParts.append(part.toString());
    }
    for (const auto &part : object.value(QStringLiteral("selectorCacheParts")).toArray()) source.selectorCacheParts.append(part.toString());
    for (const auto &name : object.value(QStringLiteral("selectorReservedViews")).toArray()) source.selectorReservedViewNames.append(name.toString());
    source.selectorViewIdentityKinds = quint8(object.value(QStringLiteral("selectorIdentityKinds")).toInt());
    const auto selectorParts = object.value(QStringLiteral("selectorViewParts")).toObject();
    for (auto it = selectorParts.begin(); it != selectorParts.end(); ++it)
        for (const auto &name : it.value().toArray()) source.selectorViewParts[it.key()].append(name.toString());
    for (const QJsonValue &dxf : object.value(QStringLiteral("dxfs")).toArray()) {
        source.dxfs.append(dxf.toString());
    }
    for (const QJsonValue &id : object.value(QStringLiteral("textConnections")).toArray()) {
        source.textConnections.append(id.toInt());
    }
    source.styles = stylesKeptFromJson(object.value(QStringLiteral("styles")).toObject());
    return source;
}

} // namespace QindaOffice::Apps::QindaCalc
