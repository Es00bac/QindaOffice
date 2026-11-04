// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetDocument's AutoFill, Fill menu and Edit ▸ Fill ▸ Series (M106,
// D-123). A fill is a COPY of the source over the cells dragged across (the
// paste machinery of calc_paste.h, formulas moved as a copy moves them) with
// the series values of fill_series.h written over it; Fill Formatting Only
// and Fill Without Formatting are the copy with only formats or only
// contents. Each is ONE undo step; a refusal leaves the sheet as it was.

#include "spreadsheet_document.h"

#include "calc_clip_block.h"
#include "calc_custom_lists.h"
#include "calc_paste.h"
#include "calc_undo.h"

#include "range_math.h"
#include "sheet.h"

#include <QFont>
#include <QFontMetricsF>
#include <QRegularExpression>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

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

FillOutcome SpreadsheetDocument::autoFill(const FillRequest &request)
{
    FillOutcome first;
    bool got = false;
    if (replayOnGroup([&] {
            const FillOutcome here = autoFill(request);
            if (!got) {
                first = here;
                got = true;
            }
        }, tr("Fill"))) {
        return first; // filled on every grouped sheet (M106); the sheet on show answers
    }
    FillOutcome out;
    const CellRange &s = request.source;
    const CellRange &e = request.extended;
    if (!s.isValid() || !e.isValid() || !rangeContains(e, s)) {
        out.refusal = tr("There is nothing to fill.");
        return out;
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
        out.refusal = tr("There is nothing to fill.");
        return out;
    }
    if (refuseCellEdit(e)) {
        return out;
    }
    const bool vertical = direction == FillDirection::Down || direction == FillDirection::Up;
    const bool forward = direction == FillDirection::Down || direction == FillDirection::Right;
    const qint32 h = s.bottomRight.row - s.topLeft.row + 1;
    const qint32 w = s.bottomRight.col - s.topLeft.col + 1;
    const qint32 unit = vertical ? h : w;
    const qint32 count = vertical ? (e.bottomRight.row - e.topLeft.row + 1) - h : (e.bottomRight.col - e.topLeft.col + 1) - w;
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);

    // The copy: the source over the cells dragged across, one tile at a time,
    // the last one cut short (the first rows of it going down, the last going up).
    const ClipBlock clip = captureClip(*this, s);
    PasteOptions copy;
    copy.what = request.formatsOnly ? PasteWhat::Formats : request.withoutFormats ? PasteWhat::Formulas : PasteWhat::All;
    const qint32 whole = count / unit;
    const qint32 rest = count % unit;
    const auto paste = [&](const CellAddr &origin, const ClipBlock &piece) {
        return pasteClipInto(m_workbook, m_activeSheet, {origin, origin}, piece, copy, ClipBlock::idOf(this));
    };
    bool ok = true;
    QString why;
    for (qint32 k = 0; k < whole && ok; ++k) {
        const CellAddr origin = direction == FillDirection::Down ? CellAddr{s.bottomRight.row + 1 + k * h, s.topLeft.col}
            : direction == FillDirection::Up                   ? CellAddr{s.topLeft.row - (k + 1) * h, s.topLeft.col}
            : direction == FillDirection::Right                ? CellAddr{s.topLeft.row, s.bottomRight.col + 1 + k * w}
                                                               : CellAddr{s.topLeft.row, s.topLeft.col - (k + 1) * w};
        const PasteOutcome result = paste(origin, clip);
        ok = result.ok;
        why = result.refusal;
    }
    if (ok && rest > 0) {
        const ClipBlock piece = vertical ? subClip(clip, forward ? 0 : h - rest, 0, rest, w) : subClip(clip, 0, forward ? 0 : w - rest, h, rest);
        const CellAddr origin = direction == FillDirection::Down ? CellAddr{s.bottomRight.row + 1 + whole * h, s.topLeft.col}
            : direction == FillDirection::Up                   ? CellAddr{e.topLeft.row, s.topLeft.col}
            : direction == FillDirection::Right                ? CellAddr{s.topLeft.row, s.bottomRight.col + 1 + whole * w}
                                                               : CellAddr{s.topLeft.row, e.topLeft.col};
        const PasteOutcome result = paste(origin, piece);
        ok = result.ok;
        why = result.refusal;
    }
    if (!ok) {
        restoreSnapshot(&m_workbook, before); // a refusal in a later tile leaves nothing behind
        out.refusal = why;
        emit editRefused(why);
        return out;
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
                formulas = formulas || isFormulaAt(m_workbook, m_activeSheet, at);
                sources.append(sourceAt(m_workbook, m_activeSheet, at));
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
            for (qsizetype i = 0; i < values.size(); ++i) {
                const CellAddr at = direction == FillDirection::Down ? along(s, true, line, h + qint32(i))
                    : direction == FillDirection::Up                 ? along(s, true, line, -1 - qint32(i))
                    : direction == FillDirection::Right              ? along(s, false, line, w + qint32(i))
                                                                     : along(s, false, line, -1 - qint32(i));
                m_workbook.setCellValue(m_activeSheet, at, values.at(i));
            }
        }
    }
    pushUndo(before, tr("Fill"));
    setDirty(true);
    emit contentChanged();
    out.ok = true;
    out.filled = e;
    out.direction = direction;
    return out;
}

FillOutcome SpreadsheetDocument::fillDirection(const CellRange &range, FillDirection direction)
{
    FillOutcome first;
    bool got = false;
    if (replayOnGroup([&] {
            const FillOutcome here = fillDirection(range, direction);
            if (!got) {
                first = here;
                got = true;
            }
        }, tr("Fill"))) {
        return first;
    }
    FillOutcome out;
    if (!range.isValid()) {
        return out;
    }
    const qint32 rows = range.bottomRight.row - range.topLeft.row + 1;
    const qint32 cols = range.bottomRight.col - range.topLeft.col + 1;
    FillRequest request;
    request.kind = FillKind::Copy;
    request.extended = range;
    switch (direction) {
    case FillDirection::Down:
        if (rows == 1 && range.topLeft.row == 0) {
            out.refusal = tr("There is no cell above to fill from.");
            return out;
        }
        request.source = rows == 1 ? CellRange{{range.topLeft.row - 1, range.topLeft.col}, {range.topLeft.row - 1, range.bottomRight.col}}
                                   : CellRange{range.topLeft, {range.topLeft.row, range.bottomRight.col}};
        request.extended.topLeft = request.source.topLeft;
        break;
    case FillDirection::Up:
        if (rows == 1 && range.bottomRight.row + 1 >= Sheet::kMaxRows) {
            return out;
        }
        request.source = rows == 1 ? CellRange{{range.bottomRight.row + 1, range.topLeft.col}, {range.bottomRight.row + 1, range.bottomRight.col}}
                                   : CellRange{{range.bottomRight.row, range.topLeft.col}, range.bottomRight};
        request.extended.bottomRight = request.source.bottomRight;
        break;
    case FillDirection::Right:
        if (cols == 1 && range.topLeft.col == 0) {
            out.refusal = tr("There is no cell to the left to fill from.");
            return out;
        }
        request.source = cols == 1 ? CellRange{{range.topLeft.row, range.topLeft.col - 1}, {range.bottomRight.row, range.topLeft.col - 1}}
                                   : CellRange{range.topLeft, {range.bottomRight.row, range.topLeft.col}};
        request.extended.topLeft = request.source.topLeft;
        break;
    case FillDirection::Left:
        if (cols == 1 && range.bottomRight.col + 1 >= Sheet::kMaxCols) {
            return out;
        }
        request.source = cols == 1 ? CellRange{{range.topLeft.row, range.bottomRight.col + 1}, {range.bottomRight.row, range.bottomRight.col + 1}}
                                   : CellRange{{range.topLeft.row, range.bottomRight.col}, range.bottomRight};
        request.extended.bottomRight = request.source.bottomRight;
        break;
    }
    return autoFill(request);
}

FillOutcome SpreadsheetDocument::fillSeries(const CellRange &selection, const SeriesSpec &spec, bool byRows)
{
    FillOutcome first;
    bool got = false;
    if (replayOnGroup([&] {
            const FillOutcome here = fillSeries(selection, spec, byRows);
            if (!got) {
                first = here;
                got = true;
            }
        }, tr("Fill series"))) {
        return first;
    }
    FillOutcome out;
    if (!selection.isValid()) {
        return out;
    }
    const CustomLists &lists = CalcCustomLists::instance().lists();
    const qint32 rows = selection.bottomRight.row - selection.topLeft.row + 1;
    const qint32 cols = selection.bottomRight.col - selection.topLeft.col + 1;
    const bool single = selection.cellCount() == 1;
    if (single && !spec.stop.has_value()) {
        out.refusal = tr("Give a Stop value to make a series from one cell.");
        return out;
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
            const FillSource item = sourceAt(m_workbook, m_activeSheet, lineStart(line, i));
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
        out.refusal = tr("The series needs a number or a date in the first cell, and a step that reaches the Stop value.");
        return out;
    }
    CellRange area = selection;
    if (single) {
        (byRows ? area.bottomRight.col : area.bottomRight.row) = (byRows ? area.topLeft.col : area.topLeft.row) + longest - 1;
    }
    if (area.bottomRight.row >= Sheet::kMaxRows || area.bottomRight.col >= Sheet::kMaxCols) {
        out.refusal = tr("The series would run past the end of the sheet.");
        return out;
    }
    if (refuseCellEdit(area)) {
        return out;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    Sheet &sheet = m_workbook.sheetAt(m_activeSheet);
    for (const Line &line : std::as_const(results)) {
        const qint32 firstStyle = sheet.styleIdAt(lineStart(line.index, 0));
        for (qsizetype i = 0; i < line.values.size(); ++i) {
            const CellAddr at = lineStart(line.index, line.given + qint32(i));
            m_workbook.setCellValue(m_activeSheet, at, line.values.at(i));
            sheet.setStyleIdAt(at, firstStyle);
        }
    }
    pushUndo(before, tr("Fill series"));
    setDirty(true);
    emit contentChanged();
    out.ok = true;
    out.filled = area;
    out.direction = byRows ? FillDirection::Right : FillDirection::Down;
    return out;
}

bool SpreadsheetDocument::justifyCells(const CellRange &range)
{
    if (!range.isValid()) {
        return false;
    }
    bool first = false;
    bool got = false;
    if (replayOnGroup([&] {
            const bool here = justifyCells(range);
            if (!got) {
                first = here;
                got = true;
            }
        }, tr("Justify"))) {
        return first;
    }
    if (refuseCellEdit(range)) {
        return false;
    }
    // The text of the cells (the first column of the selection, top to bottom),
    // words laid out in lines no wider than the selection, written down the same column.
    const qint32 col = range.topLeft.col;
    QStringList words;
    for (qint32 row = range.topLeft.row; row <= range.bottomRight.row; ++row) {
        const Cell *cell = m_workbook.sheetAt(m_activeSheet).cellAt({row, col});
        if (cell != nullptr && isText(cell->value)) {
            words += toText(cell->value).split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        }
    }
    if (words.isEmpty()) {
        emit editRefused(tr("Justify works on text: select cells that hold some."));
        return false;
    }
    qreal width = 0;
    for (qint32 c = range.topLeft.col; c <= range.bottomRight.col; ++c) {
        width += m_workbook.sheetAt(m_activeSheet).columnWidth(c);
    }
    const CellStyle *style = m_workbook.style(m_workbook.sheetAt(m_activeSheet).styleIdAt(range.topLeft));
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
    const CellRange area{range.topLeft, {qMax(range.bottomRight.row, range.topLeft.row + qint32(lines.size()) - 1), col}};
    if (area.bottomRight.row >= Sheet::kMaxRows) {
        emit editRefused(tr("The text would run past the end of the sheet."));
        return false;
    }
    for (qint32 row = range.bottomRight.row + 1; row <= area.bottomRight.row; ++row) {
        const Cell *cell = m_workbook.sheetAt(m_activeSheet).cellAt({row, col});
        if (cell != nullptr && !isBlank(cell->value)) {
            emit editRefused(tr("Text will extend below the selected range, and there is data there."));
            return false;
        }
    }
    if (refuseCellEdit(area)) {
        return false;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    for (qint32 row = range.topLeft.row; row <= area.bottomRight.row; ++row) {
        const qsizetype i = row - range.topLeft.row;
        if (i < lines.size()) {
            m_workbook.setCellValue(m_activeSheet, {row, col}, Value(lines.at(i)));
        } else {
            m_workbook.sheetAt(m_activeSheet).clearCell({row, col});
        }
    }
    m_workbook.recalcAll();
    pushUndo(before, tr("Justify"));
    setDirty(true);
    emit contentChanged();
    return true;
}

} // namespace QindaOffice::Apps::QindaCalc
