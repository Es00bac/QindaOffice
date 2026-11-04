// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_threads.h"
#include "xlsx_parts.h"
#include "xlsx_text.h"
#include "workbook.h"
#include "ooxml_package.h"
#include "ooxml_xml.h"

namespace QindaOffice::Calc::IO {
namespace {
const QString kNs = QStringLiteral("http://schemas.microsoft.com/office/spreadsheetml/2018/threadedcomments");
}
void readThreadedComments(Workbook *book, QStringList *warnings, bool onlyUnclaimed)
{
    const auto package = Ooxml::Package::fromData(book->source.carried);
    if (!package) return;
    QList<CommentPerson> people;
    QByteArray peopleXml;
    for (const auto &rel : package->relationships(package->mainPart())) {
        if (rel.external || !rel.type.endsWith(QLatin1String("/person"))) continue;
        const auto part = package->targetPart(package->mainPart(), rel);
        const auto root = package->xml(part);
        if (!root || !root->is(kNs, u"personList")) continue;
        if (peopleXml.isEmpty()) peopleXml = package->data(part);
        for (const auto *person : root->elements(kNs, u"person")) {
            people.append({person->attr(u"id"), decodeXString(person->attr(u"displayName")), decodeXString(person->attr(u"userId")), decodeXString(person->attr(u"providerId")),
                           Ooxml::serializeDocument(*person)});
        }
    }
    for (qint32 i = 0; i < book->sheetCount(); ++i) {
        Sheet &sheet = book->sheetAt(i);
        if (onlyUnclaimed && (sheet.threadedComments().managed || !sheet.threadedComments().sourcePart.isEmpty())) continue;
        CommentThreads state;
        state.managed = true;
        state.people = people;
        state.peopleXml = peopleXml;
        bool found = false;
        QString why;
        for (const auto &rel : package->relationships(sheet.source().part)) {
            if (rel.external || !rel.type.endsWith(QLatin1String("/threadedComment"))) continue;
            if (found) { why = QStringLiteral("more than one threaded-comment part"); break; }
            found = true;
            state.sourcePart = package->targetPart(sheet.source().part, rel);
            state.sourceXml = package->data(state.sourcePart);
            const auto root = package->xml(state.sourcePart);
            if (!root || !root->is(kNs, u"ThreadedComments")) { why = QStringLiteral("malformed threaded-comment XML"); break; }
            for (const auto *entry : root->elements(kNs, u"threadedComment")) {
                ThreadedComment c;
                c.id = entry->attr(u"id");
                c.parentId = entry->attr(u"parentId");
                c.personId = entry->attr(u"personId");
                c.cell = addrFromText(entry->attr(u"ref")).value_or(CellAddr{});
                c.dateTime = entry->attr(u"dT");
                c.done = entry->attr(u"done") == QLatin1String("1") || entry->attr(u"done") == QLatin1String("true");
                if (const auto *text = entry->child(kNs, u"text")) c.text = decodeXString(text->text());
                c.sourceXml = Ooxml::serializeDocument(*entry);
                state.comments.append(c);
            }
            // ref is optional on replies; resolve the graph once, then inherit anchors.
            const auto roots = commentRoots(state);
            QHash<QString, CellAddr> anchors;
            for (const auto &c : state.comments) if (c.parentId.isEmpty()) anchors.insert(c.id.toUpper(), c.cell);
            for (auto &c : state.comments) {
                if (!c.cell.isValid()) c.cell = anchors.value(roots.value(c.id.toUpper()).toUpper(), CellAddr{});
            }
            why = validateCommentThreads(state);
        }
        if (!why.isEmpty()) {
            // AGENT-GUARD: claiming malformed metadata would replace it with a
            // partial interpretation on save. Leave ownership with the old carry path.
            if (warnings != nullptr) warnings->append(QStringLiteral("Comment threads on %1 remain read-only: %2.").arg(sheet.name(), why));
            state.comments.clear();
            state.originalComments.clear();
            state.managed = false;
            sheet.setThreadedComments(std::move(state));
            continue;
        }
        state.originalComments = state.comments;
        if (onlyUnclaimed) {
            // Older recovery payloads kept threads as opaque parts and notes as
            // their editing proxy. Honor that proxy's deletions/edits, then map
            // surviving conversations through the recorded structural journal.
            QHash<quint64, QString> originalNotes;
            for (const auto &rel : package->relationships(sheet.source().part)) {
                if (rel.external || !rel.type.endsWith(QLatin1String("/comments"))) continue;
                const auto noteRoot = package->xml(package->targetPart(sheet.source().part, rel));
                if (!noteRoot) continue;
                const auto *list = noteRoot->child(u"http://schemas.openxmlformats.org/spreadsheetml/2006/main", u"commentList");
                if (!list) continue;
                for (const auto *note : list->elements()) {
                    const auto at = addrFromText(note->attr(u"ref"));
                    const auto *text = note->child(u"http://schemas.openxmlformats.org/spreadsheetml/2006/main", u"text");
                    if (at && text) originalNotes.insert(at->key(), text->text());
                }
            }
            QList<QString> removed;
            for (const auto &c : state.comments) {
                if (!c.parentId.isEmpty() || !originalNotes.contains(c.cell.key())) continue;
                const auto moved = mapSourceCell(sheet.source().steps, c.cell);
                const auto *note = moved ? sheet.commentAt(*moved) : nullptr;
                if (!note || note->text != originalNotes.value(c.cell.key())) removed.append(c.id);
            }
            for (const auto &id : removed) static_cast<void>(deleteCommentThread(&state, id));
            mapCommentThreads(&state, [&](CellAddr at) { return mapSourceCell(sheet.source().steps, at); });
        }
        sheet.setThreadedComments(std::move(state));
    }
}
} // namespace QindaOffice::Calc::IO
