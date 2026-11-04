// SPDX-License-Identifier: GPL-3.0-or-later
#include "comment_threads.h"
#include <QJsonArray>

namespace QindaOffice::Calc {
namespace {
QJsonArray messagesJson(const QList<ThreadedComment> &comments)
{
    QJsonArray out;
    for (const auto &c : comments) {
        out.append(QJsonObject{{QStringLiteral("id"), c.id}, {QStringLiteral("parent"), c.parentId},
                              {QStringLiteral("person"), c.personId}, {QStringLiteral("row"), c.cell.row},
                              {QStringLiteral("col"), c.cell.col}, {QStringLiteral("text"), c.text},
                              {QStringLiteral("time"), c.dateTime}, {QStringLiteral("done"), c.done},
                              {QStringLiteral("xml"), QString::fromLatin1(c.sourceXml.toBase64())}});
    }
    return out;
}
QList<ThreadedComment> messagesFromJson(const QJsonArray &array)
{
    QList<ThreadedComment> out;
    for (const auto &value : array) {
        const auto json = value.toObject();
        ThreadedComment c;
        c.id = json.value(QStringLiteral("id")).toString();
        c.parentId = json.value(QStringLiteral("parent")).toString();
        c.personId = json.value(QStringLiteral("person")).toString();
        c.cell = {json.value(QStringLiteral("row")).toInt(-1), json.value(QStringLiteral("col")).toInt(-1)};
        c.text = json.value(QStringLiteral("text")).toString();
        c.dateTime = json.value(QStringLiteral("time")).toString();
        c.done = json.value(QStringLiteral("done")).toBool();
        c.sourceXml = QByteArray::fromBase64(json.value(QStringLiteral("xml")).toString().toLatin1());
        out.append(c);
    }
    return out;
}
}
QJsonObject commentThreadsToJson(const CommentThreads &state)
{
    QJsonArray people;
    for (const auto &p : state.people) {
        people.append(QJsonObject{{QStringLiteral("id"), p.id}, {QStringLiteral("name"), p.displayName},
                                   {QStringLiteral("user"), p.userId}, {QStringLiteral("provider"), p.providerId},
                                   {QStringLiteral("xml"), QString::fromLatin1(p.sourceXml.toBase64())}});
    }
    return {{QStringLiteral("people"), people}, {QStringLiteral("comments"), messagesJson(state.comments)},
            {QStringLiteral("original"), messagesJson(state.originalComments)}, {QStringLiteral("part"), state.sourcePart},
            {QStringLiteral("xml"), QString::fromLatin1(state.sourceXml.toBase64())},
            {QStringLiteral("peopleXml"), QString::fromLatin1(state.peopleXml.toBase64())}, {QStringLiteral("managed"), state.managed}};
}
CommentThreads commentThreadsFromJson(const QJsonObject &json)
{
    CommentThreads state;
    for (const auto &value : json.value(QStringLiteral("people")).toArray()) {
        const auto p = value.toObject();
        state.people.append({p.value(QStringLiteral("id")).toString(), p.value(QStringLiteral("name")).toString(),
                             p.value(QStringLiteral("user")).toString(), p.value(QStringLiteral("provider")).toString(),
                             QByteArray::fromBase64(p.value(QStringLiteral("xml")).toString().toLatin1())});
    }
    state.comments = messagesFromJson(json.value(QStringLiteral("comments")).toArray());
    state.originalComments = messagesFromJson(json.value(QStringLiteral("original")).toArray());
    state.sourcePart = json.value(QStringLiteral("part")).toString();
    state.sourceXml = QByteArray::fromBase64(json.value(QStringLiteral("xml")).toString().toLatin1());
    state.peopleXml = QByteArray::fromBase64(json.value(QStringLiteral("peopleXml")).toString().toLatin1());
    state.managed = json.value(QStringLiteral("managed")).toBool();
    return state;
}
} // namespace QindaOffice::Calc
