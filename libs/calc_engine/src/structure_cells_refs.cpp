// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_objects.h"
// The references a block edit rewrites (structure_cells_internal.h): formulas
// on every sheet, defined names and list sources, the formulas and rectangles
// of conditional formats and validations, chart ranges and picture anchors.

#include "structure_cells_internal.h"

#include "chart_spec.h"
#include "chart_data.h"
#include "image_spec.h"
#include "image_geometry.h"
#include "sheet.h"
#include "structure_internal.h"
#include "workbook.h"

#include <algorithm>

namespace QindaOffice::Calc::CellRemap {

namespace {

using StructureMath::refTargetsEditedSheet;

// A formula tree with every reference into the edited sheet rewritten; the SAME
// pointer back when nothing in it moved (so callers can tell).
NodePtr mapNode(const NodePtr &node, const Map &map, bool ownerIsEdited, const QString &editedName)
{
    if (!node) {
        return node;
    }
    switch (node->kind) {
    case Node::Kind::Ref: {
        if (!refTargetsEditedSheet(node->ref, ownerIsEdited, editedName)) {
            return node;
        }
        const std::optional<RangeRef> mapped = map.reference(node->ref);
        if (!mapped.has_value()) {
            return Node::makeError(Err::Ref);
        }
        return *mapped == node->ref ? node : Node::makeRef(*mapped);
    }
    case Node::Kind::Unary: {
        const NodePtr operand = mapNode(node->left, map, ownerIsEdited, editedName);
        return operand == node->left ? node : Node::makeUnary(node->op, operand);
    }
    case Node::Kind::Binary: {
        const NodePtr left = mapNode(node->left, map, ownerIsEdited, editedName);
        const NodePtr right = mapNode(node->right, map, ownerIsEdited, editedName);
        return left == node->left && right == node->right ? node : Node::makeBinary(node->op, left, right);
    }
    case Node::Kind::Call: {
        QVector<NodePtr> args;
        bool changed = false;
        for (const NodePtr &arg : node->args) {
            args.append(mapNode(arg, map, ownerIsEdited, editedName));
            changed = changed || args.last() != arg;
        }
        return changed ? Node::makeCall(node->text, std::move(args)) : node;
    }
    default:
        return node; // literals, names, structured references: nothing to move
    }
}

// A rule's formula (engine spelling, no '='), written for `from` and placed at
// `placedAt` first, then mapped: what it says once the cells have moved.
QString placedAndMapped(const QString &formula, const CellAddr &from, const CellAddr &placedAt, const Map &map, bool owner,
                        const QString &editedName, bool *changed)
{
    if (formula.isEmpty()) {
        return formula;
    }
    const ParseResult parsed = parseFormula(formula);
    if (!parsed.error.isEmpty() || !parsed.root) {
        return formula;
    }
    NodePtr node = parsed.root;
    if (placedAt != from) {
        node = shiftNode(node, placedAt.row - from.row, placedAt.col - from.col);
    }
    node = mapNode(node, map, owner, editedName);
    const QString text = nodeText(node);
    if (text != nodeText(parsed.root)) {
        *changed = true;
        return text;
    }
    return formula;
}

bool isPlainNumber(const QString &text)
{
    bool number = false;
    static_cast<void>(text.trimmed().toDouble(&number));
    return number;
}

CellAddr offsetOf(const std::pair<CellRange, CellRange> &piece)
{
    return {piece.second.topLeft.row - piece.first.topLeft.row, piece.second.topLeft.col - piece.first.topLeft.col};
}

// The pieces of every range of a rule, and whether they all moved alike.
struct Pieces {
    QList<std::pair<CellRange, CellRange>> all;
    bool uniform = true;
    bool untouched = true; // the same ranges, in place
};

Pieces piecesOf(const QList<CellRange> &ranges, const Map &map)
{
    Pieces out;
    for (const CellRange &range : ranges) {
        out.all += map.pieces(range);
    }
    for (const auto &piece : std::as_const(out.all)) {
        out.uniform = out.uniform && offsetOf(piece) == offsetOf(out.all.first());
        out.untouched = out.untouched && piece.first == piece.second;
    }
    out.untouched = out.untouched && out.all.size() == ranges.size();
    return out;
}

} // namespace

void rewriteFormulas(Workbook &book, const Map &map)
{
    const QString editedName = book.sheetName(map.sheet);
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        Sheet &sheet = book.sheetAt(s);
        QHash<quint64, Cell> cells = sheet.cells();
        bool touched = false;
        for (auto it = cells.begin(); it != cells.end(); ++it) {
            if (!it.value().ast) {
                continue;
            }
            const NodePtr adjusted = mapNode(it.value().ast, map, s == map.sheet, editedName);
            if (adjusted == it.value().ast) {
                continue;
            }
            it.value().ast = adjusted;
            it.value().formula = nodeText(adjusted);
            touched = true;
        }
        if (touched) {
            sheet.replaceContents(std::move(cells), sheet.styleIds(), sheet.columnWidths(), sheet.rowHeights(), sheet.merges());
        }
    }
}

void rewriteNames(Workbook &book, const Map &map)
{
    const QString editedName = book.sheetName(map.sheet);
    const QHash<QString, RangeRef> names = book.namedRanges();
    for (const auto &[name, target] : names.asKeyValueRange()) {
        if (!refTargetsEditedSheet(target, false, editedName)) {
            continue;
        }
        const std::optional<RangeRef> mapped = map.reference(target);
        if (!mapped.has_value()) {
            book.removeName(name);
        } else if (!(*mapped == target)) {
            book.defineName(name, *mapped);
        }
    }
    QList<DefinedName> defined = book.definedNames();
    bool touched = false;
    for (DefinedName &entry : defined) {
        if (!entry.ast) {
            continue;
        }
        const NodePtr adjusted = mapNode(entry.ast, map, entry.sheet == map.sheet, editedName);
        if (adjusted != entry.ast) {
            entry.ast = adjusted;
            entry.formula = nameBodyText(adjusted);
            touched = true;
        }
    }
    if (touched) {
        book.setDefinedNames(defined);
    }
    // A list validation that names a range keeps its live source.
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        QList<ValidationRule> rules = book.sheetAt(s).validations();
        bool changed = false;
        for (ValidationRule &rule : rules) {
            const ParseResult parsed = parseFormula(rule.listSource);
            if (rule.listSource.isEmpty() || !parsed.root || parsed.root->kind != Node::Kind::Ref) {
                continue;
            }
            RangeRef ref = parsed.root->ref;
            if (!refTargetsEditedSheet(ref, s == map.sheet, editedName)) {
                continue;
            }
            const std::optional<RangeRef> mapped = map.reference(ref);
            const QString text = mapped.has_value() ? rangeRefText(*mapped) : QString();
            if (text != rule.listSource) {
                rule.listSource = text;
                changed = true;
            }
        }
        if (changed) {
            book.sheetAt(s).setValidations(rules);
        }
    }
}

void rewriteRules(Workbook &book, const Map &map)
{
    const QString editedName = book.sheetName(map.sheet);
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        const bool owner = s == map.sheet;
        Sheet &sheet = book.sheetAt(s);
        QList<CondFormatRule> formats;
        bool touched = false;
        for (CondFormatRule rule : sheet.condFormats()) {
            const CellAddr anchor = rule.range.topLeft;
            // The rule's cells: on the edited sheet cut into the pieces that moved alike.
            QList<CondFormatRule> parts;
            QList<CellAddr> placedAt; // where each part's formula was written, in old coordinates
            if (!owner) {
                parts.append(rule);
                placedAt.append(anchor);
            } else {
                const Pieces pieces = piecesOf(rule.ranges(), map);
                if (pieces.all.isEmpty()) {
                    touched = true;
                    continue; // its cells are gone
                }
                if (pieces.untouched) {
                    parts.append(rule);
                    placedAt.append(anchor);
                } else if (pieces.uniform) {
                    rule.range = pieces.all.first().second;
                    rule.moreRanges.clear();
                    for (qsizetype i = 1; i < pieces.all.size(); ++i) {
                        rule.moreRanges.append(pieces.all.at(i).second);
                    }
                    parts.append(rule);
                    placedAt.append(pieces.all.first().first.topLeft);
                } else {
                    for (const auto &piece : pieces.all) {
                        CondFormatRule copy = rule;
                        copy.range = piece.second;
                        copy.moreRanges.clear();
                        parts.append(copy);
                        placedAt.append(piece.first.topLeft);
                    }
                }
                touched = touched || !pieces.untouched;
            }
            for (qsizetype i = 0; i < parts.size(); ++i) {
                CondFormatRule &part = parts[i];
                bool changed = false;
                part.formula = placedAndMapped(part.formula, anchor, placedAt.at(i), map, owner, editedName, &changed);
                part.formula2 = placedAndMapped(part.formula2, anchor, placedAt.at(i), map, owner, editedName, &changed);
                for (CfThreshold &threshold : part.thresholds) {
                    // A cfvo formula takes no relative reference: it moves, it is not shifted.
                    if (threshold.type == CfThreshold::Type::Formula && !isPlainNumber(threshold.value)) {
                        threshold.value = placedAndMapped(threshold.value, anchor, anchor, map, owner, editedName, &changed);
                    }
                }
                if (changed || part.ast || part.ast2) {
                    static_cast<void>(prepareCondRule(part));
                    touched = touched || changed;
                }
                formats.append(part);
            }
        }
        if (touched) {
            sheet.setCondFormats(formats);
        }

        QList<ValidationRule> validations;
        touched = false;
        for (ValidationRule rule : sheet.validations()) {
            const CellAddr anchor = rule.range.topLeft;
            QList<ValidationRule> parts;
            QList<CellAddr> placedAt;
            if (!owner) {
                parts.append(rule);
                placedAt.append(anchor);
            } else {
                const Pieces pieces = piecesOf(QList<CellRange>{rule.range} + rule.moreRanges, map);
                if (pieces.all.isEmpty()) {
                    touched = true;
                    continue;
                }
                if (pieces.untouched) {
                    parts.append(rule);
                    placedAt.append(anchor);
                } else if (pieces.uniform) {
                    rule.range = pieces.all.first().second;
                    rule.moreRanges.clear();
                    for (qsizetype i = 1; i < pieces.all.size(); ++i) {
                        rule.moreRanges.append(pieces.all.at(i).second);
                    }
                    parts.append(rule);
                    placedAt.append(pieces.all.first().first.topLeft);
                } else {
                    for (const auto &piece : pieces.all) {
                        ValidationRule copy = rule;
                        copy.range = piece.second;
                        copy.moreRanges.clear();
                        parts.append(copy);
                        placedAt.append(piece.first.topLeft);
                    }
                }
                touched = touched || !pieces.untouched;
            }
            for (qsizetype i = 0; i < parts.size(); ++i) {
                ValidationRule &part = parts[i];
                bool changed = false;
                part.formula1 = placedAndMapped(part.formula1, anchor, placedAt.at(i), map, owner, editedName, &changed);
                part.formula2 = placedAndMapped(part.formula2, anchor, placedAt.at(i), map, owner, editedName, &changed);
                const ParseResult source = parseFormula(part.listSource);
                if (source.root && source.root->kind != Node::Kind::Ref && source.root->kind != Node::Kind::Name) {
                    part.listSource = placedAndMapped(part.listSource, anchor, anchor, map, owner, editedName, &changed);
                }
                if (changed || part.ast1 || part.ast2) {
                    static_cast<void>(prepareValidationRule(part));
                    touched = touched || changed;
                }
                validations.append(part);
            }
        }
        if (touched) {
            sheet.setValidations(validations);
        }
    }
}

void rewriteCharts(Workbook &book, const Map &map)
{
    const QString editedName = book.sheetName(map.sheet);
    QList<ChartSpec> kept;
    for (ChartSpec spec : std::as_const(book.charts)) {
        const bool onEdited = spec.sheet == map.sheet;
        if (onEdited && !spec.rangeText.isEmpty()) {
            const CellRange range = parseChartRange(spec.rangeText);
            if (range.isValid()) {
                RangeRef ref;
                ref.range = range;
                const std::optional<RangeRef> mapped = map.reference(ref);
                spec.rangeText = mapped.has_value() ? addrText(mapped->range.topLeft) + QLatin1Char(':') + addrText(mapped->range.bottomRight)
                                                    : QString();
            }
        }
        for (ChartSeriesSpec &series : spec.series) {
            for (QString *text : {&series.catRange, &series.valRange, &series.name}) {
                const ParseResult parsed = parseFormula(*text);
                if (!parsed.root || parsed.root->kind != Node::Kind::Ref || (text == &series.name && parsed.root->ref.sheet.isEmpty())) {
                    continue;
                }
                RangeRef ref = parsed.root->ref;
                ref.sheet = unquotedSheetName(ref.sheet);
                if (!refTargetsEditedSheet(ref, false, editedName)) {
                    continue;
                }
                const std::optional<RangeRef> mapped = map.reference(ref);
                *text = mapped.has_value() ? rangeRefText(*mapped) : QString();
            }
        }
        spec.series.erase(std::remove_if(spec.series.begin(), spec.series.end(),
                                         [](const ChartSeriesSpec &series) { return series.valRange.isEmpty(); }),
                          spec.series.end());
        if (spec.part) {
            spec.part = mappedPart(*spec.part, [&](const QString &formula) {
                const auto parsed = parseFormula(formula);
                if (!parsed.root || !parsed.error.isEmpty()) {
                    return formula;
                }
                const auto mapped = mapNode(parsed.root, map, onEdited, editedName);
                return mapped == parsed.root ? formula : nodeText(mapped);
            });
            syncChartFields(spec);
        }
        const bool chartSheet = spec.sheet >= 0 && spec.sheet < book.sheetCount() && book.sheetAt(spec.sheet).isChartSheet();
        if (!parseChartRange(spec.rangeText).isValid() && spec.series.isEmpty() && !chartSheet) {
            continue; // no data source left
        }
        if (onEdited) {
            if (const auto moved = map.cell({spec.anchorRow, spec.anchorCol})) {
                spec.anchorRow = moved->row;
                spec.anchorCol = moved->col;
            }
        }
        kept.append(spec);
    }
    book.charts = kept;
    for (DrawingAnchor &image : drawingAnchors(book)) {
        if (image.sheet != map.sheet) continue;
        const auto &sheet = book.sheetAt(map.sheet);
        DrawingAnchor placed = image;
        if (placed.placement == ImageSpec::Placement::Free) {
            if (!map.cutMove) continue;
            setDrawingFrame(placed, sheet, drawingFrame(placed, sheet), {}, true);
        }
        const CellAddr start{placed.anchorRow, placed.anchorCol};
        if (map.cutMove) {
            if (const auto moved = map.cell(start); moved && *moved != start) {
                const int dr = moved->row - start.row, dc = moved->col - start.col;
                placed.anchorRow = moved->row; placed.anchorCol = moved->col;
                if (placed.endRow >= 0) placed.endRow += dr;
                if (placed.endCol >= 0) placed.endCol += dc;
                if (placed.placement == ImageSpec::Placement::Free) {
                    placed.absoluteX = imageAxisPosition(sheet, placed.anchorCol, false) + placed.offsetX;
                    placed.absoluteY = imageAxisPosition(sheet, placed.anchorRow, true) + placed.offsetY;
                }
                image = placed;
            }
        } else if (map.drawingCell) {
            const auto moved = map.drawingCell(start);
            image.anchorRow = moved.row; image.anchorCol = moved.col;
            if (image.placement == ImageSpec::Placement::MoveAndSize && image.endRow >= 0 && image.endCol >= 0) {
                const auto end = map.drawingCell({image.endRow, image.endCol});
                image.endRow = end.row; image.endCol = end.col;
            }
        }
    }
}

} // namespace QindaOffice::Calc::CellRemap
