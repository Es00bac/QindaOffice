// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_paste.h"

#include "parser.h"
#include "range_math.h"
#include "sheet.h"
#include "table_edit.h"

#include <QCoreApplication>

#include <cmath>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

const char kContext[] = "CalcPaste";

QString tr(const char *text)
{
    return QCoreApplication::translate(kContext, text);
}

// Style pieces: a paste takes the groups it brings and leaves the rest as
// the target had them.
void takeNumberFormat(CellStyle *into, const CellStyle &from)
{
    into->numberFormat = from.numberFormat;
}

void takeOtherFormats(CellStyle *into, const CellStyle &from)
{
    into->fontFamily = from.fontFamily;
    into->fontSize = from.fontSize;
    into->bold = from.bold;
    into->italic = from.italic;
    into->underline = from.underline;
    into->strikeout = from.strikeout;
    into->script = from.script;
    into->fg = from.fg;
    into->fontTraits = from.fontTraits;
    into->bg = from.bg;
    into->pattern = from.pattern;
    into->patternBg = from.patternBg;
    into->gradient = from.gradient;
    into->alignment = from.alignment;
    into->vAlign = from.vAlign;
    into->wrap = from.wrap;
    into->indent = from.indent;
    into->rotation = from.rotation;
    into->shrinkToFit = from.shrinkToFit;
    into->readingOrder = from.readingOrder;
    into->justifyLastLine = from.justifyLastLine;
    into->relativeIndent = from.relativeIndent;
    into->locked = from.locked;
    into->hiddenFormula = from.hiddenFormula;
    into->quotePrefix = from.quotePrefix;
}

void literalColor(std::optional<StyleColor> *color)
{
    if (color->has_value() && (*color)->kind == StyleColor::Kind::Theme) {
        (*color)->kind = StyleColor::Kind::Rgb;
        (*color)->index = 0;
        (*color)->tint = 0;
    }
}

// "Using Source theme": the colours stop naming a slot of the theme.
void literalColors(CellStyle *style)
{
    literalColor(&style->fg);
    literalColor(&style->bg);
    literalColor(&style->patternBg);
    for (BorderEdge *edge : {&style->borders.left, &style->borders.right, &style->borders.top, &style->borders.bottom,
                             &style->borders.diagonal}) {
        literalColor(&edge->color);
    }
}

// A formula with every relative reference moved, a reference that leaves the
// sheet becoming #REF!.
NodePtr movedFormula(const NodePtr &ast, qint32 dr, qint32 dc);

NodePtr movedRef(const NodePtr &node, qint32 dr, qint32 dc)
{
    if (!node) {
        return node;
    }
    switch (node->kind) {
    case Node::Kind::Ref: {
        const NodePtr shifted = shiftNode(node, dr, dc);
        const CellRange &r = shifted->ref.range;
        const bool gone = (!shifted->ref.wholeCols && (r.topLeft.row < 0 || r.bottomRight.row >= Sheet::kMaxRows))
            || (!shifted->ref.wholeRows && (r.topLeft.col < 0 || r.bottomRight.col >= Sheet::kMaxCols));
        return gone ? Node::makeError(Err::Ref) : shifted;
    }
    case Node::Kind::Unary:
        return Node::makeUnary(node->op, movedRef(node->left, dr, dc));
    case Node::Kind::Binary:
        return Node::makeBinary(node->op, movedRef(node->left, dr, dc), movedRef(node->right, dr, dc));
    case Node::Kind::Call: {
        QVector<NodePtr> args;
        for (const NodePtr &arg : node->args) {
            args.append(movedRef(arg, dr, dc));
        }
        return Node::makeCall(node->text, std::move(args));
    }
    default:
        return node;
    }
}

NodePtr movedFormula(const NodePtr &ast, qint32 dr, qint32 dc)
{
    return dr == 0 && dc == 0 ? ast : movedRef(ast, dr, dc);
}

// The text a literal is typed as: a text that would read as something else
// gets the apostrophe a user would type.
QString inputFor(const Value &value)
{
    if (const auto *text = std::get_if<QString>(&value)) {
        const bool plain = isText(Workbook::inputValue(*text)) && Workbook::inputValue(*text) == value;
        return plain && !text->startsWith(QLatin1Char('=')) && !text->startsWith(QLatin1Char('\'')) ? *text
                                                                                                    : QLatin1Char('\'') + *text;
    }
    if (const auto *number = std::get_if<double>(&value)) {
        return QString::number(*number, 'g', 17);
    }
    if (const auto *flag = std::get_if<bool>(&value)) {
        return *flag ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
    }
    return {};
}

struct Writer {
    Workbook &book;
    qint32 sheet;
    QSet<CellKey> erased;

    void erase(const CellAddr &addr)
    {
        if (book.sheetAt(sheet).clearCell(addr)) {
            const CellKey key(sheet, addr.row, addr.col);
            book.dependencies().updateCell(key, {});
            erased.insert(key);
        }
    }
    void put(const CellAddr &addr, const ClipCell &src, const PasteParts &parts, const NodePtr &formula)
    {
        if (!parts.asValues && formula) {
            book.installFormula(sheet, addr, formula, nodeText(formula), src.dynamicArray);
        } else if (isErr(src.value)) {
            book.setCellValue(sheet, addr, src.value);
        } else if (isBlank(src.value)) {
            erase(addr);
        } else {
            setTableAwareInput(book, sheet, addr, inputFor(src.value));
        }
        if (!parts.asValues && !formula && src.rich != nullptr) {
            static_cast<void>(book.setRichText(sheet, addr, src.rich));
        }
    }
};

// dest `op` source, for Add, Subtract, Multiply and Divide.
std::optional<Value> operated(PasteOperation op, double dest, double source)
{
    switch (op) {
    case PasteOperation::Add:
        return Value(dest + source);
    case PasteOperation::Subtract:
        return Value(dest - source);
    case PasteOperation::Multiply:
        return Value(dest * source);
    case PasteOperation::Divide:
        return source == 0 ? Value(Err::Div0) : Value(dest / source);
    case PasteOperation::None:
        break;
    }
    return std::nullopt;
}

QChar operatorOf(PasteOperation op)
{
    return op == PasteOperation::Add ? QLatin1Char('+') : op == PasteOperation::Subtract ? QLatin1Char('-')
        : op == PasteOperation::Multiply                                                  ? QLatin1Char('*')
                                                                                          : QLatin1Char('/');
}

// Applies the operation to the target cell holding a number or a formula.
void operate(Writer &w, const CellAddr &addr, PasteOperation op, double source)
{
    const Cell *cell = w.book.sheetAt(w.sheet).cellAt(addr);
    const QString number = QString::number(source, 'g', 17);
    if (cell != nullptr && cell->hasFormula()) {
        w.book.setCellInput(w.sheet, addr, QStringLiteral("=(%1)%2(%3)").arg(cell->formula, operatorOf(op), number));
        return;
    }
    if (cell != nullptr && isNumber(cell->value)) {
        if (const auto result = operated(op, std::get<double>(cell->value), source)) {
            w.book.setCellValue(w.sheet, addr, *result);
        }
        return;
    }
    // An empty target counts as 0 for Add and Subtract; text and the rest are left.
    if ((cell == nullptr || isBlank(cell->value)) && (op == PasteOperation::Add || op == PasteOperation::Subtract)) {
        w.book.setCellValue(w.sheet, addr, *operated(op, 0, source));
    }
}

template <typename Rule>
void dropFrom(QList<Rule> *rules, const CellRange &area)
{
    QList<Rule> kept;
    for (Rule rule : *rules) {
        QList<CellRange> left;
        for (const CellRange &range : QList<CellRange>{rule.range} + rule.moreRanges) {
            left += subtractRange(range, area);
        }
        if (left.isEmpty()) {
            continue;
        }
        rule.range = left.takeFirst();
        rule.moreRanges = left;
        kept.append(rule);
    }
    *rules = kept;
}

CellRange turned(const CellRange &range)
{
    return {{range.topLeft.col, range.topLeft.row}, {range.bottomRight.col, range.bottomRight.row}};
}

} // namespace

CellRange pasteArea(const ClipBlock &clip, const CellRange &target, const PasteOptions &options)
{
    const qint32 rows = options.transpose ? clip.cols : clip.rows;
    const qint32 cols = options.transpose ? clip.rows : clip.cols;
    const qint32 targetRows = target.bottomRight.row - target.topLeft.row + 1;
    const qint32 targetCols = target.bottomRight.col - target.topLeft.col + 1;
    qint32 tilesRows = 1;
    qint32 tilesCols = 1;
    // A selection that is a whole number of blocks is filled with them (a single
    // cell fills any selection).
    if (rows > 0 && cols > 0 && targetRows % rows == 0 && targetCols % cols == 0) {
        tilesRows = targetRows / rows;
        tilesCols = targetCols / cols;
    }
    return {target.topLeft, {target.topLeft.row + rows * tilesRows - 1, target.topLeft.col + cols * tilesCols - 1}};
}

PasteOutcome pasteClipInto(Workbook &book, qint32 sheetIndex, const CellRange &target, const ClipBlock &clip,
                           const PasteOptions &options, const QString &documentId)
{
    PasteOutcome outcome;
    if (clip.isEmpty() || !target.isValid()) {
        outcome.refusal = tr("There is nothing to paste.");
        return outcome;
    }
    const PasteParts parts = partsOf(options);
    const bool link = options.link;
    if (link && (clip.documentId != documentId || !clip.source.isValid())) {
        outcome.refusal = tr("Paste Link needs cells copied from this workbook.");
        return outcome;
    }
    Sheet &sheet = book.sheetAt(sheetIndex);
    const CellRange area = pasteArea(clip, target, options);
    if (area.bottomRight.row >= Sheet::kMaxRows || area.bottomRight.col >= Sheet::kMaxCols) {
        outcome.refusal = tr("The pasted cells would run past the end of the sheet.");
        return outcome;
    }
    for (const CellRange &merge : sheet.merges()) {
        if (rangesOverlap(merge, area) && !rangeContains(area, merge) && (parts.contents || parts.merges || parts.otherFormats)) {
            outcome.refusal = tr("To do this, all the merged cells need to be the same size.");
            return outcome;
        }
    }

    CommentThreads pastedThreads;
    if (const auto why = preparePasteThreads(sheet, clip, area, options, &pastedThreads); !why.isEmpty()) {
        outcome.refusal = why;
        return outcome;
    }
    QSet<quint64> threadCells;
    for (const auto &message : clip.threads.comments) if (message.parentId.isEmpty()) threadCells.insert(message.cell.key());
    const qint32 blockRows = options.transpose ? clip.cols : clip.rows;
    const qint32 blockCols = options.transpose ? clip.rows : clip.cols;
    const bool known = clip.formatsKnown;
    Writer w{book, sheetIndex, {}};
    book.beginBatch();
    // The target's rules and merges that the paste replaces.
    if (parts.merges && known) {
        QList<CellRange> merges = sheet.merges();
        merges.removeIf([&area](const CellRange &merge) { return rangesOverlap(merge, area); });
        sheet.replaceContents(sheet.cells(), sheet.styleIds(), sheet.columnWidths(), sheet.rowHeights(), merges);
    }
    if (parts.validation && known) {
        QList<ValidationRule> rules = sheet.validations();
        dropFrom(&rules, area);
        sheet.setValidations(rules);
    }
    if (parts.conditional && known && !parts.keepTargetConditional) {
        QList<CondFormatRule> rules = sheet.condFormats();
        dropFrom(&rules, area);
        sheet.setCondFormats(rules);
    }
    QList<CondFormatRule> addedConditional;
    QList<ValidationRule> addedValidations;
    for (qint32 tileRow = 0; tileRow < (area.bottomRight.row - area.topLeft.row + 1) / blockRows; ++tileRow) {
        for (qint32 tileCol = 0; tileCol < (area.bottomRight.col - area.topLeft.col + 1) / blockCols; ++tileCol) {
            const CellAddr origin{area.topLeft.row + tileRow * blockRows, area.topLeft.col + tileCol * blockCols};
            for (qint32 r = 0; r < clip.rows; ++r) {
                for (qint32 c = 0; c < clip.cols; ++c) {
                    const ClipCell &src = clip.at(r, c);
                    const CellAddr dest{origin.row + (options.transpose ? c : r), origin.col + (options.transpose ? r : c)};
                    if (options.skipBlanks && !src.present && !src.comment && !src.link && !threadCells.contains(CellAddr{r, c}.key())) {
                        continue;
                    }
                    if (parts.contents) {
                        const CellAddr from{clip.source.isValid() ? clip.source.topLeft.row + r : 0,
                                            clip.source.isValid() ? clip.source.topLeft.col + c : 0};
                        if (link) {
                            const QString text = QStringLiteral("=%1!%2").arg(quotedSheetName(clip.sheetName), addrText(from, true, true));
                            book.setCellInput(sheetIndex, dest, text);
                        } else if (options.operation != PasteOperation::None) {
                            if (src.present && isNumber(src.value)) {
                                operate(w, dest, options.operation, std::get<double>(src.value));
                            }
                        } else if (src.present) {
                            NodePtr formula;
                            if (!src.formula.isEmpty() && !parts.asValues) {
                                formula = parseFormula(src.formula).root;
                                if (formula && clip.source.isValid() && !clip.cut) {
                                    formula = movedFormula(formula, dest.row - from.row, dest.col - from.col);
                                }
                            }
                            w.put(dest, src, parts, formula);
                        } else {
                            w.erase(dest);
                        }
                    }
                    if (known && (parts.numberFormat || parts.otherFormats || parts.borders)) {
                        CellStyle source = src.style.value_or(CellStyle{});
                        if (parts.sourceTheme) {
                            literalColors(&source);
                        }
                        const qint32 oldId = sheet.styleIdAt(dest);
                        const CellStyle *old = oldId != 0 ? book.style(oldId) : nullptr;
                        CellStyle next = old != nullptr ? *old : CellStyle{};
                        if (parts.numberFormat && parts.otherFormats && parts.borders) {
                            next = source;
                        } else {
                            if (parts.numberFormat) {
                                takeNumberFormat(&next, source);
                            }
                            if (parts.otherFormats) {
                                takeOtherFormats(&next, source);
                            }
                            if (parts.borders) {
                                next.borders = source.borders;
                            }
                        }
                        sheet.setStyleIdAt(dest, book.addStyle(next));
                    }
                    if (parts.comments && (src.comment.has_value() || parts.replaceComments || threadCells.contains(CellAddr{r, c}.key()))) {
                        if (src.comment.has_value() && !threadCells.contains(CellAddr{r, c}.key())) {
                            sheet.setCommentAt(dest, *src.comment);
                        } else {
                            sheet.clearCommentAt(dest);
                        }
                    }
                    if (parts.hyperlinks && known) {
                        QList<Hyperlink> links = sheet.hyperlinks();
                        links.removeIf([&dest](const Hyperlink &l) { return l.range == CellRange{dest, dest}; });
                        if (src.link.has_value()) {
                            Hyperlink moved = *src.link;
                            moved.range = {dest, dest};
                            links.append(moved);
                        }
                        sheet.setHyperlinks(links);
                    }
                }
            }
            // Merges, rules and widths of this tile.
            const auto place = [&](const CellRange &range) {
                return translatedRange(options.transpose ? turned(range) : range, origin.row, origin.col);
            };
            if (parts.merges && known) {
                for (const CellRange &merge : clip.merges) {
                    sheet.addMerge(place(merge));
                }
            }
            if (parts.conditional && known) {
                for (CondFormatRule rule : clip.condFormats) {
                    rule.range = place(rule.range);
                    addedConditional.append(rule);
                }
            }
            if (parts.validation && known) {
                for (ValidationRule rule : clip.validations) {
                    rule.range = place(rule.range);
                    addedValidations.append(rule);
                }
            }
            if (parts.columnWidths && !options.transpose && tileRow == 0) {
                for (qint32 c = 0; c < clip.cols && c < clip.colWidths.size(); ++c) {
                    if (clip.colWidths.at(c) > 0) {
                        sheet.setColumnWidth(origin.col + c, clip.colWidths.at(c));
                    }
                }
            }
            if (clip.shape == ClipShape::Rows && !options.transpose && parts.numberFormat && tileCol == 0) {
                for (qint32 r = 0; r < clip.rows && r < clip.rowHeights.size(); ++r) {
                    if (clip.rowHeights.at(r) > 0) {
                        sheet.setRowHeight(origin.row + r, clip.rowHeights.at(r));
                    }
                }
            }
            // A legacy array formula copied whole goes back as one.
            if (parts.contents && !parts.asValues && !link && options.operation == PasteOperation::None && !options.transpose) {
                for (const ClipArray &array : clip.arrays) {
                    NodePtr formula = parseFormula(array.formula).root;
                    const CellRange block = translatedRange(array.block, origin.row, origin.col);
                    if (formula && clip.source.isValid() && !clip.cut) {
                        formula = movedFormula(formula, origin.row - clip.source.topLeft.row, origin.col - clip.source.topLeft.col);
                    }
                    if (formula) {
                        book.installArrayFormula(sheetIndex, block, formula, nodeText(formula));
                    }
                }
            }
        }
    }
    if (!addedConditional.isEmpty()) {
        QList<CondFormatRule> rules = sheet.condFormats();
        rules += addedConditional;
        sheet.setCondFormats(rules);
    }
    if (!addedValidations.isEmpty()) {
        QList<ValidationRule> rules = sheet.validations();
        rules += addedValidations;
        sheet.setValidations(rules);
    }
    sheet.setThreadedComments(std::move(pastedThreads));
    book.endBatch();
    if (!w.erased.isEmpty()) {
        book.recalc(w.erased);
        syncTableHeaders(book, sheetIndex);
    }
    outcome.ok = true;
    outcome.area = area;
    return outcome;
}

} // namespace QindaOffice::Apps::QindaCalc
