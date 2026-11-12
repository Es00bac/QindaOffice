// SPDX-License-Identifier: GPL-3.0-or-later
#include "books_agent.h"
#include <QJsonDocument>

namespace QindaOffice::Apps::Books {
namespace {
constexpr qsizetype kResultBytes = 2 * 1024 * 1024;
qsizetype bytes(const QJsonValue &value) {
    return QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact).size();
}
} // namespace

QJsonObject BooksAgent::serviceResult(const QVariant &value, const QJsonObject &page, bool readOnly) const
{
    QJsonValue result = QJsonValue::fromVariant(value);
    QJsonObject receipt{{QStringLiteral("status"), QStringLiteral("completed")}};
    if (result.isObject()) {
        const auto object = result.toObject();
        if (object.contains(QStringLiteral("ok")) && !object.value(QStringLiteral("ok")).toBool()) {
            receipt.insert(QStringLiteral("status"), QStringLiteral("validation_failed"));
            receipt.insert(QStringLiteral("message"), object.value(QStringLiteral("error")).toString());
        }
    }
    if (readOnly) {
        QString path = page.value(QStringLiteral("path")).toString();
        if (path.isEmpty() && result.isObject()) {
            for (const auto *candidate : {"rows", "lines"}) {
                const auto key = QString::fromLatin1(candidate);
                if (result.toObject().value(key).isArray()) { path = key; break; }
            }
        }
        const auto collection = path.isEmpty() ? result : result.toObject().value(path);
        if (collection.isArray()) {
            const auto all = collection.toArray();
            const int offset = page.value(QStringLiteral("offset")).toInt(0);
            const int limit = page.value(QStringLiteral("limit")).toInt(200);
            QJsonArray rows;
            qsizetype used = 0;
            for (qsizetype i = offset; i < all.size() && rows.size() < limit; ++i) {
                const auto size = bytes(all[i]);
                if (used + size > kResultBytes / 2) break;
                used += size;
                rows.append(all[i]);
            }
            if (offset < all.size() && rows.isEmpty()) {
                return {{QStringLiteral("status"), QStringLiteral("result_too_large")},
                    {QStringLiteral("message"), QStringLiteral("One row exceeds the result limit. Use the matching file export or a narrower query.")}};
            }
            if (path.isEmpty()) result = rows;
            else {
                auto object = result.toObject();
                object.insert(path, rows);
                result = object;
            }
            const qsizetype next = qsizetype(offset) + rows.size();
            receipt.insert(QStringLiteral("page"), QJsonObject{
                {QStringLiteral("path"), path}, {QStringLiteral("offset"), offset},
                {QStringLiteral("returned"), rows.size()}, {QStringLiteral("total"), all.size()},
                {QStringLiteral("next_offset"), next < all.size() ? QJsonValue(next) : QJsonValue(QJsonValue::Null)},
                {QStringLiteral("truncated"), next < all.size()}});
        } else if (!page.isEmpty()) {
            return {{QStringLiteral("status"), QStringLiteral("validation_failed")},
                {QStringLiteral("message"), QStringLiteral("_page.path must name an array in this result (empty for a top-level list)")}};
        }
    }
    // Never lose a committed operation's receipt because an import/report
    // returns more than the transport's 8 MiB. Omit whole fields explicitly;
    // retain scalar outcomes, IDs and counts. Read callers can page/export.
    if (bytes(result) > kResultBytes) {
        QJsonArray omitted;
        QJsonObject compact;
        qsizetype used = 0;
        if (result.isObject()) {
            const auto object = result.toObject();
            for (auto it = object.begin(); it != object.end(); ++it) {
                const auto size = bytes(it.value());
                if (size > 65536 || used + size > kResultBytes / 2) omitted.append(it.key());
                else { compact.insert(it.key(), it.value()); used += size; }
            }
        } else omitted.append(QStringLiteral("result"));
        result = compact;
        receipt.insert(QStringLiteral("result_truncated"), true);
        receipt.insert(QStringLiteral("omitted_fields"), omitted);
        receipt.insert(QStringLiteral("message"), QStringLiteral("Operation returned an oversized result; whole fields were omitted. Narrow/page the query or use file export."));
    }
    receipt.insert(QStringLiteral("result"), result);
    return receipt;
}
} // namespace QindaOffice::Apps::Books
