// SPDX-License-Identifier: GPL-3.0-or-later
// External links: reading the cache, typed spellings and the formula bar's
// (external_links.h, M103, D-119). Refreshing and breaking are in
// external_links_ops.cpp.

#include "external_links.h"

#include "lexer.h"
#include "sheet_qualifier.h"
#include "workbook.h"

#include <QDir>
#include <QUrl>

#include <algorithm>

namespace QindaOffice::Calc {

const ExternalSheetCache *ExternalLink::cacheFor(qint32 sheetId) const
{
    for (const ExternalSheetCache &cache : caches) {
        if (cache.sheetId == sheetId) {
            return &cache;
        }
    }
    return nullptr;
}

// ---- a link for people ----

QString externalLinkPath(const ExternalLink &link)
{
    QString text = link.target;
    if (text.startsWith(QLatin1String("file:"), Qt::CaseInsensitive)) {
        text = text.mid(5);
        if (text.startsWith(QLatin1String("///"))) {
            text = text.mid(2); // file:///home/me/B.xlsx is /home/me/B.xlsx
            if (text.size() >= 3 && text.at(1).isLetter() && (text.at(2) == QLatin1Char(':') || text.at(2) == QLatin1Char('|'))) {
                text = text.mid(1); // file:///C:\Data\B.xlsx is C:\Data\B.xlsx
            }
        }
    }
    return QUrl::fromPercentEncoding(text.toUtf8());
}

QString externalLinkDirectory(const ExternalLink &link)
{
    const QString path = externalLinkPath(link);
    const qsizetype slash = std::max(path.lastIndexOf(QLatin1Char('/')), path.lastIndexOf(QLatin1Char('\\')));
    return path.left(slash + 1);
}

QString externalLinkFileName(const ExternalLink &link)
{
    const QString path = externalLinkPath(link);
    const qsizetype slash = std::max(path.lastIndexOf(QLatin1Char('/')), path.lastIndexOf(QLatin1Char('\\')));
    return path.mid(slash + 1);
}

QString externalTargetForPath(const QString &path)
{
    const QString trimmed = path.trimmed();
    const QString encoded = QString::fromLatin1(QUrl::toPercentEncoding(trimmed, "/:\\"));
    const bool drive = trimmed.size() >= 2 && trimmed.at(0).isLetter() && trimmed.at(1) == QLatin1Char(':');
    if (trimmed.startsWith(QLatin1Char('/'))) {
        return QStringLiteral("file://") + encoded;
    }
    return drive ? QStringLiteral("file:///") + encoded : encoded;
}

// ---- the cache, as the evaluator reads it ----

namespace {

// A sheet's place in a link's list, case-insensitively; -1 when it has none.
qint32 externalSheetPlace(const ExternalLink &link, const QString &sheet)
{
    for (qint32 i = 0; i < link.sheetNames.size(); ++i) {
        if (link.sheetNames.at(i).compare(sheet, Qt::CaseInsensitive) == 0) {
            return i;
        }
    }
    return -1;
}

} // namespace

qint32 Workbook::externalSheetId(qint32 book, const QString &sheet) const
{
    if (book < 1 || book > externalLinks.size()) {
        return -1;
    }
    const ExternalLink &link = externalLinks.at(book - 1);
    const qint32 place = externalSheetPlace(link, sheet);
    // A sheet with no cache cannot be read: a reference to it is #REF!,
    // which is what Excel shows for a link it has no values for.
    return place >= 0 && link.cacheFor(place) != nullptr ? externalSheetNumber(book, place) : -1;
}

QString Workbook::externalSheetName(qint32 sheet) const
{
    const qint32 offset = sheet - kExternalSheetBase;
    const qint32 book = offset / kExternalSheetsPerBook + 1;
    const qint32 place = offset % kExternalSheetsPerBook;
    if (offset < 0 || book > externalLinks.size()) {
        return {};
    }
    const ExternalLink &link = externalLinks.at(book - 1);
    return place < link.sheetNames.size() && link.cacheFor(place) != nullptr ? link.sheetNames.at(place) : QString();
}

namespace {

struct DecodedSheet {
    const ExternalLink *link = nullptr;
    qint32 sheetId = 0;
};

DecodedSheet decode(const QList<ExternalLink> &links, qint32 number)
{
    const qint32 offset = number - kExternalSheetBase;
    const qint32 book = offset / kExternalSheetsPerBook + 1;
    const qint32 sheetId = offset % kExternalSheetsPerBook;
    if (offset < 0 || book > links.size() || sheetId >= links.at(book - 1).sheetNames.size()) {
        return {};
    }
    return {&links.at(book - 1), sheetId};
}

} // namespace

Value Workbook::externalCellValue(qint32 sheet, qint32 row, qint32 col) const
{
    const DecodedSheet where = decode(externalLinks, sheet);
    const ExternalSheetCache *cache = where.link != nullptr ? where.link->cacheFor(where.sheetId) : nullptr;
    if (cache == nullptr || row < 0 || col < 0) {
        return Err::Ref; // no cache for the sheet: Excel's answer too
    }
    const auto found = cache->cells.constFind(CellAddr{row, col}.key());
    if (found != cache->cells.constEnd()) {
        return found.value();
    }
    return cache->refreshError ? Value(Err::Ref) : Value();
}

QVector<QPair<CellAddr, Value>> Workbook::externalCellsIn(qint32 sheet, const CellRange &range) const
{
    QVector<QPair<CellAddr, Value>> out;
    const DecodedSheet where = decode(externalLinks, sheet);
    const ExternalSheetCache *cache = where.link != nullptr ? where.link->cacheFor(where.sheetId) : nullptr;
    if (cache == nullptr || !range.isValid()) {
        return out;
    }
    for (auto it = cache->cells.constBegin(); it != cache->cells.constEnd(); ++it) {
        const CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
        if (range.contains(addr) && !isBlank(it.value())) {
            out.append({addr, it.value()});
        }
    }
    return out;
}

std::optional<RangeRef> Workbook::externalNamedRange(qint32 book, const QString &name, const QString &sheet) const
{
    if (book < 1 || book > externalLinks.size()) {
        return std::nullopt;
    }
    const ExternalLink &link = externalLinks.at(book - 1);
    qint32 scope = -1;
    if (!sheet.isEmpty()) {
        scope = externalSheetPlace(link, sheet);
        if (scope < 0) {
            return std::nullopt;
        }
    }
    for (const ExternalName &entry : link.names) {
        if (entry.name.compare(name, Qt::CaseInsensitive) != 0 || (entry.sheetId >= 0 ? entry.sheetId : -1) != scope) {
            continue;
        }
        const ParseResult parsed = parseFormula(entry.refersTo.startsWith(QLatin1Char('=')) ? entry.refersTo.mid(1) : entry.refersTo);
        if (!parsed.error.isEmpty() || !parsed.root || parsed.root->kind != Node::Kind::Ref || parsed.root->ref.sheet.isEmpty()
            || parsed.root->ref.isExternal()) {
            return std::nullopt; // a constant or a formula: not a reference
        }
        RangeRef ref = parsed.root->ref;
        ref.sheet = unquotedSheetName(ref.sheet);
        ref.book = book; // the name's sheet is a sheet of that workbook
        return ref;
    }
    return std::nullopt;
}

// ---- typed references ----

namespace {

[[nodiscard]] QString cleaned(QString path)
{
    return QDir::cleanPath(path.replace(QLatin1Char('\\'), QLatin1Char('/')));
}

// The link a typed file names — "Book2.xlsx" matches the link to any
// directory's Book2.xlsx (Excel finds an open workbook by name alone), a
// typed directory must agree — or a new one.
qint32 linkNumberFor(Workbook &book, const QString &typed)
{
    const qsizetype slash = std::max(typed.lastIndexOf(QLatin1Char('/')), typed.lastIndexOf(QLatin1Char('\\')));
    const QString file = typed.mid(slash + 1);
    const QString directory = slash >= 0 ? cleaned(typed.left(slash)) : QString();
    for (qint32 i = 0; i < book.externalLinks.size(); ++i) {
        const ExternalLink &link = book.externalLinks.at(i);
        if (link.kind != ExternalLink::Kind::Workbook || externalLinkFileName(link).compare(file, Qt::CaseInsensitive) != 0) {
            continue;
        }
        const QString linkDirectory = cleaned(externalLinkDirectory(link));
        if (directory.isEmpty() || linkDirectory.compare(directory, Qt::CaseInsensitive) == 0) {
            return i + 1;
        }
    }
    ExternalLink link;
    link.target = externalTargetForPath(typed);
    link.modified = true;
    book.externalLinks.append(link);
    return qint32(book.externalLinks.size());
}

// A sheet's place: in this workbook, or in a link's list; -1 unknown.
qint32 sheetPlace(const Workbook &book, qint32 link, const QString &name)
{
    if (link > 0) {
        return link <= book.externalLinks.size() ? externalSheetPlace(book.externalLinks.at(link - 1), name) : -1;
    }
    for (qint32 i = 0; i < book.sheetCount(); ++i) {
        if (book.sheetName(i).compare(name, Qt::CaseInsensitive) == 0) {
            return i;
        }
    }
    return -1;
}

bool resolveRef(Workbook &book, RangeRef *ref)
{
    bool changed = false;
    if (!ref->bookFile.isEmpty()) {
        ref->book = linkNumberFor(book, ref->bookFile);
        ref->bookFile.clear();
        changed = true;
    }
    if (ref->isSpan()) {
        // Excel writes a span first sheet first, and one on a single sheet
        // as that sheet's ordinary reference.
        const QString first = unquotedSheetName(ref->sheet);
        const QString last = unquotedSheetName(ref->sheetEnd);
        const qint32 a = sheetPlace(book, ref->book, first);
        const qint32 b = sheetPlace(book, ref->book, last);
        if (first.compare(last, Qt::CaseInsensitive) == 0 || (a >= 0 && a == b)) {
            ref->sheetEnd.clear();
            changed = true;
        } else if (a >= 0 && b >= 0 && a > b) {
            std::swap(ref->sheet, ref->sheetEnd);
            changed = true;
        }
    }
    return changed;
}

NodePtr resolveNode(Workbook &book, const NodePtr &node)
{
    if (!node) {
        return node;
    }
    switch (node->kind) {
    case Node::Kind::Ref: {
        RangeRef ref = node->ref;
        return resolveRef(book, &ref) ? Node::makeRef(ref) : node;
    }
    case Node::Kind::Name: {
        if (!node->text.startsWith(QLatin1Char('[')) && !node->text.startsWith(QLatin1Char('\''))) {
            return node;
        }
        std::optional<ExternalNameParts> parts = splitExternalName(node->text);
        if (!parts) {
            return node;
        }
        bool numbered = false;
        static_cast<void>(parts->qualifier.book.toInt(&numbered));
        if (numbered) {
            return node; // already a link's number
        }
        RangeRef holder;
        holder.bookFile = parts->qualifier.path + parts->qualifier.book;
        resolveRef(book, &holder);
        parts->qualifier.path.clear();
        parts->qualifier.book = QString::number(holder.book);
        return Node::makeName(externalNameText(parts->qualifier, parts->name));
    }
    case Node::Kind::Unary: {
        const NodePtr operand = resolveNode(book, node->left);
        return operand == node->left ? node : Node::makeUnary(node->op, operand);
    }
    case Node::Kind::Binary: {
        const NodePtr lhs = resolveNode(book, node->left);
        const NodePtr rhs = resolveNode(book, node->right);
        return lhs == node->left && rhs == node->right ? node : Node::makeBinary(node->op, lhs, rhs);
    }
    case Node::Kind::Call: {
        QVector<NodePtr> args;
        bool changed = false;
        for (const NodePtr &arg : node->args) {
            args.append(resolveNode(book, arg));
            changed = changed || args.last() != arg;
        }
        return changed ? Node::makeCall(node->text, std::move(args)) : node;
    }
    default:
        return node;
    }
}

} // namespace

NodePtr resolveExternalBooks(Workbook &book, const NodePtr &ast)
{
    return resolveNode(book, ast);
}

// ---- the formula bar ----

QString externalFormulaForDisplay(const Workbook &book, const QString &formula)
{
    if (book.externalLinks.isEmpty() || !formula.contains(QLatin1Char('['))) {
        return formula;
    }
    const QVector<Token> tokens = lexFormula(formula);
    QString out;
    qsizetype copied = 0;
    for (const Token &token : tokens) {
        if (token.type != Token::Type::SheetName && token.type != Token::Type::QuotedSheetName) {
            continue;
        }
        std::optional<SheetQualifier> q = splitSheetQualifier(token.text);
        bool numbered = false;
        const qint32 number = q && q->external() ? q->book.toInt(&numbered) : 0;
        if (!numbered || number < 1 || number > book.externalLinks.size()) {
            continue;
        }
        // The token runs to its '!': a quoted one past the closing quote.
        qsizetype end = token.pos + token.text.size() + 1;
        if (token.type == Token::Type::QuotedSheetName) {
            qsizetype i = token.pos + 1;
            while (i < formula.size()) {
                if (formula.at(i) == QLatin1Char('\'')) {
                    if (i + 1 < formula.size() && formula.at(i + 1) == QLatin1Char('\'')) {
                        i += 2;
                        continue;
                    }
                    ++i;
                    break;
                }
                ++i;
            }
            end = i + 1;
        }
        const ExternalLink &link = book.externalLinks.at(number - 1);
        q->path = externalLinkDirectory(link);
        q->book = externalLinkFileName(link);
        if (q->book.isEmpty()) {
            continue;
        }
        out += QStringView(formula).mid(copied, token.pos - copied);
        out += sheetQualifierText(*q) + QLatin1Char('!');
        copied = end;
    }
    out += QStringView(formula).mid(copied);
    return out;
}

} // namespace QindaOffice::Calc
