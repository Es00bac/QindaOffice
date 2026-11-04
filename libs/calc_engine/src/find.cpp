// SPDX-License-Identifier: GPL-3.0-or-later
#include "find.h"

#include "number_format.h"
#include "sheet.h"
#include "workbook.h"

#include <algorithm>

namespace QindaOffice::Calc {

bool FormatFilter::isEmpty() const
{
    return !numberFormat && !bold && !italic && !underline && !strikeout && !fontColor && !fillColor && !alignment && !wrap;
}

bool FormatFilter::matches(const CellStyle *style) const
{
    const CellStyle plain;
    const CellStyle &s = style != nullptr ? *style : plain;
    if (numberFormat && s.numberFormat.compare(*numberFormat, Qt::CaseInsensitive) != 0) {
        return false;
    }
    if (bold && s.bold != *bold) {
        return false;
    }
    if (italic && s.italic != *italic) {
        return false;
    }
    if (underline && bool(s.underline) != *underline) {
        return false;
    }
    if (strikeout && s.strikeout != *strikeout) {
        return false;
    }
    if (fontColor && !(s.fg.has_value() && s.fg->rgb() == *fontColor)) {
        return false;
    }
    if (fillColor && !(s.bg.has_value() && s.isSolidFill() && s.bg->rgb() == *fillColor)) {
        return false;
    }
    if (alignment && s.alignment != *alignment) {
        return false;
    }
    if (wrap && s.wrap != *wrap) {
        return false;
    }
    return true;
}

FormatFilter FormatFilter::fromStyle(const CellStyle &style)
{
    FormatFilter f;
    if (style.numberFormat != QLatin1String("General")) {
        f.numberFormat = style.numberFormat;
    }
    if (style.bold) {
        f.bold = true;
    }
    if (style.italic) {
        f.italic = true;
    }
    if (style.underline) {
        f.underline = true;
    }
    if (style.strikeout) {
        f.strikeout = true;
    }
    if (style.fg.has_value()) {
        f.fontColor = style.fg->rgb();
    }
    if (style.bg.has_value() && style.isSolidFill()) {
        f.fillColor = style.bg->rgb();
    }
    if (style.alignment != kAlignGeneral) {
        f.alignment = style.alignment;
    }
    if (style.wrap) {
        f.wrap = true;
    }
    return f;
}

QRegularExpression wildcardExpression(const QString &pattern, bool matchCase, bool entireCell)
{
    QString regex;
    for (qsizetype i = 0; i < pattern.size(); ++i) {
        const QChar c = pattern.at(i);
        if (c == QLatin1Char('~') && i + 1 < pattern.size()) {
            regex += QRegularExpression::escape(QString(pattern.at(++i))); // ~? ~* ~~: the character itself
        } else if (c == QLatin1Char('?')) {
            regex += QStringLiteral(".");
        } else if (c == QLatin1Char('*')) {
            regex += QStringLiteral(".*?"); // the least that fits: Replace All on "(*)" takes each bracket pair, as Excel's does
        } else {
            regex += QRegularExpression::escape(QString(c));
        }
    }
    if (entireCell) {
        regex = QStringLiteral("^(?:") + regex + QStringLiteral(")$");
    }
    return QRegularExpression(regex, (matchCase ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption)
                                  | QRegularExpression::DotMatchesEverythingOption);
}

QString searchTextOf(const Workbook &book, qint32 sheet, const CellAddr &addr, FindOptions::LookIn lookIn)
{
    const Sheet &s = book.sheetAt(sheet);
    if (lookIn == FindOptions::LookIn::Notes) {
        const CellComment *comment = s.commentAt(addr);
        return comment != nullptr ? comment->text : QString();
    }
    const Cell *cell = s.cellAt(addr);
    if (cell == nullptr || cell->isSpilled()) {
        return {};
    }
    if (lookIn == FindOptions::LookIn::Formulas) {
        return cell->hasFormula() ? QStringLiteral("=") + cell->formula : toText(cell->value);
    }
    if (isBlank(cell->value)) {
        return {};
    }
    const CellStyle *style = book.style(s.styleIdAt(addr));
    const QString code = style != nullptr && !style->numberFormat.isEmpty() ? style->numberFormat : QStringLiteral("General");
    return NumberFormat(code).format(cell->value).text;
}

namespace {

// The cells a scope is searched through, in order: with content (or a note), and
// — when a format is asked for — with a format of their own.
QList<CellAddr> candidates(const Workbook &book, qint32 sheet, const FindOptions &options)
{
    const Sheet &s = book.sheetAt(sheet);
    QList<CellAddr> cells;
    const auto add = [&cells](quint64 packed) { cells.append({qint32(packed & 0xffffffffu), qint32(packed >> 32)}); };
    if (options.lookIn == FindOptions::LookIn::Notes) {
        for (auto it = s.comments().constBegin(); it != s.comments().constEnd(); ++it) {
            add(it.key());
        }
    } else {
        for (auto it = s.cells().constBegin(); it != s.cells().constEnd(); ++it) {
            if (!it.value().isSpilled() || options.lookIn == FindOptions::LookIn::Values) {
                add(it.key());
            }
        }
    }
    if (!options.format.isEmpty()) {
        for (auto it = s.styleIds().constBegin(); it != s.styleIds().constEnd(); ++it) {
            if (!s.cells().contains(it.key())) {
                add(it.key());
            }
        }
    }
    std::sort(cells.begin(), cells.end(), [&options](const CellAddr &a, const CellAddr &b) {
        return options.byRows ? (a.row != b.row ? a.row < b.row : a.col < b.col) : (a.col != b.col ? a.col < b.col : a.row < b.row);
    });
    cells.erase(std::unique(cells.begin(), cells.end()), cells.end());
    return cells;
}

bool matchesCell(const Workbook &book, qint32 sheet, const CellAddr &addr, const FindOptions &options, const QRegularExpression &pattern)
{
    if (!options.format.isEmpty()) {
        const Sheet &s = book.sheetAt(sheet);
        const qint32 id = s.styleIdAt(addr);
        if (!options.format.matches(id != 0 ? book.style(id) : nullptr)) {
            return false;
        }
    }
    if (options.what.isEmpty()) {
        return !options.format.isEmpty();
    }
    return pattern.match(searchTextOf(book, sheet, addr, options.lookIn)).hasMatch();
}

// The order a search runs in: from `first`, every sheet of the scope.
QList<qint32> sheetsInScope(const Workbook &book, qint32 first, bool wholeWorkbook)
{
    QList<qint32> sheets;
    if (!wholeWorkbook) {
        return {first};
    }
    for (qint32 i = 0; i < book.sheetCount(); ++i) {
        const qint32 s = (first + i) % book.sheetCount();
        if (!book.sheetAt(s).isChartSheet()) {
            sheets.append(s);
        }
    }
    return sheets;
}

} // namespace

QList<FindHit> findAll(const Workbook &book, qint32 activeSheet, const FindOptions &options, qsizetype limit)
{
    QList<FindHit> hits;
    if (options.what.isEmpty() && options.format.isEmpty()) {
        return hits;
    }
    const QRegularExpression pattern = wildcardExpression(options.what, options.matchCase, options.entireCell);
    // Workbook order is the sheets' own, from the first.
    const QList<qint32> sheets = options.wholeWorkbook ? sheetsInScope(book, 0, true) : QList<qint32>{activeSheet};
    for (const qint32 sheet : sheets) {
        for (const CellAddr &addr : candidates(book, sheet, options)) {
            if (matchesCell(book, sheet, addr, options, pattern)) {
                hits.append({sheet, addr});
                if (hits.size() >= limit) {
                    return hits;
                }
            }
        }
    }
    return hits;
}

std::optional<FindHit> findNext(const Workbook &book, const FindHit &from, const FindOptions &options, bool forward)
{
    if ((options.what.isEmpty() && options.format.isEmpty()) || !from.isValid()) {
        return std::nullopt;
    }
    const QRegularExpression pattern = wildcardExpression(options.what, options.matchCase, options.entireCell);
    const QList<qint32> order = sheetsInScope(book, from.sheet, options.wholeWorkbook);
    const auto before = [&options](const CellAddr &a, const CellAddr &b) { // a comes before b in the search order
        return options.byRows ? (a.row != b.row ? a.row < b.row : a.col < b.col) : (a.col != b.col ? a.col < b.col : a.row < b.row);
    };
    // Gather the matches of every sheet in scope in order; the answer is the first after (before) `from`.
    QList<FindHit> all;
    for (const qint32 sheet : order) {
        for (const CellAddr &addr : candidates(book, sheet, options)) {
            if (matchesCell(book, sheet, addr, options, pattern)) {
                all.append({sheet, addr});
            }
        }
    }
    if (all.isEmpty()) {
        return std::nullopt;
    }
    const auto position = [&order](qint32 sheet) { return order.indexOf(sheet); };
    const auto isAfter = [&](const FindHit &h) {
        const qsizetype a = position(h.sheet);
        const qsizetype b = position(from.sheet);
        return a != b ? a > b : before(from.addr, h.addr);
    };
    const auto isBeforeFrom = [&](const FindHit &h) {
        const qsizetype a = position(h.sheet);
        const qsizetype b = position(from.sheet);
        return a != b ? a < b : before(h.addr, from.addr);
    };
    if (forward) {
        for (const FindHit &h : std::as_const(all)) {
            if (isAfter(h)) {
                return h;
            }
        }
        return all.first(); // wrapped
    }
    for (qsizetype i = all.size() - 1; i >= 0; --i) {
        if (isBeforeFrom(all.at(i))) {
            return all.at(i);
        }
    }
    return all.last();
}

std::optional<QString> replacedInput(const Workbook &book, const FindHit &hit, const FindOptions &options, const QString &with)
{
    const QString text = searchTextOf(book, hit.sheet, hit.addr, FindOptions::LookIn::Formulas);
    if (options.what.isEmpty()) {
        return with; // a format search: the text is replaced whole... only when asked to
    }
    const QRegularExpression pattern = wildcardExpression(options.what, options.matchCase, options.entireCell);
    if (!pattern.match(text).hasMatch()) {
        return std::nullopt;
    }
    if (options.entireCell) {
        return with;
    }
    QString out;
    qsizetype last = 0;
    auto it = pattern.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        if (m.capturedLength() == 0) {
            continue;
        }
        out += text.mid(last, m.capturedStart() - last) + with;
        last = m.capturedEnd();
    }
    return out + text.mid(last);
}

QList<ReplaceEdit> replaceEdits(const Workbook &book, qint32 activeSheet, const FindOptions &options, const QString &with)
{
    QList<ReplaceEdit> edits;
    for (const FindHit &hit : findAll(book, activeSheet, options)) {
        // Replace reaches what a cell holds: its formula or constant (a note is replaced as text elsewhere).
        if (options.lookIn == FindOptions::LookIn::Notes) {
            continue;
        }
        const Cell *cell = book.sheetAt(hit.sheet).cellAt(hit.addr);
        if (cell == nullptr || cell->isSpilled() || options.what.isEmpty()) {
            continue;
        }
        if (const std::optional<QString> input = replacedInput(book, hit, options, with)) {
            edits.append({hit.sheet, hit.addr, *input});
        }
    }
    return edits;
}

} // namespace QindaOffice::Calc
