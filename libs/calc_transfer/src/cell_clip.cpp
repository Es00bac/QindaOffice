// SPDX-License-Identifier: GPL-3.0-or-later
#include "cell_clip.h"


#include "number_format.h"
#include "parser.h"
#include "range_math.h"
#include "sheet.h"

#include <QCoreApplication>

namespace QindaOffice::CalcTransfer {

using namespace CalcEng;

QString cellDisplayText(const Workbook &book, qint32 sheet, const CellAddr &addr)
{
    const Sheet &s = book.sheetAt(sheet);
    const Cell *cell = s.cellAt(addr);
    if (cell == nullptr || isBlank(cell->value)) {
        return {};
    }
    const CellStyle *style = book.style(s.styleIdAt(addr));
    const QString code = style != nullptr && !style->numberFormat.isEmpty() ? style->numberFormat : QStringLiteral("General");
    return NumberFormat(code).format(cell->value).text;
}

namespace {

// A formula (engine spelling, no '=') written for a rule's first cell,
// re-expressed for a piece whose first cell is (dr, dc) away.
QString reanchored(const QString &formula, const NodePtr &ast, qint32 dr, qint32 dc)
{
    if (formula.isEmpty() || (dr == 0 && dc == 0)) {
        return formula;
    }
    const NodePtr root = ast ? ast : parseFormula(formula).root;
    return root ? nodeText(shiftNode(root, dr, dc)) : formula;
}

template <typename Rule>
Rule piece(const Rule &rule, const CellRange &part, const CellRange &block)
{
    Rule copy = rule;
    copy.range = translatedRange(part, -block.topLeft.row, -block.topLeft.col);
    copy.moreRanges.clear();
    return copy;
}

} // namespace

QList<CondFormatRule> clipCondFormats(const QList<CondFormatRule> &rules, const CellRange &block)
{
    QList<CondFormatRule> out;
    for (const CondFormatRule &rule : rules) {
        for (const CellRange &area : rule.ranges()) {
            const std::optional<CellRange> part = intersectRanges(area, block);
            if (!part.has_value()) {
                continue;
            }
            CondFormatRule copy = piece(rule, *part, block);
            const qint32 dr = part->topLeft.row - rule.range.topLeft.row;
            const qint32 dc = part->topLeft.col - rule.range.topLeft.col;
            if (!rule.formula.isEmpty()) {
                copy.formula = reanchored(rule.formula, rule.ast, dr, dc);
                copy.ast = parseFormula(copy.formula).root;
            }
            if (!rule.formula2.isEmpty()) {
                copy.formula2 = reanchored(rule.formula2, rule.ast2, dr, dc);
                copy.ast2 = parseFormula(copy.formula2).root;
            }
            for (CfThreshold &threshold : copy.thresholds) {
                if (threshold.type == CfThreshold::Type::Formula) {
                    threshold.value = reanchored(threshold.value, nullptr, dr, dc);
                }
            }
            out.append(copy);
        }
    }
    return out;
}

QList<ValidationRule> clipValidations(const QList<ValidationRule> &rules, const CellRange &block)
{
    QList<ValidationRule> out;
    for (const ValidationRule &rule : rules) {
        for (const CellRange &area : QList<CellRange>{rule.range} + rule.moreRanges) {
            const std::optional<CellRange> part = intersectRanges(area, block);
            if (!part.has_value()) {
                continue;
            }
            ValidationRule copy = piece(rule, *part, block);
            const qint32 dr = part->topLeft.row - rule.range.topLeft.row;
            const qint32 dc = part->topLeft.col - rule.range.topLeft.col;
            if (!rule.formula1.isEmpty()) {
                copy.formula1 = reanchored(rule.formula1, rule.ast1, dr, dc);
                copy.ast1 = parseFormula(copy.formula1).root;
            }
            if (!rule.formula2.isEmpty()) {
                copy.formula2 = reanchored(rule.formula2, rule.ast2, dr, dc);
                copy.ast2 = parseFormula(copy.formula2).root;
            }
            out.append(copy);
        }
    }
    return out;
}

ClipBlock captureClip(const Workbook &book, qint32 sheetIndex, const CellRange &range, ClipShape shape, const QString &documentId)
{
    ClipBlock clip;
    if (!range.isValid() || range.bottomRight.row >= Sheet::kMaxRows || range.bottomRight.col >= Sheet::kMaxCols
        || range.cellCount() > 4'000'000 || sheetIndex < 0 || sheetIndex >= book.sheetCount()) {
        return clip;
    }
    const Sheet &sheet = book.sheetAt(sheetIndex);
    clip.documentId = documentId;
    clip.sheetName = sheet.name();
    clip.source = range;
    clip.rows = range.bottomRight.row - range.topLeft.row + 1;
    clip.cols = range.bottomRight.col - range.topLeft.col + 1;
    clip.shape = shape;
    clip.cells.reserve(qsizetype(clip.rows) * clip.cols);
    for (qint32 row = range.topLeft.row; row <= range.bottomRight.row; ++row) {
        for (qint32 col = range.topLeft.col; col <= range.bottomRight.col; ++col) {
            const CellAddr addr{row, col};
            ClipCell cc;
            cc.text = cellDisplayText(book, sheetIndex, addr);
            if (const Cell *cell = sheet.cellAt(addr)) {
                cc.present = true;
                cc.value = cell->value;
                cc.rich = cell->rich;
                if (cell->hasFormula()) {
                    cc.formula = cell->formula;
                    cc.dynamicArray = cell->dynamicArray;
                }
                // A spilled cell is its anchor's to rewrite: copied with the
                // anchor it is not content of its own.
                if (cell->isSpilled() && range.contains(cell->spillAnchor)) {
                    const Cell *anchor = sheet.cellAt(cell->spillAnchor);
                    if (anchor != nullptr && anchor->hasFormula()) {
                        cc.present = false;
                        cc.value = Value();
                        cc.rich.reset();
                    }
                }
                // A legacy array formula travels only whole.
                if (cell->isArrayAnchor() && rangeContains(range, cell->arrayRange)) {
                    clip.arrays.append(ClipArray{translatedRange(cell->arrayRange, -range.topLeft.row, -range.topLeft.col), cell->formula});
                } else if (cell->hasFormula() && cell->arrayRange.isValid()) {
                    cc.formula.clear();
                }
            }
            if (const qint32 id = sheet.styleIdAt(addr); id != 0) {
                if (const CellStyle *style = book.style(id)) {
                    cc.style = *style;
                }
            }
            if (const CellComment *comment = sheet.commentAt(addr)) {
                cc.comment = *comment;
            }
            if (const Hyperlink *link = sheet.hyperlinkAt(addr)) {
                Hyperlink one = *link;
                one.range = {addr, addr};
                cc.link = one;
            }
            clip.cells.append(cc);
        }
    }
    for (qint32 col = range.topLeft.col; col <= range.bottomRight.col; ++col) {
        clip.colWidths.append(sheet.columnWidths().value(col, 0));
    }
    for (qint32 row = range.topLeft.row; row <= range.bottomRight.row; ++row) {
        clip.rowHeights.append(sheet.rowHeights().value(row, 0));
    }
    for (const CellRange &merge : sheet.merges()) {
        if (rangeContains(range, merge)) {
            clip.merges.append(translatedRange(merge, -range.topLeft.row, -range.topLeft.col));
        }
    }
    clip.threads = clipThreads(sheet.threadedComments(), range);
    clip.validations = clipValidations(sheet.validations(), range);
    clip.condFormats = clipCondFormats(sheet.condFormats(), range);
    return clip;
}

ClipBlock subClip(const ClipBlock &clip, qint32 row0, qint32 col0, qint32 rows, qint32 cols)
{
    ClipBlock out;
    if (clip.isEmpty() || row0 < 0 || col0 < 0 || rows <= 0 || cols <= 0 || row0 + rows > clip.rows || col0 + cols > clip.cols) {
        return out;
    }
    out.documentId = clip.documentId;
    out.sheetName = clip.sheetName;
    out.rows = rows;
    out.cols = cols;
    out.shape = clip.shape;
    out.formatsKnown = clip.formatsKnown;
    out.cut = clip.cut;
    if (clip.source.isValid()) {
        out.source = {clip.sourceCell(row0,col0),clip.sourceCell(row0+rows-1,col0+cols-1)};
        if (!clip.sourceRows.isEmpty()) out.sourceRows = clip.sourceRows.mid(row0,rows);
        if (!clip.sourceCols.isEmpty()) out.sourceCols = clip.sourceCols.mid(col0,cols);
    }
    for (qint32 r = 0; r < rows; ++r) {
        for (qint32 c = 0; c < cols; ++c) {
            out.cells.append(clip.at(row0 + r, col0 + c));
        }
    }
    for (qint32 c = 0; c < cols; ++c) {
        out.colWidths.append(col0 + c < clip.colWidths.size() ? clip.colWidths.at(col0 + c) : 0);
    }
    for (qint32 r = 0; r < rows; ++r) {
        out.rowHeights.append(row0 + r < clip.rowHeights.size() ? clip.rowHeights.at(row0 + r) : 0);
    }
    const CellRange window{{row0, col0}, {row0 + rows - 1, col0 + cols - 1}};
    for (const CellRange &merge : clip.merges) {
        if (rangeContains(window, merge)) {
            out.merges.append(translatedRange(merge, -row0, -col0));
        }
    }
    for (const ClipArray &array : clip.arrays) {
        if (rangeContains(window, array.block)) {
            out.arrays.append(ClipArray{translatedRange(array.block, -row0, -col0), array.formula});
        }
    }
    out.threads = clipThreads(clip.threads, window);
    // Rules: the part of each inside the window, its formulas anchored there.
    for (const ValidationRule &rule : clip.validations) {
        if (const std::optional<CellRange> part = intersectRanges(rule.range, window)) {
            ValidationRule copy = rule;
            copy.range = translatedRange(*part, -row0, -col0);
            const qint32 dr = part->topLeft.row - rule.range.topLeft.row;
            const qint32 dc = part->topLeft.col - rule.range.topLeft.col;
            copy.formula1 = reanchored(rule.formula1, rule.ast1, dr, dc);
            copy.formula2 = reanchored(rule.formula2, rule.ast2, dr, dc);
            copy.ast1 = copy.formula1.isEmpty() ? NodePtr() : parseFormula(copy.formula1).root;
            copy.ast2 = copy.formula2.isEmpty() ? NodePtr() : parseFormula(copy.formula2).root;
            out.validations.append(copy);
        }
    }
    for (const CondFormatRule &rule : clip.condFormats) {
        if (const std::optional<CellRange> part = intersectRanges(rule.range, window)) {
            CondFormatRule copy = rule;
            copy.range = translatedRange(*part, -row0, -col0);
            const qint32 dr = part->topLeft.row - rule.range.topLeft.row;
            const qint32 dc = part->topLeft.col - rule.range.topLeft.col;
            copy.formula = reanchored(rule.formula, rule.ast, dr, dc);
            copy.formula2 = reanchored(rule.formula2, rule.ast2, dr, dc);
            copy.ast = copy.formula.isEmpty() ? NodePtr() : parseFormula(copy.formula).root;
            copy.ast2 = copy.formula2.isEmpty() ? NodePtr() : parseFormula(copy.formula2).root;
            for (CfThreshold &threshold : copy.thresholds) {
                if (threshold.type == CfThreshold::Type::Formula) {
                    threshold.value = reanchored(threshold.value, nullptr, dr, dc);
                }
            }
            out.condFormats.append(copy);
        }
    }
    return out;
}

namespace {

// Tab-separated fields, quoted ones ("a ""b""", holding tabs and line breaks)
// as Excel writes them; a trailing line break ends the last row, not a new one.
QList<QStringList> parseDelimited(const QString &text)
{
    QList<QStringList> rows;
    QStringList row;
    QString field;
    bool quoted = false;
    bool atStart = true; // at the first character of a field
    qsizetype i = 0;
    const qsizetype size = text.size();
    const auto endField = [&] {
        row.append(field);
        field.clear();
        atStart = true;
    };
    const auto endRow = [&] {
        endField();
        rows.append(row);
        row.clear();
    };
    while (i < size) {
        const QChar c = text.at(i);
        if (quoted) {
            if (c == QLatin1Char('"')) {
                if (i + 1 < size && text.at(i + 1) == QLatin1Char('"')) {
                    field.append(QLatin1Char('"'));
                    i += 2;
                    continue;
                }
                quoted = false;
                ++i;
                continue;
            }
            field.append(c);
            ++i;
            continue;
        }
        if (c == QLatin1Char('"') && atStart) {
            quoted = true;
            atStart = false;
            ++i;
            continue;
        }
        if (c == QLatin1Char('\t')) {
            endField();
        } else if (c == QLatin1Char('\n')) {
            endRow();
        } else if (c == QLatin1Char('\r')) {
            // CRLF: the line feed ends the row; a lone CR is data.
            if (!(i + 1 < size && text.at(i + 1) == QLatin1Char('\n'))) {
                field.append(c);
                atStart = false;
            }
        } else {
            field.append(c);
            atStart = false;
        }
        ++i;
    }
    if (!field.isEmpty() || !row.isEmpty()) {
        endRow();
    }
    return rows;
}

} // namespace

ClipBlock clipFromText(const QString &text)
{
    ClipBlock clip;
    const QList<QStringList> rows = parseDelimited(text);
    qint32 width = 0;
    for (const QStringList &row : rows) {
        width = qMax(width, qint32(row.size()));
    }
    if (rows.isEmpty() || width == 0) {
        return clip;
    }
    clip.rows = qint32(rows.size());
    clip.cols = width;
    clip.formatsKnown = false;
    for (const QStringList &row : rows) {
        for (qint32 col = 0; col < width; ++col) {
            ClipCell cc;
            const QString field = col < row.size() ? row.at(col) : QString();
            if (!field.isEmpty()) {
                cc.present = true;
                cc.text = field;
                if (field.startsWith(QLatin1Char('=')) && field.size() > 1) {
                    cc.formula = field.mid(1);
                    cc.dynamicArray = true;
                } else {
                    cc.value = Workbook::inputValue(field);
                }
            }
            clip.cells.append(cc);
        }
    }
    clip.colWidths = QList<qreal>(clip.cols, 0);
    clip.rowHeights = QList<qreal>(clip.rows, 0);
    return clip;
}

QString clipToText(const ClipBlock &clip)
{
    QStringList lines;
    for (qint32 row = 0; row < clip.rows; ++row) {
        QStringList fields;
        for (qint32 col = 0; col < clip.cols; ++col) {
            QString field = clip.at(row, col).text;
            if (field.contains(QLatin1Char('\t')) || field.contains(QLatin1Char('\n')) || field.contains(QLatin1Char('\r'))
                || field.contains(QLatin1Char('"'))) {
                field = QLatin1Char('"') + QString(field).replace(QLatin1Char('"'), QStringLiteral("\"\"")) + QLatin1Char('"');
            }
            fields.append(field);
        }
        lines.append(fields.join(QLatin1Char('\t')));
    }
    return lines.join(QLatin1Char('\n'));
}

} // namespace QindaOffice::CalcTransfer
