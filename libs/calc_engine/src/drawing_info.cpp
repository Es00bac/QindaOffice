// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_info.h"
namespace QindaOffice::Calc {
QJsonObject drawingInfoToJson(const DrawingInfo &info)
{
    return {{QStringLiteral("name"), info.name}, {QStringLiteral("title"), info.title},
        {QStringLiteral("description"), info.description}, {QStringLiteral("decorative"), info.decorative},
        {QStringLiteral("initialized"), info.initialized}, {QStringLiteral("edited"), info.edited}};
}
DrawingInfo drawingInfoFromJson(const QJsonObject &object)
{
    return {object.value(QStringLiteral("name")).toString(), object.value(QStringLiteral("title")).toString(),
        object.value(QStringLiteral("description")).toString(), object.value(QStringLiteral("decorative")).toBool(),
        object.value(QStringLiteral("initialized")).toBool(), object.value(QStringLiteral("edited")).toBool()};
}
}
