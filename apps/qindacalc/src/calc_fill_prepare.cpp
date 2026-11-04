// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_fill_prepare.h"
#include "calc_custom_lists.h"
#include "range_math.h"
#include <QCoreApplication>
#include <QFont>
#include <QFontMetricsF>
#include <QRegularExpression>
namespace QindaOffice::Apps::QindaCalc
{
using namespace CalcEng;
using namespace CalcTransfer;
namespace
{
QString tr(const char *text) { return QCoreApplication::translate("SpreadsheetDocument", text); }
bool validArea(const CellRange &area)
{
    return area.isValid() && area.bottomRight.row < Sheet::kMaxRows && area.bottomRight.col < Sheet::kMaxCols;
}
} // namespace
namespace
{

FillSource sourceAt(const Workbook &book, qint32 sheet, const CellAddr &addr)
{
    FillSource source;
    const Sheet &s = book.sheetAt(sheet);
    if (const Cell *cell = s.cellAt(addr)) {
        source.value = cell->value;
    }
    if (const qint32 id = s.styleIdAt(addr); id != 0) {
        if (const CellStyle *style = book.style(id)) {
            source.formatCode = style->numberFormat;
        }
    }
    source.kind = numberKindOf(source.formatCode);
    return source;
}

bool isFormulaAt(const Workbook &book, qint32 sheet, const CellAddr &addr)
{
    const Cell *cell = book.sheetAt(sheet).cellAt(addr);
    return cell != nullptr && cell->hasFormula();
}

// The cell `i` along line `line` of a block (a column when `vertical`).
CellAddr along(const CellRange &block, bool vertical, qint32 line, qint32 i)
{
    return vertical ? CellAddr{block.topLeft.row + i, block.topLeft.col + line}
                    : CellAddr{block.topLeft.row + line, block.topLeft.col + i};
}

} // namespace

CellRange FillValues::range() const
{
    const CellAddr end{origin.row + rowStep * qint32(values.size() - 1),
                       origin.col + columnStep * qint32(values.size() - 1)};
    return {{qMin(origin.row, end.row), qMin(origin.col, end.col)},
            {qMax(origin.row, end.row), qMax(origin.col, end.col)}};
}
std::optional<PreparedFill> prepareAutoFill(const Workbook &book, qint32 index, const FillRequest &request,
                                            const QString &documentId, QString *error)
{
    const auto fail = [error](const QString &why) -> std::optional<PreparedFill> {
        *error = why;
        return std::nullopt;
    };
    PreparedFill result;
    const CellRange &s = request.source;
    const CellRange &e = request.extended;
    if (!validArea(s) || !validArea(e) || !rangeContains(e, s)) {
        return fail(tr("There is nothing to fill."));
    }
    const bool sameCols = e.topLeft.col == s.topLeft.col && e.bottomRight.col == s.bottomRight.col;
    const bool sameRows = e.topLeft.row == s.topLeft.row && e.bottomRight.row == s.bottomRight.row;
    FillDirection direction = FillDirection::Down;
    if (sameCols && e.topLeft.row == s.topLeft.row && e.bottomRight.row > s.bottomRight.row) {
        direction = FillDirection::Down;
    } else if (sameCols && e.bottomRight.row == s.bottomRight.row && e.topLeft.row < s.topLeft.row) {
        direction = FillDirection::Up;
    } else if (sameRows && e.topLeft.col == s.topLeft.col && e.bottomRight.col > s.bottomRight.col) {
        direction = FillDirection::Right;
    } else if (sameRows && e.bottomRight.col == s.bottomRight.col && e.topLeft.col < s.topLeft.col) {
        direction = FillDirection::Left;
    } else {
        return fail(tr("There is nothing to fill."));
    }
    const bool vertical = direction == FillDirection::Down || direction == FillDirection::Up;
    const bool forward = direction == FillDirection::Down || direction == FillDirection::Right;
    const qint32 h = s.bottomRight.row - s.topLeft.row + 1;
    const qint32 w = s.bottomRight.col - s.topLeft.col + 1;
    const qint32 unit = vertical ? h : w;
    const qint32 count =
        vertical ? (e.bottomRight.row - e.topLeft.row + 1) - h : (e.bottomRight.col - e.topLeft.col + 1) - w;
    const auto clip = captureClip(book, index, s, ClipShape::Cells, documentId);
    if (clip.isEmpty())
        return fail(tr("There is nothing to fill, or the source exceeds the supported clipboard size."));
    PasteOptions copy;
    copy.what = request.formatsOnly      ? PasteWhat::Formats
                : request.withoutFormats ? PasteWhat::Formulas
                                         : PasteWhat::All;
    const qint32 whole = count / unit, rest = count % unit;
    // One repeated paste per bounded chunk, rather than one preparation per
    // source cell. A partial final tile stays a detached subClip of the source.
    const qint32 chunk = qMax<qint32>(1, qint32(4'000'000 / (qint64(h) * w)));
    for (qint32 k = 0; k < whole;) {
        const auto take = qMin(chunk, whole - k);
        const CellAddr origin =
            direction == FillDirection::Down    ? CellAddr{s.bottomRight.row + 1 + k * h, s.topLeft.col}
            : direction == FillDirection::Up    ? CellAddr{s.topLeft.row - (k + take) * h, s.topLeft.col}
            : direction == FillDirection::Right ? CellAddr{s.topLeft.row, s.bottomRight.col + 1 + k * w}
                                                : CellAddr{s.topLeft.row, s.topLeft.col - (k + take) * w};
        const CellRange target{
            origin, {origin.row + (vertical ? take * h : h) - 1, origin.col + (vertical ? w : take * w) - 1}};
        result.pastes.append({target, clip, copy});
        k += take;
    }
    if (rest > 0) {
        const auto piece = vertical ? subClip(clip, forward ? 0 : h - rest, 0, rest, w)
                                    : subClip(clip, 0, forward ? 0 : w - rest, h, rest);
        const CellAddr origin =
            direction == FillDirection::Down    ? CellAddr{s.bottomRight.row + 1 + whole * h, s.topLeft.col}
            : direction == FillDirection::Up    ? CellAddr{e.topLeft.row, s.topLeft.col}
            : direction == FillDirection::Right ? CellAddr{s.topLeft.row, s.bottomRight.col + 1 + whole * w}
                                                : CellAddr{s.topLeft.row, e.topLeft.col};
        result.pastes.append({{origin, origin}, piece, copy});
    }
    // The series: for every line of the source that continues, its values over the copy.
    if (!request.formatsOnly && request.kind != FillKind::Copy) {
        const CustomLists &lists = CalcCustomLists::instance().lists();
        const qint32 lines = vertical ? w : h;
        for (qint32 line = 0; line < lines; ++line) {
            QList<FillSource> sources;
            bool formulas = false;
            for (qint32 i = 0; i < unit; ++i) {
                const CellAddr at = along(s, vertical, line, i);
                formulas = formulas || isFormulaAt(book, index, at);
                sources.append(sourceAt(book, index, at));
            }
            if (formulas) {
                continue; // formulas are copied, never counted
            }
            const FillCapabilities caps = fillCapabilities(sources, lists);
            FillKind kind = request.kind;
            if (kind == FillKind::Auto && request.toggle) {
                kind = caps.autoIsSeries ? FillKind::Copy : FillKind::Series;
            }
            if (kind == FillKind::Copy || (kind == FillKind::Auto && !caps.autoIsSeries) || !caps.series) {
                continue;
            }
            const QList<Value> values = fillLine(sources, count, forward, kind, lists);
            if (!values.isEmpty()) {
                const CellAddr origin = direction == FillDirection::Down    ? along(s, true, line, h)
                                        : direction == FillDirection::Up    ? along(s, true, line, -1)
                                        : direction == FillDirection::Right ? along(s, false, line, w)
                                                                            : along(s, false, line, -1);
                result.values.append(
                    {origin, vertical ? (forward ? 1 : -1) : 0, vertical ? 0 : (forward ? 1 : -1), values, {}});
            }
        }
    }
    result.outcome = {true, {}, e, direction};
    return result;
}
std::optional<PreparedFill> prepareSeriesFill(const Workbook &book, qint32 index, const CellRange &selection,
                                              const SeriesSpec &spec, bool byRows, QString *error)
{
    const auto fail = [error](const QString &why) -> std::optional<PreparedFill> {
        *error = why;
        return std::nullopt;
    };
    PreparedFill result;
    if (!validArea(selection))
        return fail(tr("The series selection is outside the worksheet."));
    const CustomLists &lists = CalcCustomLists::instance().lists();
    const qint32 rows = selection.bottomRight.row - selection.topLeft.row + 1;
    const qint32 cols = selection.bottomRight.col - selection.topLeft.col + 1;
    const bool single = selection.cellCount() == 1;
    if (single && !spec.stop.has_value()) {
        return fail(tr("Give a Stop value to make a series from one cell."));
    }
    // One cell with a Stop value runs as far as it takes (bounded); else the selection.
    qint32 length = byRows ? cols : rows;
    if (single) {
        length = 100000;
    }
    const auto lineStart = [&](qint32 line, qint32 i) {
        return byRows ? CellAddr{selection.topLeft.row + line, selection.topLeft.col + i}
                      : CellAddr{selection.topLeft.row + i, selection.topLeft.col + line};
    };
    const qint32 lines = single ? 1 : (byRows ? rows : cols);
    struct Line {
        qint32 index;
        qint32 given;
        QList<Value> values;
    };
    QList<Line> results;
    qint32 longest = 0;
    for (qint32 line = 0; line < lines; ++line) {
        QList<FillSource> start;
        const qint32 probe = spec.trend ? qMin<qint32>(length, byRows ? cols : rows) : 1;
        for (qint32 i = 0; i < probe; ++i) {
            const FillSource item = sourceAt(book, index, lineStart(line, i));
            if (!isNumber(item.value) && !(spec.type == SeriesSpec::Type::AutoFill && !isBlank(item.value))) {
                break;
            }
            start.append(item);
        }
        if (start.isEmpty()) {
            continue;
        }
        const qint32 given = spec.trend ? qint32(start.size()) : 1;
        const QList<Value> values = seriesLine(start, length, spec, lists);
        if (values.isEmpty()) {
            continue;
        }
        results.append({line, given, values});
        longest = qMax<qint32>(longest, given + qint32(values.size()));
    }
    if (results.isEmpty()) {
        return fail(
            tr("The series needs a number or a date in the first cell, and a step that reaches the Stop value."));
    }
    CellRange area = selection;
    if (single) {
        (byRows ? area.bottomRight.col : area.bottomRight.row) =
            (byRows ? area.topLeft.col : area.topLeft.row) + longest - 1;
    }
    if (area.bottomRight.row >= Sheet::kMaxRows || area.bottomRight.col >= Sheet::kMaxCols) {
        return fail(tr("The series would run past the end of the sheet."));
    }
    for (const auto &line : results) {
        const auto start = lineStart(line.index, line.given);
        result.values.append({start, byRows ? 0 : 1, byRows ? 1 : 0, line.values,
                              book.sheetAt(index).styleIdAt(lineStart(line.index, 0))});
    }
    result.contentChecks.append(area);
    result.outcome = {true, {}, area, byRows ? FillDirection::Right : FillDirection::Down};
    return result;
}
std::optional<PreparedFill> prepareJustify(const Workbook &book, qint32 index, const CellRange &range, QString *error)
{
    const auto fail = [error](const QString &why) -> std::optional<PreparedFill> {
        *error = why;
        return std::nullopt;
    };
    if (!validArea(range))
        return fail(tr("The text selection is outside the worksheet."));
    PreparedFill result;
    // The text of the cells (the first column of the selection, top to bottom),
    // words laid out in lines no wider than the selection, written down the same column.
    const qint32 col = range.topLeft.col;
    QStringList words;
    for (qint32 row = range.topLeft.row; row <= range.bottomRight.row; ++row) {
        const Cell *cell = book.sheetAt(index).cellAt({row, col});
        if (cell != nullptr && isText(cell->value)) {
            words += toText(cell->value).split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        }
    }
    if (words.isEmpty()) {
        return fail(tr("Justify works on text: select cells that hold some."));
    }
    qreal width = 0;
    for (qint32 c = range.topLeft.col; c <= range.bottomRight.col; ++c) {
        width += book.sheetAt(index).columnWidth(c);
    }
    const CellStyle *style = book.style(book.sheetAt(index).styleIdAt(range.topLeft));
    QFont font(style != nullptr && !style->fontFamily.isEmpty() ? style->fontFamily : QStringLiteral("Sans Serif"));
    font.setPointSizeF(style != nullptr && style->fontSize > 0 ? style->fontSize : 10.0);
    const QFontMetricsF metrics(font);
    QStringList lines;
    QString line;
    for (const QString &word : std::as_const(words)) {
        const QString candidate = line.isEmpty() ? word : line + QLatin1Char(' ') + word;
        if (!line.isEmpty() && metrics.horizontalAdvance(candidate) > width - 6) {
            lines.append(line);
            line = word;
        } else {
            line = candidate;
        }
    }
    lines.append(line);
    const CellRange area{range.topLeft,
                         {qMax(range.bottomRight.row, range.topLeft.row + qint32(lines.size()) - 1), col}};
    if (area.bottomRight.row >= Sheet::kMaxRows) {
        return fail(tr("The text would run past the end of the sheet."));
    }
    for (qint32 row = range.bottomRight.row + 1; row <= area.bottomRight.row; ++row) {
        const Cell *cell = book.sheetAt(index).cellAt({row, col});
        if (cell != nullptr && !isBlank(cell->value)) {
            return fail(tr("Text will extend below the selected range, and there is data there."));
        }
    }
    QList<Value> values;
    for (qint32 row = range.topLeft.row; row <= area.bottomRight.row; ++row) {
        const auto at = row - range.topLeft.row;
        values.append(at < lines.size() ? Value(lines.at(at)) : Value());
    }
    result.values.append({range.topLeft, 1, 0, values, {}});
    result.contentChecks.append(area);
    result.outcome = {true, {}, area, FillDirection::Down};
    return result;
}
} // namespace QindaOffice::Apps::QindaCalc
