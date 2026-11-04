// SPDX-License-Identifier: GPL-3.0-or-later
// MS-XLSX 2.1.17, 2.6.203–205: a worksheet's ThreadedComments part and
// the workbook's personList. Untouched parts are written byte for byte;
// edits patch preserved element trees so mentions/extensions survive.
#include "xlsx_threads.h"
#include "xlsx_manifest.h"
#include "xlsx_text.h"
#include "xlsx_xml.h"
#include "ooxml_namespaces.h"
#include "ooxml_package.h"
#include "ooxml_xml.h"
#include <QSet>

namespace QindaOffice::Calc::IO {
namespace {
using namespace Ooxml;
const QString kNs = QStringLiteral("http://schemas.microsoft.com/office/spreadsheetml/2018/threadedcomments");
const QString kThreadRel = QStringLiteral("http://schemas.microsoft.com/office/2017/10/relationships/threadedComment");
const QString kPersonRel = QStringLiteral("http://schemas.microsoft.com/office/2017/10/relationships/person");
const QString kWorkbook = QStringLiteral("xl/workbook.xml");
const QString kTypes = QStringLiteral("[Content_Types].xml");
QString key(const QString &id) { return id.toUpper(); }
void attribute(XmlElement &element, const char16_t *name, const QString &value)
{
    if (value.isEmpty()) element.removeAttribute({}, QStringView(name));
    else element.setAttribute({}, QString::fromUtf16(name), value);
}
QByteArray threadXml(const CommentThreads &state)
{
    auto root = parseXml(state.sourceXml);
    if (root && root->is(kNs, u"ThreadedComments") && state.comments == state.originalComments) return state.sourceXml;
    if (!root || !root->is(kNs, u"ThreadedComments")) root = std::make_shared<XmlElement>(kNs, QStringLiteral("ThreadedComments"));
    root->removeChildren(kNs, u"threadedComment");
    for (const auto &c : state.comments) {
        auto node = parseXml(c.sourceXml);
        if (!node || !node->is(kNs, u"threadedComment")) node = std::make_shared<XmlElement>(kNs, QStringLiteral("threadedComment"));
        const auto *oldText = node->child(kNs, u"text");
        if (oldText == nullptr || decodeXString(oldText->text()) != c.text) {
            node->removeChildren(kNs, u"text");
            node->removeChildren(kNs, u"mentions"); // offsets cannot survive a text edit
            auto text = std::make_shared<XmlElement>(kNs, QStringLiteral("text"));
            text->appendText(encodeXString(c.text));
            node->insertElementBefore(text, {u"mentions", u"extLst"});
        }
        attribute(*node, u"ref", addrText(c.cell));
        attribute(*node, u"id", c.id);
        attribute(*node, u"parentId", c.parentId);
        attribute(*node, u"personId", c.personId);
        attribute(*node, u"dT", c.dateTime);
        attribute(*node, u"done", c.done ? QStringLiteral("1") : QString());
        root->insertElementBefore(node, {u"extLst"});
    }
    return serializeDocument(*root);
}
QByteArray peopleXml(const QList<CommentPerson> &people, const QByteArray &original)
{
    auto root = parseXml(original);
    bool same = root != nullptr && root->is(kNs, u"personList") && root->elements(kNs, u"person").size() == people.size();
    if (same) {
        const auto entries = root->elements(kNs, u"person");
        for (qsizetype i = 0; i < people.size(); ++i) {
            const auto &p = people.at(i);
            same = same && entries.at(i)->attr(u"id") == p.id && decodeXString(entries.at(i)->attr(u"displayName")) == p.displayName
                && decodeXString(entries.at(i)->attr(u"userId")) == p.userId && decodeXString(entries.at(i)->attr(u"providerId")) == p.providerId;
        }
    }
    if (same) return original;
    if (!root || !root->is(kNs, u"personList")) root = std::make_shared<XmlElement>(kNs, QStringLiteral("personList"));
    root->removeChildren(kNs, u"person");
    for (const auto &p : people) {
        auto node = parseXml(p.sourceXml);
        if (!node || !node->is(kNs, u"person")) node = std::make_shared<XmlElement>(kNs, QStringLiteral("person"));
        attribute(*node, u"id", p.id);
        node->setAttribute({}, QStringLiteral("displayName"), encodeXString(p.displayName));
        attribute(*node, u"userId", encodeXString(p.userId));
        attribute(*node, u"providerId", encodeXString(p.providerId));
        root->insertElementBefore(node, {u"extLst"});
    }
    return serializeDocument(*root);
}
QString ownedPart(const QHash<QString, QByteArray> &parts, const QString &owner, const QString &type)
{
    const auto root = parseXml(parts.value(relationshipsPartFor(owner)));
    if (!root) return {};
    for (const auto *entry : root->elements()) {
        if (entry->attr(u"Type") == type && entry->attr(u"TargetMode") != QLatin1String("External"))
            return Package::resolveTarget(owner, entry->attr(u"Target"));
    }
    return {};
}
// The owned relationship is implicit: no worksheet/workbook element refers to
// its rId. Remove only that relationship type, preserving every other owner.
QString removeOwnedRelationship(QHash<QString, QByteArray> *parts, const QString &owner, const QString &type)
{
    const QString relPart = relationshipsPartFor(owner);
    auto root = parseXml(parts->value(relPart));
    if (!root) return {};
    QString oldPart;
    root->children.removeIf([&](const XmlChild &child) {
        if (!child.element || child.element->attr(u"Type") != type) return false;
        oldPart = Package::resolveTarget(owner, child.element->attr(u"Target"));
        return true;
    });
    parts->insert(relPart, serializeDocument(*root));
    return oldPart;
}
}

bool applyThreadedComments(QHash<QString, QByteArray> *parts, const PatchManifest &manifest, QString *error)
{
    QList<CommentPerson> people;
    QHash<QString, qsizetype> personIds;
    QSet<QString> messageIds, usedParts, reservedParts;
    // Opaque read-only threads can coexist with native conversations. Their
    // author list must survive when a new native author is added elsewhere.
    QByteArray originalPeople = parts->value(ownedPart(*parts, kWorkbook, kPersonRel));
    const auto originalList = parseXml(originalPeople);
    if (originalList && originalList->is(kNs, u"personList")) {
        for (const auto *p : originalList->elements(kNs, u"person")) {
            personIds.insert(key(p->attr(u"id")), people.size());
            people.append({p->attr(u"id"), decodeXString(p->attr(u"displayName")), decodeXString(p->attr(u"userId")), decodeXString(p->attr(u"providerId")), serializeDocument(*p)});
        }
    }
    for (const auto &patch : manifest.sheets) {
        if (!patch.threads.sourcePart.isEmpty()) reservedParts.insert(patch.threads.sourcePart);
        if (patch.threads.managed) continue;
        const QString part = ownedPart(*parts, patch.sheetPart, kThreadRel);
        if (!part.isEmpty()) usedParts.insert(part);
    }
    bool any = false;
    for (qsizetype i = 0; i < manifest.sheets.size(); ++i) {
        const auto &patch = manifest.sheets.at(i);
        const auto &state = patch.threads;
        if (!state.managed || patch.chartSheet) continue;
        if (const QString why = validateCommentThreads(state); !why.isEmpty()) {
            if (error != nullptr) *error = QStringLiteral("Cannot save comment threads on %1: %2").arg(patch.name, why);
            return false;
        }
        removeOwnedRelationship(parts, patch.sheetPart, kThreadRel);
        if (state.comments.isEmpty()) continue;
        any = true;
        if (originalPeople.isEmpty()) originalPeople = state.peopleXml;
        for (const auto &c : state.comments) {
            if (messageIds.contains(key(c.id))) {
                if (error != nullptr) *error = QStringLiteral("Comment message IDs are duplicated between worksheets.");
                return false;
            }
            messageIds.insert(key(c.id));
        }
        for (const auto &p : state.people) {
            if (personIds.contains(key(p.id))) {
                const auto &known = people.at(personIds.value(key(p.id)));
                if (known.displayName != p.displayName || known.userId != p.userId || known.providerId != p.providerId) {
                    if (error != nullptr) *error = QStringLiteral("Comment author identities disagree between worksheets.");
                    return false;
                }
            } else {
                personIds.insert(key(p.id), people.size());
                people.append(p);
            }
        }
        QString part = state.sourcePart;
        if (part.isEmpty() || usedParts.contains(part)) {
            part = QStringLiteral("xl/threadedComments/threadedComment%1.xml").arg(i + 1);
            while (usedParts.contains(part) || reservedParts.contains(part) || parts->contains(part)) part += QStringLiteral("_copy.xml");
        }
        usedParts.insert(part);
        parts->insert(part, threadXml(state));
        appendContentTypeOverride(&(*parts)[kTypes], QLatin1Char('/') + part, QStringLiteral("application/vnd.ms-excel.threadedcomments+xml"));
        const QString id = appendRelationship(&(*parts)[relationshipsPartFor(patch.sheetPart)], kThreadRel, relativeTargetFor(patch.sheetPart, part));
        if (id.isEmpty()) { if (error != nullptr) *error = QStringLiteral("Cannot attach a comment thread to its worksheet."); return false; }
    }
    if (any) {
        QString part = removeOwnedRelationship(parts, kWorkbook, kPersonRel);
        if (part.isEmpty()) part = QStringLiteral("xl/persons/person.xml");
        parts->insert(part, peopleXml(people, originalPeople));
        appendContentTypeOverride(&(*parts)[kTypes], QLatin1Char('/') + part, QStringLiteral("application/vnd.ms-excel.person+xml"));
        const QString id = appendRelationship(&(*parts)[relationshipsPartFor(kWorkbook)], kPersonRel, relativeTargetFor(kWorkbook, part));
        if (id.isEmpty()) { if (error != nullptr) *error = QStringLiteral("Cannot attach comment authors to their workbook."); return false; }
    }
    return true;
}
} // namespace QindaOffice::Calc::IO
