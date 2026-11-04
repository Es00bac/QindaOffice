// SPDX-License-Identifier: GPL-3.0-or-later
// The recovery payload's cell styles, table styles and default formats
// (calc_recovery_formats.h, M107, D-124).

#include "calc_recovery_formats.h"

#include "calc_style_json.h"

#include <QJsonArray>

namespace QindaOffice::Apps::QindaCalc {

namespace {

QJsonValue edgeToJson(const std::optional<CalcEng::BorderEdge> &edge)
{
    if (!edge.has_value() || !edge->visible()) {
        return QJsonValue();
    }
    QJsonObject object{{QStringLiteral("s"), QString::fromLatin1(CalcEng::borderStyleName(edge->style))}};
    if (edge->color.has_value()) {
        object.insert(QStringLiteral("c"), colorToJson(*edge->color));
    }
    return object;
}

std::optional<CalcEng::BorderEdge> edgeFromJson(const QJsonValue &value)
{
    if (!value.isObject()) {
        return std::nullopt;
    }
    const QJsonObject object = value.toObject();
    CalcEng::BorderEdge edge;
    edge.style = CalcEng::borderStyleFromName(object.value(QStringLiteral("s")).toString()).value_or(CalcEng::BorderStyle::Thin);
    edge.color = colorFromJson(object.value(QStringLiteral("c")));
    return edge;
}

QJsonObject elementToJson(CalcEng::TableElement type, const CalcEng::ElementFormat &f)
{
    QJsonObject o{{QStringLiteral("type"), QString::fromLatin1(CalcEng::tableElementName(type))}};
    const auto put = [&o](const char *key, const QJsonValue &value) {
        if (!value.isNull()) {
            o.insert(QString::fromLatin1(key), value);
        }
    };
    if (f.bold) put("b", *f.bold);
    if (f.italic) put("i", *f.italic);
    if (f.strikeout) put("st", *f.strikeout);
    if (f.underline) put("u", QString::fromLatin1(CalcEng::underlineName(*f.underline)));
    if (f.fontColor) put("fc", colorToJson(*f.fontColor));
    if (f.fill) put("fill", colorToJson(*f.fill));
    put("l", edgeToJson(f.left));
    put("r", edgeToJson(f.right));
    put("t", edgeToJson(f.top));
    put("bt", edgeToJson(f.bottom));
    put("v", edgeToJson(f.vertical));
    put("h", edgeToJson(f.horizontal));
    if (f.stripeSize != 1) put("size", f.stripeSize);
    if (f.dxfId >= 0) put("dxf", f.dxfId);
    if (!f.extra.isEmpty()) put("extra", f.extra);
    return o;
}

CalcEng::ElementFormat elementFromJson(const QJsonObject &o)
{
    CalcEng::ElementFormat f;
    if (o.contains(QStringLiteral("b"))) f.bold = o.value(QStringLiteral("b")).toBool();
    if (o.contains(QStringLiteral("i"))) f.italic = o.value(QStringLiteral("i")).toBool();
    if (o.contains(QStringLiteral("st"))) f.strikeout = o.value(QStringLiteral("st")).toBool();
    if (o.contains(QStringLiteral("u"))) f.underline = CalcEng::underlineFromName(o.value(QStringLiteral("u")).toString());
    f.fontColor = colorFromJson(o.value(QStringLiteral("fc")));
    f.fill = colorFromJson(o.value(QStringLiteral("fill")));
    f.left = edgeFromJson(o.value(QStringLiteral("l")));
    f.right = edgeFromJson(o.value(QStringLiteral("r")));
    f.top = edgeFromJson(o.value(QStringLiteral("t")));
    f.bottom = edgeFromJson(o.value(QStringLiteral("bt")));
    f.vertical = edgeFromJson(o.value(QStringLiteral("v")));
    f.horizontal = edgeFromJson(o.value(QStringLiteral("h")));
    f.stripeSize = o.value(QStringLiteral("size")).toInt(1);
    f.dxfId = o.value(QStringLiteral("dxf")).toInt(-1);
    f.extra = o.value(QStringLiteral("extra")).toString();
    return f;
}

} // namespace

QJsonObject formatsToJson(const CalcEng::WorkbookFormats &formats)
{
    QJsonArray named;
    for (const CalcEng::NamedStyle &style : formats.namedStyles) {
        named.append(QJsonObject{{QStringLiteral("name"), style.name},
                                 {QStringLiteral("builtin"), style.builtinId},
                                 {QStringLiteral("custom"), style.customBuiltin},
                                 {QStringLiteral("level"), style.iLevel},
                                 {QStringLiteral("hidden"), style.hidden},
                                 {QStringLiteral("includes"), int(style.includes)},
                                 {QStringLiteral("ext"), style.extLst},
                                 {QStringLiteral("format"), styleToJson(style.format)}});
    }
    QJsonArray tableStyles;
    for (const CalcEng::TableStyleDef &style : formats.tableStyles.custom) {
        QJsonArray elements;
        for (const auto &[type, format] : style.elements) {
            elements.append(elementToJson(type, format));
        }
        tableStyles.append(QJsonObject{{QStringLiteral("name"), style.name},
                                       {QStringLiteral("table"), style.forTable},
                                       {QStringLiteral("pivot"), style.forPivot},
                                       {QStringLiteral("elements"), elements}});
    }
    return QJsonObject{{QStringLiteral("named"), named},
                       {QStringLiteral("tableStyles"), tableStyles},
                       {QStringLiteral("defaultTable"), formats.tableStyles.defaultTable},
                       {QStringLiteral("defaultPivot"), formats.tableStyles.defaultPivot}};
}

CalcEng::WorkbookFormats formatsFromJson(const QJsonObject &object)
{
    CalcEng::WorkbookFormats formats;
    for (const QJsonValue &entry : object.value(QStringLiteral("named")).toArray()) {
        const QJsonObject o = entry.toObject();
        CalcEng::NamedStyle style;
        style.name = o.value(QStringLiteral("name")).toString();
        style.builtinId = o.value(QStringLiteral("builtin")).toInt(-1);
        style.customBuiltin = o.value(QStringLiteral("custom")).toBool();
        style.iLevel = o.value(QStringLiteral("level")).toInt(-1);
        style.hidden = o.value(QStringLiteral("hidden")).toBool();
        style.includes = CalcEng::StyleGroups(o.value(QStringLiteral("includes")).toInt(CalcEng::kAllStyleGroups));
        style.extLst = o.value(QStringLiteral("ext")).toString();
        style.format = styleFromJson(o.value(QStringLiteral("format")).toObject());
        formats.namedStyles.append(style);
    }
    for (const QJsonValue &entry : object.value(QStringLiteral("tableStyles")).toArray()) {
        const QJsonObject o = entry.toObject();
        CalcEng::TableStyleDef style;
        style.name = o.value(QStringLiteral("name")).toString();
        style.forTable = o.value(QStringLiteral("table")).toBool(true);
        style.forPivot = o.value(QStringLiteral("pivot")).toBool(false);
        for (const QJsonValue &element : o.value(QStringLiteral("elements")).toArray()) {
            const QJsonObject e = element.toObject();
            if (const auto type = CalcEng::tableElementFromName(e.value(QStringLiteral("type")).toString())) {
                style.elements.append({*type, elementFromJson(e)});
            }
        }
        formats.tableStyles.custom.append(style);
    }
    if (object.contains(QStringLiteral("defaultTable"))) {
        formats.tableStyles.defaultTable = object.value(QStringLiteral("defaultTable")).toString();
        formats.tableStyles.defaultPivot = object.value(QStringLiteral("defaultPivot")).toString();
    }
    return formats;
}

void sheetFormatsToJson(const QHash<qint32, qint32> &rowStyles, const QHash<qint32, qint32> &colStyles, qreal defaultColWidth,
                        QJsonObject *out)
{
    const auto pairs = [](const QHash<qint32, qint32> &map) {
        QJsonArray array;
        for (auto it = map.constBegin(); it != map.constEnd(); ++it) {
            array.append(QJsonArray{it.key(), it.value()});
        }
        return array;
    };
    if (!rowStyles.isEmpty()) {
        out->insert(QStringLiteral("rowStyles"), pairs(rowStyles));
    }
    if (!colStyles.isEmpty()) {
        out->insert(QStringLiteral("colStyles"), pairs(colStyles));
    }
    if (defaultColWidth > 0) {
        out->insert(QStringLiteral("defaultColWidth"), defaultColWidth);
    }
}

void sheetFormatsFromJson(const QJsonObject &object, QHash<qint32, qint32> *rowStyles, QHash<qint32, qint32> *colStyles,
                          qreal *defaultColWidth)
{
    const auto read = [&object](const char *key, QHash<qint32, qint32> *map) {
        for (const QJsonValue &entry : object.value(QString::fromLatin1(key)).toArray()) {
            const QJsonArray pair = entry.toArray();
            if (pair.size() == 2) {
                map->insert(pair.at(0).toInt(), pair.at(1).toInt());
            }
        }
    };
    read("rowStyles", rowStyles);
    read("colStyles", colStyles);
    *defaultColWidth = object.value(QStringLiteral("defaultColWidth")).toDouble(0);
}

} // namespace QindaOffice::Apps::QindaCalc
