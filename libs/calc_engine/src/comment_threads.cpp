// SPDX-License-Identifier: GPL-3.0-or-later
#include "comment_threads.h"
#include "sheet.h"
#include <QDateTime>
#include <QHash>
#include <QSet>
#include <QRegularExpression>
#include <QUuid>

namespace QindaOffice::Calc {
namespace {
QString key(const QString &id) { return id.toUpper(); }
QString freshId() { return QUuid::createUuid().toString().toUpper(); }
bool validId(const QString &id)
{
    static const QRegularExpression guid(QStringLiteral("^\\{[0-9A-F]{8}-[0-9A-F]{4}-[0-9A-F]{4}-[0-9A-F]{4}-[0-9A-F]{12}\\}$"), QRegularExpression::CaseInsensitiveOption);
    return guid.match(id).hasMatch();
}
QString add(CommentThreads *state, const CellAddr &at, const QString &parent, const CommentPerson &person,
            const QString &text, QString *id)
{
    if (!state->managed && !state->sourcePart.isEmpty()) return QStringLiteral("This worksheet's comment metadata is read-only.");
    if (!at.isValid() || at.row >= Sheet::kMaxRows || at.col >= Sheet::kMaxCols || text.trimmed().isEmpty()
        || person.id.isEmpty() || person.displayName.trimmed().isEmpty()) {
        return QStringLiteral("Enter comment text and an author for a valid cell.");
    }
    CommentThreads next = *state;
    bool known = false;
    for (const auto &author : next.people) {
        if (key(author.id) == key(person.id)) {
            if (author.displayName != person.displayName || author.userId != person.userId || author.providerId != person.providerId) {
                return QStringLiteral("This author identity already belongs to another person.");
            }
            known = true;
        }
    }
    if (!known) next.people.append(person);
    ThreadedComment comment;
    comment.id = freshId();
    comment.parentId = parent;
    comment.personId = person.id;
    comment.cell = at;
    comment.text = text;
    comment.dateTime = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    next.comments.append(comment);
    next.managed = true;
    if (const QString why = validateCommentThreads(next); !why.isEmpty()) return why;
    *state = std::move(next);
    if (id != nullptr) *id = comment.id;
    return {};
}
}

const ThreadedComment *commentById(const CommentThreads &state, const QString &id)
{
    for (const auto &comment : state.comments) if (key(comment.id) == key(id)) return &comment;
    return nullptr;
}
QHash<QString, QString> commentRoots(const CommentThreads &state)
{
    QHash<QString, const ThreadedComment *> lookup;
    for (const auto &c : state.comments) lookup.insert(key(c.id), &c);
    QHash<QString, QString> roots;
    for (const auto &c : state.comments) {
        QString at = key(c.id), root;
        QStringList path;
        QSet<QString> seen;
        while (!roots.contains(at) && lookup.contains(at) && !seen.contains(at)) {
            seen.insert(at);
            path.append(at);
            const auto *entry = lookup.value(at);
            if (entry->parentId.isEmpty()) { root = entry->id; break; }
            at = key(entry->parentId);
        }
        if (root.isEmpty()) root = roots.value(at);
        for (const auto &step : path) roots.insert(step, root);
    }
    return roots;
}
QString commentRootId(const CommentThreads &state, const QString &id)
{
    return commentRoots(state).value(key(id));
}
const ThreadedComment *commentThreadAt(const CommentThreads &state, const CellAddr &at)
{
    for (const auto &comment : state.comments) if (comment.parentId.isEmpty() && comment.cell == at) return &comment;
    return nullptr;
}
QString validateCommentThreads(const CommentThreads &state)
{
    QSet<QString> people, messages;
    QSet<quint64> roots;
    for (const auto &person : state.people) {
        if (!validId(person.id) || people.contains(key(person.id))) return QStringLiteral("Comment author IDs must be unique GUIDs.");
        people.insert(key(person.id));
    }
    for (const auto &comment : state.comments) {
        if (!validId(comment.id) || messages.contains(key(comment.id))) return QStringLiteral("Comment IDs must be unique GUIDs.");
        messages.insert(key(comment.id));
        if (!people.contains(key(comment.personId))) return QStringLiteral("A comment refers to an unknown author.");
        if (!comment.cell.isValid() || comment.cell.row >= Sheet::kMaxRows || comment.cell.col >= Sheet::kMaxCols) return QStringLiteral("A comment has an invalid cell anchor.");
        if (comment.parentId.isEmpty()) {
            if (roots.contains(comment.cell.key())) return QStringLiteral("A cell can contain only one comment thread.");
            roots.insert(comment.cell.key());
        }
    }
    const auto rootsById = commentRoots(state);
    QHash<QString, CellAddr> anchors;
    for (const auto &c : state.comments) if (c.parentId.isEmpty()) anchors.insert(key(c.id), c.cell);
    for (const auto &comment : state.comments) {
        const QString root = rootsById.value(key(comment.id));
        if (root.isEmpty() || anchors.value(key(root)) != comment.cell) return QStringLiteral("A comment has a missing, cyclic or differently anchored parent.");
    }
    return {};
}
CommentPerson makeCommentPerson(const QString &name)
{
    return {freshId(), name, {}, {}, {}};
}
QString addCommentThread(CommentThreads *state, const CellAddr &at, const CommentPerson &person, const QString &text, QString *rootId)
{
    if (commentThreadAt(*state, at) != nullptr) return QStringLiteral("This cell already has a comment thread.");
    return add(state, at, {}, person, text, rootId);
}
QString replyToComment(CommentThreads *state, const QString &rootId, const CommentPerson &person, const QString &text, QString *id)
{
    const auto *root = commentById(*state, rootId);
    if (root == nullptr || !root->parentId.isEmpty()) return QStringLiteral("The comment thread no longer exists.");
    if (root->done) return QStringLiteral("Reopen this thread before replying.");
    return add(state, root->cell, root->id, person, text, id);
}
QString editThreadComment(CommentThreads *state, const QString &id, const QString &text)
{
    if (text.trimmed().isEmpty()) return QStringLiteral("A comment cannot be empty.");
    for (auto &comment : state->comments) {
        if (key(comment.id) == key(id)) {
            comment.text = text;
            state->managed = true;
            return {};
        }
    }
    return QStringLiteral("The comment no longer exists.");
}
QString resolveCommentThread(CommentThreads *state, const QString &rootId, bool resolved)
{
    for (auto &comment : state->comments) {
        if (key(comment.id) == key(rootId) && comment.parentId.isEmpty()) {
            comment.done = resolved;
            state->managed = true;
            return {};
        }
    }
    return QStringLiteral("The comment thread no longer exists.");
}
QString deleteCommentReply(CommentThreads *state, const QString &id)
{
    const auto *reply = commentById(*state, id);
    if (reply == nullptr || reply->parentId.isEmpty()) return QStringLiteral("Select a reply to delete.");
    const QString parent = reply->parentId;
    state->comments.removeIf([&](const auto &c) { return key(c.id) == key(id); });
    for (auto &c : state->comments) if (key(c.parentId) == key(id)) c.parentId = parent;
    state->managed = true;
    return {};
}
QString deleteCommentThread(CommentThreads *state, const QString &rootId)
{
    const auto *root = commentById(*state, rootId);
    if (root == nullptr || !root->parentId.isEmpty()) return QStringLiteral("The comment thread no longer exists.");
    QSet<QString> remove;
    const auto roots = commentRoots(*state);
    for (const auto &comment : state->comments) if (key(roots.value(key(comment.id))) == key(rootId)) remove.insert(key(comment.id));
    state->comments.removeIf([&](const ThreadedComment &comment) { return remove.contains(key(comment.id)); });
    state->managed = true;
    return {};
}
void mapCommentThreads(CommentThreads *state, const std::function<std::optional<CellAddr>(CellAddr)> &map)
{
    QList<ThreadedComment> kept;
    for (auto comment : state->comments) {
        if (const auto to = map(comment.cell)) {
            comment.cell = *to;
            kept.append(comment);
        }
    }
    state->comments = kept;
}
CommentThreads duplicateCommentThreads(const CommentThreads &state)
{
    CommentThreads out = state;
    QHash<QString, QString> ids;
    for (const auto &comment : out.comments) ids.insert(key(comment.id), freshId());
    for (auto &comment : out.comments) {
        comment.id = ids.value(key(comment.id));
        if (!comment.parentId.isEmpty()) comment.parentId = ids.value(key(comment.parentId));
    }
    out.sourcePart.clear();
    out.originalComments.clear();
    out.managed = true;
    return out;
}
QString commentThreadTranscript(const CommentThreads &state, const QString &rootId)
{
    QStringList lines;
    const auto roots = commentRoots(state);
    QHash<QString, QString> authors;
    for (const auto &person : state.people) authors.insert(key(person.id), person.displayName);
    for (const auto &comment : state.comments) {
        if (key(roots.value(key(comment.id))) != key(rootId)) continue;
        lines.append(authors.value(key(comment.personId)) + QStringLiteral(": ") + comment.text);
    }
    return lines.join(QLatin1Char('\n'));
}
} // namespace QindaOffice::Calc
