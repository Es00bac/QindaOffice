// SPDX-License-Identifier: GPL-3.0-or-later
// Carrying out a sort (sort_internal.h, M108, D-125): the cells and what is
// attached to a cell move to their new places; conditional-format and
// validation ranges are rebuilt around the cells that moved.

#include "sort_internal.h"

#include "workbook.h"

#include <QMap>
#include <QSet>

#include <algorithm>

namespace QindaOffice::Calc {

namespace {

using Span = std::pair<qint32, qint32>;

struct Geometry {
    bool rows = true;
    qint32 lo = 0; // the cross axis of the block
    qint32 hi = 0;
    QHash<qint32, qint32> placeOf; // source record → destination record
    [[nodiscard]] CellAddr at(qint32 record, qint32 cross) const { return rows ? CellAddr{record, cross} : CellAddr{cross, record}; }
    [[nodiscard]] qint32 recordOf(const CellAddr &a) const { return rows ? a.row : a.col; }
    [[nodiscard]] qint32 crossOf(const CellAddr &a) const { return rows ? a.col : a.row; }
};

// Where the cell at `addr` goes, or nullopt when it does not move.
std::optional<CellAddr> movedAddr(const Geometry &g, const CellRange &block, const CellAddr &addr)
{
    if (!block.contains(addr)) {
        return std::nullopt;
    }
    const auto it = g.placeOf.constFind(g.recordOf(addr));
    return it == g.placeOf.constEnd() ? std::nullopt : std::optional<CellAddr>(g.at(it.value(), g.crossOf(addr)));
}

// `range` less the cells of `block`: up to four rectangles.
QList<CellRange> without(const CellRange &range, const CellRange &block)
{
    const bool apart = range.bottomRight.row < block.topLeft.row || range.topLeft.row > block.bottomRight.row
        || range.bottomRight.col < block.topLeft.col || range.topLeft.col > block.bottomRight.col;
    if (apart) {
        return {range};
    }
    QList<CellRange> out;
    if (range.topLeft.row < block.topLeft.row) {
        out.append(CellRange{range.topLeft, {block.topLeft.row - 1, range.bottomRight.col}});
    }
    if (range.bottomRight.row > block.bottomRight.row) {
        out.append(CellRange{{block.bottomRight.row + 1, range.topLeft.col}, range.bottomRight});
    }
    const qint32 top = std::max(range.topLeft.row, block.topLeft.row);
    const qint32 bottom = std::min(range.bottomRight.row, block.bottomRight.row);
    if (range.topLeft.col < block.topLeft.col) {
        out.append(CellRange{{top, range.topLeft.col}, {bottom, block.topLeft.col - 1}});
    }
    if (range.bottomRight.col > block.bottomRight.col) {
        out.append(CellRange{{top, block.bottomRight.col + 1}, {bottom, range.bottomRight.col}});
    }
    return out;
}

// The rectangles that cover exactly `cells`: each row's runs of columns, a run
// that repeats on the next row extending the rectangle it opened.
QList<CellRange> rectanglesOf(const QSet<quint64> &cells)
{
    QMap<qint32, QList<qint32>> columnsByRow;
    for (const quint64 key : cells) {
        columnsByRow[qint32(key & 0xffffffffu)].append(qint32(key >> 32));
    }
    QList<CellRange> out;
    QMap<Span, qint32> open; // run → the row it started on
    qint32 previous = -2;
    const auto close = [&](const Span &span) {
        out.append(CellRange{{open.value(span), span.first}, {previous, span.second}});
        open.remove(span);
    };
    for (auto it = columnsByRow.begin(); it != columnsByRow.end(); ++it) {
        QList<qint32> columns = it.value();
        std::sort(columns.begin(), columns.end());
        QSet<Span> runs;
        for (qsizetype i = 0; i < columns.size();) {
            qsizetype j = i;
            while (j + 1 < columns.size() && columns.at(j + 1) == columns.at(j) + 1) {
                ++j;
            }
            runs.insert(Span{columns.at(i), columns.at(j)});
            i = j + 1;
        }
        for (const Span &span : open.keys()) {
            if (it.key() != previous + 1 || !runs.contains(span)) {
                close(span);
            }
        }
        for (const Span &span : runs) {
            if (!open.contains(span)) {
                open.insert(span, it.key());
            }
        }
        previous = it.key();
    }
    for (const Span &span : open.keys()) {
        close(span);
    }
    std::sort(out.begin(), out.end(), [](const CellRange &a, const CellRange &b) {
        return a.topLeft.row != b.topLeft.row ? a.topLeft.row < b.topLeft.row : a.topLeft.col < b.topLeft.col;
    });
    return out;
}

// The ranges a rule covers after the sort, or nullopt when the sort changes
// nothing about them (every record that moves is covered alike): the rule
// follows its cells to their new places.
std::optional<QList<CellRange>> permutedCoverage(const QList<CellRange> &ranges, const SortMove &move,
                                                 const Geometry &g)
{
    const auto covered = [&ranges](const CellAddr &addr) {
        return std::any_of(ranges.cbegin(), ranges.cend(), [&addr](const CellRange &r) { return r.contains(addr); });
    };
    bool uniform = true;
    for (qint32 cross = g.lo; cross <= g.hi && uniform; ++cross) {
        std::optional<bool> first;
        for (const qint32 record : move.places) {
            const bool now = covered(g.at(record, cross));
            if (!first.has_value()) {
                first = now;
            } else if (now != *first) {
                uniform = false;
                break;
            }
        }
    }
    if (uniform) {
        return std::nullopt;
    }
    QList<CellRange> out;
    for (const CellRange &range : ranges) {
        out += without(range, move.block);
    }
    QSet<quint64> cells;
    const qint32 firstRecord = g.rows ? move.block.topLeft.row : move.block.topLeft.col;
    const qint32 lastRecord = g.rows ? move.block.bottomRight.row : move.block.bottomRight.col;
    for (qint32 record = firstRecord; record <= lastRecord; ++record) {
        const qint32 target = g.placeOf.value(record, record); // a record the filter hid stays
        for (qint32 cross = g.lo; cross <= g.hi; ++cross) {
            if (covered(g.at(record, cross))) {
                cells.insert(g.at(target, cross).key());
            }
        }
    }
    out += rectanglesOf(cells);
    return out;
}

// A rule over new ranges: its relative formulas shift by how far the anchor
// (the first range's top-left cell) moved, so each covered cell still
// evaluates what it did.
template <class Rule, class Shifter>
void retarget(Rule *rule, const QList<CellRange> &ranges, const Shifter &shift)
{
    if (ranges.isEmpty()) {
        return;
    }
    const CellAddr before = rule->range.topLeft;
    rule->range = ranges.first();
    rule->moreRanges = ranges.mid(1);
    const qint32 dr = rule->range.topLeft.row - before.row;
    const qint32 dc = rule->range.topLeft.col - before.col;
    if (dr != 0 || dc != 0) {
        shift(rule, dr, dc);
    }
}

void shiftFormula(NodePtr *ast, QString *text, qint32 dr, qint32 dc)
{
    if (*ast != nullptr) {
        *ast = shiftNode(*ast, dr, dc);
        *text = nodeText(*ast);
    }
}

} // namespace

void applySortMove(Workbook &book, qint32 sheetIndex, const SortMove &move)
{
    Sheet &sheet = book.sheetAt(sheetIndex);
    Geometry g;
    g.rows = move.rows;
    g.lo = move.rows ? move.block.topLeft.col : move.block.topLeft.row;
    g.hi = move.rows ? move.block.bottomRight.col : move.block.bottomRight.row;
    for (qsizetype i = 0; i < move.places.size(); ++i) {
        g.placeOf.insert(move.sources.at(i), move.places.at(i));
    }

    // Cells and formats: lifted out first (source and destination overlap).
    QHash<quint64, Cell> cells = sheet.cells();
    QHash<quint64, qint32> styles = sheet.styleIds();
    QHash<quint64, Cell> movedCells;
    QHash<quint64, qint32> movedStyles;
    for (qsizetype i = 0; i < move.places.size(); ++i) {
        const qint32 source = move.sources.at(i);
        const qint32 destination = move.places.at(i);
        const qint32 delta = destination - source;
        for (qint32 cross = g.lo; cross <= g.hi; ++cross) {
            const CellAddr from = g.at(source, cross);
            const CellAddr to = g.at(destination, cross);
            if (const auto cell = cells.constFind(from.key()); cell != cells.constEnd()) {
                Cell copy = cell.value();
                if (copy.ast && delta != 0) {
                    // A formula that travels keeps meaning the same thing
                    // relative to its new place (absolute axes stay put).
                    copy.ast = shiftNode(copy.ast, g.rows ? delta : 0, g.rows ? 0 : delta);
                    copy.formula = nodeText(copy.ast);
                }
                movedCells.insert(to.key(), copy);
            }
            if (const auto style = styles.constFind(from.key()); style != styles.constEnd()) {
                movedStyles.insert(to.key(), style.value());
            }
        }
    }
    for (const qint32 record : move.places) {
        for (qint32 cross = g.lo; cross <= g.hi; ++cross) {
            cells.remove(g.at(record, cross).key());
            styles.remove(g.at(record, cross).key());
        }
    }
    for (const auto &[key, cell] : movedCells.asKeyValueRange()) {
        cells.insert(key, cell);
    }
    for (const auto &[key, id] : movedStyles.asKeyValueRange()) {
        styles.insert(key, id);
    }

    // Merges of one record (validated by the caller) travel with it.
    QList<CellRange> merges;
    for (CellRange merge : sheet.merges()) {
        if (const auto to = movedAddr(g, move.block, merge.topLeft)) {
            const qint32 delta = g.recordOf(*to) - g.recordOf(merge.topLeft);
            (g.rows ? merge.topLeft.row : merge.topLeft.col) += delta;
            (g.rows ? merge.bottomRight.row : merge.bottomRight.col) += delta;
        }
        merges.append(merge);
    }
    sheet.replaceContents(std::move(cells), std::move(styles), sheet.columnWidths(), sheet.rowHeights(), std::move(merges));

    // Notes.
    QHash<quint64, CellComment> comments;
    for (const auto &[key, comment] : sheet.comments().asKeyValueRange()) {
        const CellAddr addr{qint32(key & 0xffffffffu), qint32(key >> 32)};
        comments.insert(movedAddr(g, move.block, addr).value_or(addr).key(), comment);
    }
    sheet.setComments(comments);
    CommentThreads threads = sheet.threadedComments();
    mapCommentThreads(&threads, [&](CellAddr at) -> std::optional<CellAddr> {
        return movedAddr(g, move.block, at).value_or(at);
    });
    sheet.setThreadedComments(std::move(threads));

    // Hyperlinks of one cell.
    QList<Hyperlink> links = sheet.hyperlinks();
    for (Hyperlink &link : links) {
        if (link.range.topLeft == link.range.bottomRight) {
            if (const auto to = movedAddr(g, move.block, link.range.topLeft)) {
                link.range = {*to, *to};
            }
        }
    }
    sheet.setHyperlinks(links);

    // Conditional formats and validations follow their cells.
    QList<CondFormatRule> formats = sheet.condFormats();
    for (CondFormatRule &rule : formats) {
        if (const auto ranges = permutedCoverage(rule.ranges(), move, g)) {
            retarget(&rule, *ranges, [](CondFormatRule *r, qint32 dr, qint32 dc) {
                shiftFormula(&r->ast, &r->formula, dr, dc);
                shiftFormula(&r->ast2, &r->formula2, dr, dc);
            });
        }
    }
    sheet.setCondFormats(formats);
    QList<ValidationRule> validations = sheet.validations();
    for (ValidationRule &rule : validations) {
        QList<CellRange> ranges{rule.range};
        ranges += rule.moreRanges;
        if (const auto next = permutedCoverage(ranges, move, g)) {
            retarget(&rule, *next, [](ValidationRule *r, qint32 dr, qint32 dc) {
                shiftFormula(&r->ast1, &r->formula1, dr, dc);
                shiftFormula(&r->ast2, &r->formula2, dr, dc);
            });
        }
    }
    sheet.setValidations(validations);
    book.reindexAll();
}

} // namespace QindaOffice::Calc
