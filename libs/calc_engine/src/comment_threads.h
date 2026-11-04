// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Native SpreadsheetML threaded comments (M111, D-128). Notes remain
// CellComment; a thread has stable message/person identities and reply links.
// These values are document state, copied with undo and recovery. Source XML
// retains mentions/extensions; the IO writer patches only edited fields.
#include "value.h"
#include <QByteArray>
#include <QJsonObject>
#include <QHash>
#include <QString>
#include <QList>
#include <functional>

namespace QindaOffice::Calc {

struct CommentPerson {
    QString id;
    QString displayName;
    QString userId;
    QString providerId;
    QByteArray sourceXml;
    bool operator==(const CommentPerson &) const = default;
};
struct ThreadedComment {
    QString id;
    QString parentId; // empty: root; otherwise a message in this thread
    QString personId;
    CellAddr cell;
    QString text;
    QString dateTime; // original UTC lexical spelling, including its precision
    bool done = false;
    QByteArray sourceXml;
    bool operator==(const ThreadedComment &) const = default;
};
struct CommentThreads {
    QList<CommentPerson> people;
    QList<ThreadedComment> comments;
    QList<ThreadedComment> originalComments;
    QByteArray sourceXml;
    QByteArray peopleXml;
    QString sourcePart;
    // False only for old recovery state or an unmodelled malformed import:
    // calc_io's carry path still owns those parts. New edits claim ownership.
    bool managed = false;
    bool operator==(const CommentThreads &) const = default;
};

// Empty string on success. Checks identities, author links, parent cycles,
// anchors and one root per cell. Does not invent missing author information.
[[nodiscard]] QString validateCommentThreads(const CommentThreads &state);
[[nodiscard]] QHash<QString, QString> commentRoots(const CommentThreads &state);
[[nodiscard]] QString commentRootId(const CommentThreads &state, const QString &id);
[[nodiscard]] const ThreadedComment *commentById(const CommentThreads &state, const QString &id);
[[nodiscard]] const ThreadedComment *commentThreadAt(const CommentThreads &state, const CellAddr &at);
[[nodiscard]] CommentPerson makeCommentPerson(const QString &name);
// Empty string on success; failed operations leave state unchanged. One caller
// owns serialization/undo/protection. `rootId`/`id` are identities, not row indexes.
[[nodiscard]] QString addCommentThread(CommentThreads *state, const CellAddr &at, const CommentPerson &person,
                                        const QString &text, QString *rootId = nullptr);
[[nodiscard]] QString replyToComment(CommentThreads *state, const QString &rootId, const CommentPerson &person,
                                     const QString &text, QString *id = nullptr);
[[nodiscard]] QString editThreadComment(CommentThreads *state, const QString &id, const QString &text);
[[nodiscard]] QString resolveCommentThread(CommentThreads *state, const QString &rootId, bool resolved);
// Delete one reply; replies that pointed to it inherit its parent.
[[nodiscard]] QString deleteCommentReply(CommentThreads *state, const QString &id);
[[nodiscard]] QString deleteCommentThread(CommentThreads *state, const QString &rootId);
// All messages follow their root's cell; nullopt removes the whole thread.
void mapCommentThreads(CommentThreads *state, const std::function<std::optional<CellAddr>(CellAddr)> &map);
// A sheet copy needs fresh message IDs, while authors remain the same people.
[[nodiscard]] CommentThreads duplicateCommentThreads(const CommentThreads &state);
[[nodiscard]] QString commentThreadTranscript(const CommentThreads &state, const QString &rootId);
[[nodiscard]] QJsonObject commentThreadsToJson(const CommentThreads &state);
[[nodiscard]] CommentThreads commentThreadsFromJson(const QJsonObject &json);

} // namespace QindaOffice::Calc
