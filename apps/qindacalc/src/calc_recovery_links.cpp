// SPDX-License-Identifier: GPL-3.0-or-later
// Links to other workbooks in the crash-recovery payload
// (calc_recovery_links.h).

#include "calc_recovery_links.h"

#include "calc_recovery_values.h"

#include <QJsonObject>

namespace QindaOffice::Apps::QindaCalc {

QJsonArray externalLinksToJson(const QList<CalcEng::ExternalLink> &links)
{
    QJsonArray out;
    for (const CalcEng::ExternalLink &link : links) {
        QJsonArray names;
        for (const CalcEng::ExternalName &name : link.names) {
            names.append(QJsonObject{{QStringLiteral("name"), name.name},
                                     {QStringLiteral("refersTo"), name.refersTo},
                                     {QStringLiteral("sheetId"), name.sheetId}});
        }
        QJsonArray caches;
        for (const CalcEng::ExternalSheetCache &cache : link.caches) {
            QJsonArray cells;
            for (auto it = cache.cells.constBegin(); it != cache.cells.constEnd(); ++it) {
                QJsonObject cell = valueToJson(it.value());
                cell.insert(QStringLiteral("r"), int(it.key() & 0xffffffffu));
                cell.insert(QStringLiteral("c"), int(it.key() >> 32));
                cells.append(cell);
            }
            caches.append(QJsonObject{{QStringLiteral("sheetId"), cache.sheetId},
                                      {QStringLiteral("refreshError"), cache.refreshError},
                                      {QStringLiteral("cells"), cells}});
        }
        out.append(QJsonObject{{QStringLiteral("kind"), int(link.kind)},
                               {QStringLiteral("target"), link.target},
                               {QStringLiteral("targetType"), link.targetType},
                               {QStringLiteral("sheetNames"), QJsonArray::fromStringList(link.sheetNames)},
                               {QStringLiteral("names"), names},
                               {QStringLiteral("caches"), caches},
                               {QStringLiteral("status"), int(link.status)},
                               {QStringLiteral("sourcePart"), link.sourcePart},
                               {QStringLiteral("modified"), link.modified}});
    }
    return out;
}

QList<CalcEng::ExternalLink> externalLinksFromJson(const QJsonArray &array)
{
    QList<CalcEng::ExternalLink> out;
    for (const QJsonValue &entry : array) {
        const QJsonObject object = entry.toObject();
        CalcEng::ExternalLink link;
        link.kind = CalcEng::ExternalLink::Kind(qBound(0, object.value(QStringLiteral("kind")).toInt(), int(CalcEng::ExternalLink::Kind::Ole)));
        link.target = object.value(QStringLiteral("target")).toString();
        link.targetType = object.value(QStringLiteral("targetType")).toString();
        for (const QJsonValue &name : object.value(QStringLiteral("sheetNames")).toArray()) {
            link.sheetNames.append(name.toString());
        }
        for (const QJsonValue &value : object.value(QStringLiteral("names")).toArray()) {
            const QJsonObject name = value.toObject();
            link.names.append({name.value(QStringLiteral("name")).toString(), name.value(QStringLiteral("refersTo")).toString(),
                               name.value(QStringLiteral("sheetId")).toInt(-1)});
        }
        for (const QJsonValue &value : object.value(QStringLiteral("caches")).toArray()) {
            const QJsonObject cacheObject = value.toObject();
            CalcEng::ExternalSheetCache cache;
            cache.sheetId = cacheObject.value(QStringLiteral("sheetId")).toInt();
            cache.refreshError = cacheObject.value(QStringLiteral("refreshError")).toBool();
            for (const QJsonValue &cellValue : cacheObject.value(QStringLiteral("cells")).toArray()) {
                const QJsonObject cell = cellValue.toObject();
                const CalcEng::CellAddr addr{cell.value(QStringLiteral("r")).toInt(), cell.value(QStringLiteral("c")).toInt()};
                cache.cells.insert(addr.key(), valueFromJson(cell));
            }
            link.caches.append(cache);
        }
        link.status = CalcEng::ExternalLink::Status(
            qBound(0, object.value(QStringLiteral("status")).toInt(), int(CalcEng::ExternalLink::Status::SheetNotFound)));
        link.sourcePart = object.value(QStringLiteral("sourcePart")).toString();
        link.modified = object.value(QStringLiteral("modified")).toBool();
        out.append(link);
    }
    return out;
}

} // namespace QindaOffice::Apps::QindaCalc
