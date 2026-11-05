// SPDX-License-Identifier: GPL-3.0-or-later
// Live chart sources use the same defined-name/table/array evaluator as cells.
// The returned resolver borrows its Workbook; painting and saving keep it alive.
#include "chart_data.h"
#include "chart_resolver.h"
#include "chart_resolver_host.h"
#include "number_format.h"
#include "parser.h"
#include "eval.h"
#include "formula_names.h"
#include <cmath>
namespace QindaOffice::Calc {
namespace {

// Every plain reference of a formula (a union gives several), in order.
void collectRefs(const NodePtr &node, const Workbook &book, qint32 owner, QList<RangeRef> *out, bool *ok, int depth = 0)
{
    if (!node || depth > 64) {
        *ok = false;
        return;
    }
    if (node->kind == Node::Kind::Ref) {
        auto ref = node->ref;
        if (ref.sheet.isEmpty() && owner >= 0 && owner < book.sheetCount()) ref.sheet = quotedSheetName(book.sheetName(owner));
        out->append(ref);
    } else if (node->kind == Node::Kind::Binary && node->op == Op::Union) {
        collectRefs(node->left, book, owner, out, ok, depth + 1);
        collectRefs(node->right, book, owner, out, ok, depth + 1);
    } else if (node->kind == Node::Kind::Name) {
        QString name = node->text;
        if (const auto local = splitLocalName(name)) { owner = book.sheetIndex(local->sheet); name = local->name; }
        if (owner < 0 || owner >= book.sheetCount()) { *ok = false; return; }
        if (const auto body = book.nameFormula(name, owner)) collectRefs(body, book, owner, out, ok, depth + 1);
        else if (const auto ref = book.namedRange(name)) collectRefs(Node::makeRef(*ref), book, owner, out, ok, depth + 1);
        else *ok = false;
    } else {
        *ok = false;
    }
}

void appendValue(Chart::CellData &data, const Value &value, const QString &text)
{
    double number = Chart::kNaN;
    if (const auto *n = std::get_if<double>(&value)) number = *n;
    else if (const auto *b = std::get_if<bool>(&value)) number = *b ? 1.0 : 0.0;
    else if (std::holds_alternative<QString>(value)) { data.allNumbers = false; number = 0; }
    else if (std::holds_alternative<Err>(value)) data.allNumbers = false;
    if (text.isEmpty() && number == 0) number = Chart::kNaN;
    data.numbers.append(number); data.rawNumbers.append(std::holds_alternative<double>(value) ? std::get<double>(value) : Chart::kNaN);
}
Chart::CellData arrayData(const ArrayValue &array)
{
    Chart::CellData data; data.allNumbers = true; data.isSingleCell = array.isSingleCell();
    const bool vertical = array.rows >= array.cols;
    const int levels = vertical ? array.cols : array.rows, count = vertical ? array.rows : array.cols;
    for (int i = 0; i < levels - 1; ++i) data.outer.append(QStringList());
    const auto cell = [&](int row, int col) { return array.cells.value(row * array.cols + col); };
    const auto text = [](const Value &v) { return isBlank(v) ? QString() : formatWithCode(v, QStringLiteral("General")).text; };
    for (int i = 0; i < count; ++i) {
        const auto v = cell(vertical ? i : levels - 1, vertical ? levels - 1 : i); const auto label = text(v);
        data.texts.append(label); appendValue(data, v, label);
        for (int level = 0; level < levels - 1; ++level)
            data.outer[levels - 2 - level].append(text(cell(vertical ? i : level, vertical ? level : i)));
    }
    return data;
}

qint32 sourceSheet(const Workbook &book, const RangeRef &ref, qint32 owner)
{
    if (ref.isSpan()) return -1;
    if (ref.isExternal()) return ref.book > 0 ? book.externalSheetId(ref.book, unquotedSheetName(ref.sheet)) : -1;
    return ref.sheet.isEmpty() ? owner : book.sheetIndex(unquotedSheetName(ref.sheet));
}

QString displayText(const Workbook &book, qint32 sheet, const CellAddr &at, const Value &value, QString *format)
{
    const qint32 id = sheet >= 0 && sheet < book.sheetCount() ? book.sheetAt(sheet).styleIdAt(at) : -1;
    const CellStyle *style = id >= 0 ? book.style(id) : nullptr;
    const QString code = style != nullptr ? style->numberFormat : QStringLiteral("General");
    if (format != nullptr && format->isEmpty()) {
        *format = code == u"General" ? QString() : code;
    }
    if (isBlank(value)) {
        return {};
    }
    return formatWithCode(value, code).text;
}

bool sourceFor(const Workbook &book, const QString &formula, qint32 ownerSheet,
               QList<RangeRef> &refs, std::optional<ArrayValue> &values)
{
    const ParseResult parsed = parseFormula(formula);
    if (!parsed.root || !parsed.error.isEmpty() || ChartSource::randomExpression(parsed.root) || ownerSheet < 0 || ownerSheet >= book.sheetCount()) return false;
    bool ok = true;
    collectRefs(parsed.root, book, ownerSheet, &refs, &ok);
    if (!ok || refs.isEmpty()) {
        refs.clear();
        const ChartSource::Host host(book);
        EvalContext context; context.host = &host; context.sheet = ownerSheet; context.mode = ArrayMode::Dynamic;
        const Arg resolved = evalArg(parsed.root, context);
        if (const auto *range = std::get_if<RangeView>(&resolved)) {
            const bool external = range->sheet >= kExternalSheetBase;
            if (range->sheet < 0 || (!external && range->sheet >= book.sheetCount())) return false;
            const QString name = external ? book.externalSheetName(range->sheet) : book.sheetName(range->sheet);
            if (range->sheet < 0 || name.isEmpty()) return false;
            for (qsizetype i = 0; i < range->areaCount(); ++i) {
                RangeRef ref; ref.sheet = quotedSheetName(name); ref.range = range->area(i).range;
                if (external) ref.book = (range->sheet - kExternalSheetBase) / kExternalSheetsPerBook + 1;
                refs.append(ref);
            }
        } else if (const auto *array = std::get_if<ArrayValue>(&resolved)) {
            if (array->rows <= 0 || array->cols <= 0 || qint64(array->rows) * array->cols > 2000000) return false;
            values = *array; return true;
        } else if (const auto *value = std::get_if<Value>(&resolved)) {
            if (std::holds_alternative<Err>(*value)) return false;
            ArrayValue one; one.rows = one.cols = 1; one.cells.append(*value); values = one; return true;
        } else return false;
    }
    qint64 count = 0;
    for (const auto &ref : refs) {
        const int sheet = sourceSheet(book, ref, ownerSheet);
        if (sheet < 0 || !ref.range.isValid()
            || ref.range.bottomRight.row >= Sheet::kMaxRows || ref.range.bottomRight.col >= Sheet::kMaxCols) return false;
        count += qint64(ref.range.bottomRight.row - ref.range.topLeft.row + 1) * (ref.range.bottomRight.col - ref.range.topLeft.col + 1);
        if (count > 2000000) return false;
    }
    return !refs.isEmpty();
}

} // namespace

Chart::Resolver chartResolver(const Workbook &book) { return chartResolver(book, 0); }
bool chartSourceAvailable(const Workbook &book, const QString &formula, qint32 ownerSheet)
{
    QList<RangeRef> refs; std::optional<ArrayValue> values; return sourceFor(book, formula, ownerSheet, refs, values);
}
Chart::Resolver chartResolver(const Workbook &book, qint32 ownerSheet)
{
    return [&book, ownerSheet](const QString &formula, bool visibleOnly, Chart::CellData *out) -> bool {
        if (!out) return false;
        QList<RangeRef> refs; std::optional<ArrayValue> values;
        if (!sourceFor(book, formula, ownerSheet, refs, values)) return false;
        if (values) { *out = arrayData(*values); return true; }
        Chart::CellData data;
        data.allNumbers = true;
        bool firstArea = true; qint64 cellsVisited = 0;
        for (const RangeRef &ref : refs) {
            const qint32 sheet = sourceSheet(book, ref, ownerSheet);
            if (sheet < 0 || !ref.range.isValid()) {
                return false;
            }
            const Sheet *s = sheet < book.sheetCount() ? &book.sheetAt(sheet) : nullptr;
            const auto filtered = visibleOnly && s ? s->filteredOutRows() : QSet<qint32>();
            const CellRange &r = ref.range;
            const qint32 rows = r.bottomRight.row - r.topLeft.row + 1;
            const qint32 cols = r.bottomRight.col - r.topLeft.col + 1;
            cellsVisited += qint64(rows) * cols;
            if (cellsVisited > 2000000) {
                return false;
            }
            // A multi-line category range reads as levels: the last column
            // (row) of a vertical (horizontal) range is the innermost.
            const bool vertical = rows >= cols;
            const qint32 innerCols = vertical ? 1 : cols;
            const qint32 innerRows = vertical ? rows : 1;
            const qint32 levels = vertical ? cols : rows;
            QList<QStringList> outer;
            for (qint32 level = 0; level < levels - 1; ++level) {
                outer.append(QStringList());
            }
            QStringList texts;
            for (qint32 a = 0; a < (vertical ? innerRows : innerCols); ++a) {
                // One point of the innermost level at position a.
                const qint32 row = r.topLeft.row + (vertical ? a : levels - 1);
                const qint32 col = r.topLeft.col + (vertical ? levels - 1 : a);
                if (visibleOnly && s && (s->isRowHidden(row) || filtered.contains(row) || s->isColumnHidden(col))) {
                    continue;
                }
                const CellAddr at{row, col};
                const Value v = book.cellValue(sheet, row, col);
                QString format;
                texts.append(displayText(book, sheet, at, v, firstArea && data.formatCode.isEmpty() ? &format : nullptr));
                if (firstArea && data.formatCode.isEmpty() && !format.isEmpty()) {
                    data.formatCode = format;
                }
                appendValue(data, v, texts.last());
                for (qint32 level = 0; level < levels - 1; ++level) {
                    const qint32 orow = r.topLeft.row + (vertical ? a : level);
                    const qint32 ocol = r.topLeft.col + (vertical ? level : a);
                    outer[level].append(displayText(book, sheet, {orow, ocol}, book.cellValue(sheet, orow, ocol), nullptr));
                }
            }
            if (!firstArea && !data.outer.isEmpty()) {
                outer.clear();
            }
            if (firstArea) {
                // Nearest level first: the column next to the innermost one.
                QList<QStringList> nearestFirst;
                for (qsizetype i = outer.size() - 1; i >= 0; --i) {
                    nearestFirst.append(outer.at(i));
                }
                data.outer = nearestFirst;
            }
            data.texts += texts;
            firstArea = false;
            data.isSingleCell = refs.size() == 1 && rows == 1 && cols == 1;
        }
        // A blank cell is no number: a gap (or a zero, as the chart says).
        for (qsizetype i = 0; i < data.numbers.size() && i < data.texts.size(); ++i) {
            if (data.texts.at(i).isEmpty() && std::isfinite(data.numbers.at(i)) && data.numbers.at(i) == 0.0) {
                data.numbers[i] = Chart::kNaN;
            }
        }
        *out = data;
        return true;
    };
}


} // namespace QindaOffice::Calc
