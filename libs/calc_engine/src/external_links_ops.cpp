// SPDX-License-Identifier: GPL-3.0-or-later
// What a workbook does with its external links (external_links.h, M103,
// D-119): who uses a link, refreshing one from a source workbook, Change
// Source and Break Link.

#include "external_links.h"

#include "sheet_qualifier.h"
#include "workbook.h"

#include <QMap>
#include <QSet>

#include <algorithm>
#include <functional>

namespace QindaOffice::Calc {
namespace {

// ---- walking a formula ----

struct NodeEdit {
    std::function<NodePtr(const NodePtr &)> leaf; // Ref and Name nodes: a replacement, or null to keep
};

NodePtr mapNode(const NodePtr &node, const NodeEdit &edit)
{
    if (!node) {
        return node;
    }
    switch (node->kind) {
    case Node::Kind::Ref:
    case Node::Kind::Name: {
        const NodePtr replaced = edit.leaf(node);
        return replaced ? replaced : node;
    }
    case Node::Kind::Unary: {
        const NodePtr operand = mapNode(node->left, edit);
        return operand == node->left ? node : Node::makeUnary(node->op, operand);
    }
    case Node::Kind::Binary: {
        const NodePtr lhs = mapNode(node->left, edit);
        const NodePtr rhs = mapNode(node->right, edit);
        return lhs == node->left && rhs == node->right ? node : Node::makeBinary(node->op, lhs, rhs);
    }
    case Node::Kind::Call: {
        QVector<NodePtr> args;
        bool changed = false;
        for (const NodePtr &arg : node->args) {
            args.append(mapNode(arg, edit));
            changed = changed || args.last() != arg;
        }
        return changed ? Node::makeCall(node->text, std::move(args)) : node;
    }
    default:
        return node;
    }
}

void forEachLeaf(const NodePtr &node, const std::function<void(const Node &)> &visit)
{
    static_cast<void>(mapNode(node, {[&visit](const NodePtr &leaf) {
        visit(*leaf);
        return NodePtr();
    }}));
}

// The link number an external name's text names, or 0.
qint32 nameBookNumber(const QString &text)
{
    if (!text.startsWith(QLatin1Char('[')) && !text.startsWith(QLatin1Char('\''))) {
        return 0;
    }
    const std::optional<ExternalNameParts> parts = splitExternalName(text);
    bool numbered = false;
    const qint32 number = parts ? parts->qualifier.book.toInt(&numbered) : 0;
    return numbered ? number : 0;
}

constexpr int kMaxNameDepth = 8;

bool usesLink(const Workbook &book, const NodePtr &ast, qint32 linkNumber, qint32 sheet, int depth)
{
    bool found = false;
    forEachLeaf(ast, [&](const Node &leaf) {
        if (found) {
            return;
        }
        const auto matches = [linkNumber](qint32 number) { return number > 0 && (linkNumber == 0 || number == linkNumber); };
        if (leaf.kind == Node::Kind::Ref) {
            found = matches(leaf.ref.book);
            return;
        }
        if (const qint32 number = nameBookNumber(leaf.text); number > 0) {
            found = matches(number);
            return;
        }
        if (depth >= kMaxNameDepth) {
            return;
        }
        if (const NodePtr body = book.nameFormula(leaf.text, sheet)) {
            found = usesLink(book, body, linkNumber, sheet, depth + 1);
        } else if (const auto target = book.namedRange(leaf.text.toUpper())) {
            found = matches(target->book);
        }
    });
    return found;
}

// ---- what the formulas use of a link ----

struct LinkUse {
    QMap<QString, QList<CellRange>> ranges;           // upper-case sheet name → ranges
    struct Span {
        QString first;
        QString last;
        CellRange range;
    };
    QList<Span> spans;
    struct UsedName {
        QString name;
        QString scope; // the sheet it is scoped to, by name; empty: the workbook
    };
    QList<UsedName> names;
};

void noteRef(const RangeRef &ref, LinkUse *use)
{
    if (ref.isSpan()) {
        use->spans.append({unquotedSheetName(ref.sheet), unquotedSheetName(ref.sheetEnd), ref.range});
    } else {
        use->ranges[unquotedSheetName(ref.sheet).toUpper()].append(ref.range);
    }
}

LinkUse gatherUse(const Workbook &book, qint32 number)
{
    LinkUse use;
    const auto visit = [&](const Node &leaf) {
        if (leaf.kind == Node::Kind::Ref) {
            if (leaf.ref.book == number) {
                noteRef(leaf.ref, &use);
            }
        } else if (nameBookNumber(leaf.text) == number) {
            const std::optional<ExternalNameParts> parts = splitExternalName(leaf.text);
            use.names.append({parts->name, parts->qualifier.first});
        }
    };
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        for (const Cell &cell : book.sheetAt(s).cells()) {
            if (cell.ast) {
                forEachLeaf(cell.ast, visit);
            }
        }
    }
    for (const DefinedName &entry : book.definedNames()) {
        forEachLeaf(entry.ast, visit);
    }
    for (const RangeRef &target : book.namedRanges()) {
        if (target.book == number) {
            noteRef(target, &use);
        }
    }
    return use;
}

// The source's own definition of the name `name` (scoped to `sheet` when
// not empty): the "=…" text a cache stores.
std::optional<QString> sourceNameBody(const Workbook &source, const QString &name, qint32 scope)
{
    for (const DefinedName &entry : source.definedNames()) {
        if (entry.name.compare(name, Qt::CaseInsensitive) == 0 && entry.sheet == scope && !entry.formula.isEmpty()) {
            return QLatin1Char('=') + entry.formula;
        }
    }
    if (scope < 0) {
        if (const auto target = source.namedRange(name.toUpper())) {
            return QLatin1Char('=') + rangeRefText(*target);
        }
    }
    return std::nullopt;
}

qint32 sourceSheetIndex(const Workbook &source, const QString &name)
{
    for (qint32 i = 0; i < source.sheetCount(); ++i) {
        if (source.sheetName(i).compare(name, Qt::CaseInsensitive) == 0) {
            return i;
        }
    }
    return -1;
}

} // namespace

bool usesExternalLink(const Workbook &book, const NodePtr &ast, qint32 linkNumber, qint32 sheet)
{
    return usesLink(book, ast, linkNumber, sheet, 0);
}

void recalcExternalUsers(Workbook &book)
{
    if (book.externalLinks.isEmpty()) {
        return;
    }
    QSet<CellKey> users;
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        for (const auto &[key, cell] : book.sheetAt(s).cells().asKeyValueRange()) {
            if (cell.ast && usesLink(book, cell.ast, 0, s, 0)) {
                users.insert(CellKey(s, qint32(key & 0xffffffffu), qint32(key >> 32)));
            }
        }
    }
    if (!users.isEmpty()) {
        book.recalc(users);
    }
}

void refreshExternalLink(Workbook &book, qint32 index, const Workbook &source)
{
    if (index < 0 || index >= book.externalLinks.size() || book.externalLinks.at(index).kind != ExternalLink::Kind::Workbook) {
        return;
    }
    const qint32 number = index + 1;
    LinkUse use = gatherUse(book, number);
    ExternalLink link = book.externalLinks.at(index);
    link.sheetNames.clear();
    for (qint32 i = 0; i < source.sheetCount(); ++i) {
        link.sheetNames.append(source.sheetName(i));
    }
    // The names the formulas use, as the source defines them; the cells
    // they point at are cached too.
    link.names.clear();
    for (const LinkUse::UsedName &used : std::as_const(use.names)) {
        const qint32 scope = used.scope.isEmpty() ? -1 : sourceSheetIndex(source, used.scope);
        const std::optional<QString> body = sourceNameBody(source, used.name, scope);
        if (!body) {
            continue;
        }
        link.names.append({used.name, *body, scope});
        const ParseResult parsed = parseFormula(body->mid(1));
        if (parsed.root && parsed.root->kind == Node::Kind::Ref && !parsed.root->ref.sheet.isEmpty()) {
            noteRef(parsed.root->ref, &use);
        }
    }
    // A span reaches the source's sheets from its first to its last.
    for (const LinkUse::Span &span : std::as_const(use.spans)) {
        const qint32 a = sourceSheetIndex(source, span.first);
        const qint32 b = sourceSheetIndex(source, span.last);
        for (qint32 s = std::min(a, b); a >= 0 && b >= 0 && s <= std::max(a, b); ++s) {
            use.ranges[source.sheetName(s).toUpper()].append(span.range);
        }
    }
    link.caches.clear();
    bool missing = false;
    QMap<qint32, ExternalSheetCache> byId;
    for (auto it = use.ranges.constBegin(); it != use.ranges.constEnd(); ++it) {
        const qint32 sheet = sourceSheetIndex(source, it.key());
        if (sheet < 0) {
            missing = true;
            continue;
        }
        ExternalSheetCache &cache = byId[sheet];
        cache.sheetId = sheet;
        for (const CellRange &range : it.value()) {
            for (const auto &[addr, value] : source.nonBlankCellsIn(sheet, range)) {
                cache.cells.insert(addr.key(), value);
            }
        }
    }
    for (const ExternalSheetCache &cache : std::as_const(byId)) {
        link.caches.append(cache);
    }
    link.status = missing ? ExternalLink::Status::SheetNotFound : ExternalLink::Status::Ok;
    link.modified = true;
    book.externalLinks[index] = link;
    recalcExternalUsers(book);
}

void markExternalLinkMissing(Workbook &book, qint32 index)
{
    if (index >= 0 && index < book.externalLinks.size()) {
        book.externalLinks[index].status = ExternalLink::Status::SourceNotFound;
    }
}

void setExternalLinkTarget(Workbook &book, qint32 index, const QString &target)
{
    if (index >= 0 && index < book.externalLinks.size() && book.externalLinks.at(index).kind == ExternalLink::Kind::Workbook) {
        ExternalLink &link = book.externalLinks[index];
        link.target = target;
        link.modified = true;
        link.status = ExternalLink::Status::NotUpdated;
    }
}

bool breakExternalLink(Workbook &book, qint32 index)
{
    if (index < 0 || index >= book.externalLinks.size() || book.externalLinks.at(index).kind != ExternalLink::Kind::Workbook) {
        return false;
    }
    const qint32 number = index + 1;
    // 1. Every formula that uses the link becomes what it shows. The values
    // are read before anything is written: an array formula's other cells
    // and a spill vanish with their anchor's formula.
    struct Conversion {
        qint32 sheet = 0;
        CellAddr addr;
        Value value;
        QList<QPair<CellAddr, Value>> others;
    };
    QList<Conversion> conversions;
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        for (const auto &[key, cell] : book.sheetAt(s).cells().asKeyValueRange()) {
            if (!cell.ast || !usesLink(book, cell.ast, number, s, 0)) {
                continue;
            }
            Conversion conversion{s, CellAddr{qint32(key & 0xffffffffu), qint32(key >> 32)}, cell.value, {}};
            std::optional<CellRange> extent = book.arrayBlockAt(s, conversion.addr);
            if (!extent || !(extent->topLeft == conversion.addr)) {
                const auto spill = book.spillAt(s, conversion.addr);
                extent = spill && !spill->blocked ? std::optional<CellRange>(spill->extent) : std::nullopt;
            }
            for (qint32 r = extent ? extent->topLeft.row : 0; extent && r <= extent->bottomRight.row; ++r) {
                for (qint32 c = extent->topLeft.col; c <= extent->bottomRight.col; ++c) {
                    if (!(CellAddr{r, c} == conversion.addr)) {
                        conversion.others.append({{r, c}, book.cellValue(s, r, c)});
                    }
                }
            }
            conversions.append(conversion);
        }
    }
    book.beginBatch();
    for (const Conversion &conversion : std::as_const(conversions)) {
        book.setCellValue(conversion.sheet, conversion.addr, conversion.value);
        for (const auto &[addr, value] : conversion.others) {
            book.setCellValue(conversion.sheet, addr, value);
        }
    }
    book.endBatch();
    // 2. Names that point into the link become #REF!; the later links
    // move up one place in every formula that names them.
    const NodeEdit renumber{[number](const NodePtr &leaf) -> NodePtr {
        if (leaf->kind == Node::Kind::Ref) {
            if (leaf->ref.book == number) {
                return Node::makeError(Err::Ref);
            }
            if (leaf->ref.book > number) {
                RangeRef ref = leaf->ref;
                --ref.book;
                return Node::makeRef(ref);
            }
            return nullptr;
        }
        const qint32 named = nameBookNumber(leaf->text);
        if (named == number) {
            return Node::makeError(Err::Ref);
        }
        if (named > number) {
            std::optional<ExternalNameParts> parts = splitExternalName(leaf->text);
            parts->qualifier.book = QString::number(named - 1);
            return Node::makeName(externalNameText(parts->qualifier, parts->name));
        }
        return nullptr;
    }};
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        Sheet &sheet = book.sheetAt(s);
        QHash<quint64, Cell> cells = sheet.cells();
        bool touched = false;
        for (auto it = cells.begin(); it != cells.end(); ++it) {
            const NodePtr adjusted = mapNode(it.value().ast, renumber);
            if (adjusted != it.value().ast) {
                it.value().ast = adjusted;
                it.value().formula = nodeText(adjusted);
                touched = true;
            }
        }
        if (touched) {
            sheet.replaceContents(std::move(cells), sheet.styleIds(), sheet.columnWidths(), sheet.rowHeights(),
                                  sheet.merges());
        }
    }
    QList<DefinedName> defined = book.definedNames();
    for (DefinedName &entry : defined) {
        const NodePtr adjusted = mapNode(entry.ast, renumber);
        if (adjusted != entry.ast) {
            entry.ast = adjusted;
            entry.formula = nameBodyText(adjusted);
        }
    }
    const QHash<QString, RangeRef> names = book.namedRanges();
    for (const auto &[name, target] : names.asKeyValueRange()) {
        if (target.book == number) {
            book.removeName(name);
            defined.append({name, -1, QStringLiteral("#REF!"), Node::makeError(Err::Ref), false, QString()});
        } else if (target.book > number) {
            RangeRef moved = target;
            --moved.book;
            book.defineName(name, moved);
        }
    }
    book.setDefinedNames(defined);
    book.externalLinks.removeAt(index);
    book.reindexAll();
    return true;
}

} // namespace QindaOffice::Calc
