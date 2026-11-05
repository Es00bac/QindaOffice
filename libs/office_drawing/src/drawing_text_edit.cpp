// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_text_edit.h"
#include "drawing_write.h"
#include "ooxml_namespaces.h"
#include <algorithm>

namespace QindaOffice::Drawing::Edit {
namespace {
const QString a = QString::fromUtf16(Ooxml::Ns::A);
QString textOf(const Ooxml::XmlElement &run)
{
    if (run.is(a, u"br")) return QString(QChar(QChar::LineSeparator));
    const auto *text = run.child(a, u"t"); return text ? text->text() : QString();
}
bool isRun(const Ooxml::XmlElement &e) { return e.ns == a && (e.name == u"r" || e.name == u"fld" || e.name == u"br"); }
Ooxml::XmlElementPtr runWithText(const Ooxml::XmlElement *source, const QString &text, bool fieldToText = false)
{
    const bool lineBreak = text == QString(QChar(QChar::LineSeparator));
    auto out = source ? source->clone() : std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("r"));
    if (lineBreak) {
        out->name = QStringLiteral("br"); out->attributes.clear();
        for (qsizetype i = out->children.size() - 1; i >= 0; --i)
            if (!out->children.at(i).element || !out->children.at(i).element->is(a, u"rPr")) out->children.removeAt(i);
        return out;
    }
    if (out->name == u"br" || (out->name == u"fld" && fieldToText)) {
        out->name = QStringLiteral("r"); out->attributes.clear(); out->removeChildren(a, u"pPr");
    }
    out->removeChildren(a, u"t"); out->appendElement(a, QStringLiteral("t")).appendText(text);
    return out;
}
void compactRuns(Ooxml::XmlElement &paragraph)
{
    QList<Ooxml::XmlChild> children;
    QString previous;
    for (const auto &child : paragraph.children) {
        if (!child.element || !child.element->is(a, u"r")) { children.append(child); previous.clear(); continue; }
        auto properties = child.element->clone(); properties->removeChildren(a, u"t");
        const QString signature = Ooxml::serializeFragment(*properties);
        if (signature == previous && !children.isEmpty()) {
            auto &last = *children.last().element;
            const QString text = textOf(last) + textOf(*child.element);
            last.removeChildren(a, u"t"); last.appendElement(a, QStringLiteral("t")).appendText(text);
        } else { children.append(child); previous = signature; }
    }
    paragraph.children = children;
}
void fontProperties(Ooxml::XmlElement &props, const QVariantMap &changes)
{
    for (const auto &[key, attr] : {std::pair{u"bold", u"b"}, {u"italic", u"i"}})
        if (changes.contains(QString::fromUtf16(key))) props.setAttribute({}, QString::fromUtf16(attr), changes.value(QString::fromUtf16(key)).toBool() ? QStringLiteral("1") : QStringLiteral("0"));
    if (changes.contains(QStringLiteral("strikeout"))) props.setAttribute({}, QStringLiteral("strike"), changes.value(QStringLiteral("strikeout")).toBool() ? QStringLiteral("sngStrike") : QStringLiteral("noStrike"));
    if (changes.contains(QStringLiteral("fontSize"))) props.setAttribute({}, QStringLiteral("sz"), QString::number(qRound64(changes.value(QStringLiteral("fontSize")).toDouble() * 100)));
    if (changes.contains(QStringLiteral("underline"))) props.setAttribute({}, QStringLiteral("u"), changes.value(QStringLiteral("underline")).toString().isEmpty() ? QStringLiteral("none") : changes.value(QStringLiteral("underline")).toString());
    if (changes.contains(QStringLiteral("fontColor")) || changes.contains(QStringLiteral("fontSchemeColor"))) {
        for (const auto name : {u"noFill", u"solidFill", u"gradFill", u"blipFill", u"pattFill", u"grpFill"}) props.removeChildren(a, name);
        auto fill = std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("solidFill"));
        if (changes.contains(QStringLiteral("fontSchemeColor"))) fill->appendElement(a, QStringLiteral("schemeClr")).setAttribute({}, QStringLiteral("val"), changes.value(QStringLiteral("fontSchemeColor")).toString());
        else fill->appendElement(IO::colorElement(changes.value(QStringLiteral("fontColor")).value<QColor>()));
        props.insertElementBefore(fill, {u"effectLst", u"effectDag", u"highlight", u"uLnTx", u"uLn", u"uFillTx", u"uFill", u"latin", u"ea", u"cs", u"sym", u"hlinkClick", u"hlinkMouseOver", u"rtl", u"extLst"});
    }
    if (changes.contains(QStringLiteral("fontFamily"))) {
        auto *latin = props.child(a, u"latin");
        if (!latin) latin = &props.insertElementBefore(std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("latin")), {u"ea", u"cs", u"sym", u"hlinkClick", u"hlinkMouseOver", u"rtl", u"extLst"});
        latin->setAttribute({}, QStringLiteral("typeface"), changes.value(QStringLiteral("fontFamily")).toString());
    }
}
}

QString plainText(const Ooxml::XmlElement &body)
{
    QStringList paragraphs;
    for (const auto *paragraph : body.elements(a, u"p")) {
        QString text;
        for (const auto *run : paragraph->elements()) if (isRun(*run)) text += textOf(*run);
        paragraphs.append(text);
    }
    return paragraphs.join(u'\n');
}

void replaceText(Ooxml::XmlElement &body, const QString &input)
{
    QString text = input; text.replace(QStringLiteral("\r\n"), QStringLiteral("\n")); text.replace(u'\r', u'\n'); text.replace(QChar(QChar::ParagraphSeparator), u'\n');
    const QString old = plainText(body); if (old == text) return;
    const auto original = body.clone(); // spans remain valid throughout replacement
    struct Span { int start, end; const Ooxml::XmlElement *paragraph, *run; };
    QList<Span> spans;
    int position = 0;
    for (const auto *paragraph : original->elements(a, u"p")) {
        bool any = false;
        for (const auto *run : paragraph->elements()) if (isRun(*run)) {
            const int length = int(textOf(*run).size());
            spans.append({position, position + length, paragraph, run}); position += length; any = true;
        }
        if (!any) spans.append({position, position, paragraph, nullptr});
        ++position;
    }
    if (spans.isEmpty()) {
        const auto &paragraph = original->appendElement(a, QStringLiteral("p"));
        spans.append({0, 0, &paragraph, nullptr});
    }
    int prefix = 0, suffix = 0;
    while (prefix < old.size() && prefix < text.size() && old.at(prefix) == text.at(prefix)) ++prefix;
    while (suffix < old.size() - prefix && suffix < text.size() - prefix
           && old.at(old.size() - suffix - 1) == text.at(text.size() - suffix - 1)) ++suffix;
    const auto sourceAt = [&](int offset) -> const Span & {
        const int at = offset < prefix ? offset : offset >= text.size() - suffix
            ? int(old.size() - text.size()) + offset : qMax(0, prefix - 1);
        const auto found = std::upper_bound(spans.cbegin(), spans.cend(), at,
            [](int value, const Span &span) { return value < span.start; });
        return found == spans.cbegin() ? spans.first() : *(found - 1);
    };
    body.removeChildren(a, u"p");
    int offset = 0;
    for (const auto &line : text.split(u'\n')) {
        auto paragraph = sourceAt(offset).paragraph->clone();
        for (const auto name : {u"r", u"fld", u"br"}) paragraph->removeChildren(a, name);
        const Ooxml::XmlElement *active = nullptr; QString chunk; bool plain = false;
        const auto flush = [&] {
            if (!chunk.isEmpty()) paragraph->insertElementBefore(runWithText(active, chunk, plain), {u"endParaRPr"});
            chunk.clear();
        };
        if (line.isEmpty()) paragraph->insertElementBefore(runWithText(sourceAt(offset).run, {}, true), {u"endParaRPr"});
        for (const QChar ch : line) {
            const auto &span = sourceAt(offset);
            const bool inserted = offset >= prefix && offset < text.size() - suffix;
            const bool touchedField = span.run && span.run->name == u"fld"
                && ((prefix > span.start && prefix < span.end) || (prefix < span.end && old.size() - suffix > span.start));
            const bool ordinary = inserted || touchedField;
            if (span.run != active || ordinary != plain || ch == QChar(QChar::LineSeparator)) {
                flush(); active = span.run; plain = ordinary;
            }
            chunk += ch;
            if (ch == QChar(QChar::LineSeparator)) flush();
            ++offset;
        }
        flush(); compactRuns(*paragraph); body.appendElement(paragraph); ++offset;
    }
}

void formatText(Ooxml::XmlElement &body, const QVariantMap &changes, int start, int end)
{
    const bool all = end < 0; if (all) end = int(plainText(body).size());
    int position = 0;
    for (auto &entry : body.children) {
        if (!entry.element || !entry.element->is(a, u"p")) continue;
        auto &paragraph = *entry.element;
        const int paragraphStart = position;
        QList<Ooxml::XmlChild> content;
        for (const auto &child : paragraph.children) {
            if (!child.element || !isRun(*child.element)) { content.append(child); continue; }
            const auto &run = *child.element; const QString text = textOf(run);
            const int length = int(text.size()); const int from = qMax(0, start - position), to = qMin(length, end - position);
            const bool empty = length == 0 && (all || (start == position && end == position));
            if (!empty && from >= to) content.append(child);
            else {
                const bool splitField = run.name == u"fld" && (from > 0 || to < length);
                if (from > 0) content.append({runWithText(&run, text.left(from), splitField), {}});
                auto middle = runWithText(&run, text.mid(from, qMax(0, to - from)), splitField);
                auto *properties = middle->child(a, u"rPr");
                if (!properties) properties = &middle->insertElementBefore(std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("rPr")), {u"pPr", u"t"});
                fontProperties(*properties, changes); content.append({middle, {}});
                if (to < length) content.append({runWithText(&run, text.mid(to), splitField), {}});
            }
            position += length;
        }
        paragraph.children = content;
        if (changes.contains(QStringLiteral("alignment")) && (all || (start <= position && end >= paragraphStart))) {
            auto *props = paragraph.child(a, u"pPr");
            if (!props) props = &paragraph.insertElementBefore(std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("pPr")), {u"r", u"fld", u"br", u"endParaRPr"});
            const int alignment = changes.value(QStringLiteral("alignment")).toInt();
            props->setAttribute({}, QStringLiteral("algn"), alignment == int(Qt::AlignHCenter) ? QStringLiteral("ctr")
                : alignment == int(Qt::AlignRight) ? QStringLiteral("r") : alignment == int(Qt::AlignJustify) ? QStringLiteral("just") : QStringLiteral("l"));
        }
        if (all) if (auto *endProps = paragraph.child(a, u"endParaRPr")) fontProperties(*endProps, changes);
        compactRuns(paragraph);
        ++position;
    }
}
} // namespace QindaOffice::Drawing::Edit
