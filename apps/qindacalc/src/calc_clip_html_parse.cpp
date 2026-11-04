// SPDX-License-Identifier: GPL-3.0-or-later
// The HTML table another program puts on the clipboard, read into a ClipBlock
// (M106, D-123): Excel's (cells with class="xl65" whose looks come from the
// <style> block, mso-number-format, x:num), LibreOffice's (bgcolor, align,
// <b>/<font> inside the cell, sdval, <col width>), a browser's and QindaWrite's
// (inline styles). Tolerant like a browser: unclosed <td>/<tr>, attributes
// without quotes, comments, entities. Cells keep their basic look — bold,
// italic, underline, strike-through, colours, fill, alignment, wrapping,
// borders, number format, links — and their value (a number from x:num or
// sdval, else the text read as typed). Formulas are not taken: their
// references name the other program's cells.

#include "calc_clip_block.h"
#include "calc_clip_css.h"

#include <QHash>
#include <QRegularExpression>

#include <cmath>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace ClipCss;

namespace {

struct Tag {
    QString name;
    bool closing = false;
    QHash<QString, QString> attrs;
};

QString decodeEntities(const QString &text)
{
    if (!text.contains(QLatin1Char('&'))) {
        return text;
    }
    static const QHash<QString, QString> named = {
        {QStringLiteral("amp"), QStringLiteral("&")},      {QStringLiteral("lt"), QStringLiteral("<")},
        {QStringLiteral("gt"), QStringLiteral(">")},       {QStringLiteral("quot"), QStringLiteral("\"")},
        {QStringLiteral("apos"), QStringLiteral("'")},     {QStringLiteral("nbsp"), QStringLiteral(" ")},
        {QStringLiteral("euro"), QStringLiteral("€")}, {QStringLiteral("pound"), QStringLiteral("£")},
        {QStringLiteral("yen"), QStringLiteral("¥")}, {QStringLiteral("copy"), QStringLiteral("©")},
        {QStringLiteral("reg"), QStringLiteral("®")}, {QStringLiteral("deg"), QStringLiteral("°")},
        {QStringLiteral("ndash"), QStringLiteral("–")}, {QStringLiteral("mdash"), QStringLiteral("—")},
    };
    QString out;
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text.at(i) != QLatin1Char('&')) {
            out += text.at(i);
            continue;
        }
        const qsizetype end = text.indexOf(QLatin1Char(';'), i);
        if (end < 0 || end - i > 10) {
            out += text.at(i);
            continue;
        }
        const QString name = text.mid(i + 1, end - i - 1);
        QString replacement;
        if (name.startsWith(QLatin1Char('#'))) {
            bool ok = false;
            const uint code = name.startsWith(QLatin1String("#x"), Qt::CaseInsensitive) ? name.mid(2).toUInt(&ok, 16)
                                                                                         : name.mid(1).toUInt(&ok);
            if (ok && code != 0) {
                replacement = QString::fromUcs4(reinterpret_cast<const char32_t *>(&code), 1);
            }
        } else if (named.contains(name)) {
            replacement = named.value(name);
        }
        if (replacement.isEmpty()) {
            out += text.at(i);
            continue;
        }
        out += replacement;
        i = end;
    }
    return out;
}

// One token: a tag (isTag) or a run of text. False at the end.
bool nextToken(const QString &html, qsizetype *pos, Tag *tag, QString *text, bool *isTag)
{
    const qsizetype size = html.size();
    while (*pos < size) {
        if (html.at(*pos) != QLatin1Char('<')) {
            const qsizetype end = html.indexOf(QLatin1Char('<'), *pos);
            *text = html.mid(*pos, end < 0 ? -1 : end - *pos);
            *pos = end < 0 ? size : end;
            *isTag = false;
            return true;
        }
        if (html.mid(*pos, 4) == QLatin1String("<!--")) {
            const qsizetype end = html.indexOf(QLatin1String("-->"), *pos + 4);
            *pos = end < 0 ? size : end + 3;
            continue;
        }
        const QChar next = *pos + 1 < size ? html.at(*pos + 1) : QChar();
        if (next == QLatin1Char('!') || next == QLatin1Char('?')) {
            const qsizetype end = html.indexOf(QLatin1Char('>'), *pos);
            *pos = end < 0 ? size : end + 1;
            continue;
        }
        if (!next.isLetter() && next != QLatin1Char('/')) {
            *text = QStringLiteral("<");
            ++*pos;
            *isTag = false;
            return true;
        }
        qsizetype i = *pos + 1;
        *tag = Tag();
        if (html.at(i) == QLatin1Char('/')) {
            tag->closing = true;
            ++i;
        }
        const qsizetype nameStart = i;
        while (i < size && !html.at(i).isSpace() && html.at(i) != QLatin1Char('>') && html.at(i) != QLatin1Char('/')) {
            ++i;
        }
        tag->name = html.mid(nameStart, i - nameStart).toLower();
        while (i < size && html.at(i) != QLatin1Char('>')) {
            while (i < size && (html.at(i).isSpace() || html.at(i) == QLatin1Char('/'))) {
                ++i;
            }
            if (i >= size || html.at(i) == QLatin1Char('>')) {
                break;
            }
            const qsizetype keyStart = i;
            while (i < size && !html.at(i).isSpace() && html.at(i) != QLatin1Char('=') && html.at(i) != QLatin1Char('>')) {
                ++i;
            }
            const QString key = html.mid(keyStart, i - keyStart).toLower();
            while (i < size && html.at(i).isSpace()) {
                ++i;
            }
            QString value;
            if (i < size && html.at(i) == QLatin1Char('=')) {
                ++i;
                while (i < size && html.at(i).isSpace()) {
                    ++i;
                }
                if (i < size && (html.at(i) == QLatin1Char('"') || html.at(i) == QLatin1Char('\''))) {
                    const QChar quote = html.at(i++);
                    const qsizetype end = html.indexOf(quote, i);
                    value = html.mid(i, end < 0 ? -1 : end - i);
                    i = end < 0 ? size : end + 1;
                } else {
                    const qsizetype valueStart = i;
                    while (i < size && !html.at(i).isSpace() && html.at(i) != QLatin1Char('>')) {
                        ++i;
                    }
                    value = html.mid(valueStart, i - valueStart);
                }
            }
            if (!key.isEmpty()) {
                tag->attrs.insert(key, decodeEntities(value));
            }
        }
        *pos = i < size ? i + 1 : size;
        *isTag = true;
        return true;
    }
    return false;
}

struct PCell {
    qint32 row = 0;
    qint32 col = 0;
    qint32 rowspan = 1;
    qint32 colspan = 1;
    QString text;
    Look look;
    QString href;
    std::optional<double> number;
};

} // namespace

ClipBlock clipFromHtml(const QString &html)
{
    ClipBlock clip;
    QHash<QString, QHash<QString, QString>> rules;
    QList<PCell> cells;
    QList<qreal> widths;
    QSet<quint64> taken; // (row, col) already covered by a span
    int tableDepth = 0;
    bool done = false;
    bool inCell = false;
    bool skipRow = false;
    qint32 row = -1;
    qint32 col = 0;
    PCell current;
    qsizetype pos = 0;
    Tag tag;
    QString text;
    bool isTag = false;
    const auto key = [](qint32 r, qint32 c) { return (quint64(quint32(r)) << 32) | quint32(c); };
    const auto finishCell = [&] {
        if (!inCell) {
            return;
        }
        inCell = false;
        for (qint32 r = 0; r < current.rowspan; ++r) {
            for (qint32 c = 0; c < current.colspan; ++c) {
                taken.insert(key(current.row + r, current.col + c));
            }
        }
        col = current.col + current.colspan;
        cells.append(current);
    };
    while (!done && nextToken(html, &pos, &tag, &text, &isTag)) {
        if (!isTag) {
            if (inCell && tableDepth == 1) {
                // Runs of blanks (and the line breaks of the source) are one space.
                QString t = decodeEntities(text);
                t.replace(QChar(0x00a0), QLatin1Char(' '));
                static const QRegularExpression blanks(QStringLiteral("\\s+"));
                t.replace(blanks, QStringLiteral(" "));
                if (!(current.text.isEmpty() && t.trimmed().isEmpty()) && !(current.text.endsWith(QLatin1Char(' ')) && t == QLatin1String(" "))) {
                    current.text += t;
                }
            }
            continue;
        }
        const QString &name = tag.name;
        if ((name == QLatin1String("style") || name == QLatin1String("script")) && !tag.closing) {
            // Raw text up to the closing tag — Excel hides its rules in <!-- … -->.
            const qsizetype end = html.indexOf(QStringLiteral("</") + name, pos, Qt::CaseInsensitive);
            if (name == QLatin1String("style")) {
                collectRules(html.mid(pos, end < 0 ? -1 : end - pos).remove(QLatin1String("<!--")).remove(QLatin1String("-->")), &rules);
            }
            pos = end < 0 ? html.size() : end;
            continue;
        }
        if (name == QLatin1String("table")) {
            if (tag.closing) {
                if (tableDepth == 1) {
                    finishCell();
                    done = true;
                }
                tableDepth = qMax(0, tableDepth - 1);
            } else {
                ++tableDepth;
            }
            continue;
        }
        if (tableDepth != 1) {
            continue; // before the table, or inside a table nested in a cell
        }
        if (name == QLatin1String("col")) {
            const QString width = tag.attrs.contains(QStringLiteral("width")) ? tag.attrs.value(QStringLiteral("width"))
                                                                              : parseDeclarations(tag.attrs.value(QStringLiteral("style")))
                                                                                    .value(QStringLiteral("width"));
            const int span = qMax(1, tag.attrs.value(QStringLiteral("span")).toInt());
            for (int i = 0; i < span; ++i) {
                widths.append(widthPx(width));
            }
        } else if (name == QLatin1String("tr")) {
            finishCell();
            if (!tag.closing) {
                // A row Excel hides (display:none — its column-width spacer rows) is no row.
                skipRow = parseDeclarations(tag.attrs.value(QStringLiteral("style"))).value(QStringLiteral("display")).trimmed()
                    == QLatin1String("none");
                if (!skipRow) {
                    ++row;
                    col = 0;
                }
            }
        } else if (name == QLatin1String("td") || name == QLatin1String("th")) {
            finishCell();
            if (tag.closing || skipRow) {
                continue;
            }
            if (row < 0) {
                row = 0;
            }
            while (taken.contains(key(row, col))) {
                ++col;
            }
            current = PCell();
            current.row = row;
            current.col = col;
            current.colspan = qBound(1, tag.attrs.value(QStringLiteral("colspan")).toInt(), 1000);
            current.rowspan = qBound(1, tag.attrs.value(QStringLiteral("rowspan")).toInt(), 1000);
            // The look, weakest first: the bgcolor / align attributes, the table's
            // td rule, the cell's classes, its inline style.
            Look &look = current.look;
            if (const auto bg = parseColor(tag.attrs.value(QStringLiteral("bgcolor")))) {
                look.style.bg = StyleColor(*bg);
                look.style.pattern = FillPattern::Solid;
                look.styled = true;
            }
            QHash<QString, QString> fromAttributes;
            if (tag.attrs.contains(QStringLiteral("align"))) {
                fromAttributes.insert(QStringLiteral("text-align"), tag.attrs.value(QStringLiteral("align")));
            }
            if (tag.attrs.contains(QStringLiteral("valign"))) {
                fromAttributes.insert(QStringLiteral("vertical-align"), tag.attrs.value(QStringLiteral("valign")));
            }
            applyDeclarations(fromAttributes, &look);
            applyDeclarations(rules.value(name), &look);
            for (const QString &cls : tag.attrs.value(QStringLiteral("class")).toLower().split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
                applyDeclarations(rules.value(QLatin1Char('.') + cls), &look);
            }
            applyDeclarations(parseDeclarations(tag.attrs.value(QStringLiteral("style"))), &look);
            const QString numeric = tag.attrs.contains(QStringLiteral("x:num")) ? tag.attrs.value(QStringLiteral("x:num"))
                                                                                : tag.attrs.value(QStringLiteral("sdval"));
            bool ok = false;
            const double n = numeric.toDouble(&ok);
            if (ok && std::isfinite(n)) {
                current.number = n;
            }
            inCell = true;
        } else if (inCell) {
            // Inline marks that open before the cell's first text style the cell.
            if (tag.closing) {
                continue;
            }
            Look &look = current.look;
            const bool first = current.text.isEmpty();
            if (name == QLatin1String("br")) {
                current.text += QLatin1Char('\n');
            } else if (name == QLatin1String("a")) {
                if (current.href.isEmpty()) {
                    current.href = tag.attrs.value(QStringLiteral("href"));
                }
            } else if (first) {
                QHash<QString, QString> mark;
                if (name == QLatin1String("b") || name == QLatin1String("strong")) {
                    mark.insert(QStringLiteral("font-weight"), QStringLiteral("bold"));
                } else if (name == QLatin1String("i") || name == QLatin1String("em")) {
                    mark.insert(QStringLiteral("font-style"), QStringLiteral("italic"));
                } else if (name == QLatin1String("u")) {
                    mark.insert(QStringLiteral("text-decoration"), QStringLiteral("underline"));
                } else if (name == QLatin1String("s") || name == QLatin1String("strike") || name == QLatin1String("del")) {
                    mark.insert(QStringLiteral("text-decoration"), QStringLiteral("line-through"));
                } else if (name == QLatin1String("font")) {
                    if (tag.attrs.contains(QStringLiteral("color"))) {
                        mark.insert(QStringLiteral("color"), tag.attrs.value(QStringLiteral("color")));
                    }
                    if (tag.attrs.contains(QStringLiteral("face"))) {
                        mark.insert(QStringLiteral("font-family"), tag.attrs.value(QStringLiteral("face")));
                    }
                } else if (name == QLatin1String("span")) {
                    mark = parseDeclarations(tag.attrs.value(QStringLiteral("style")));
                }
                applyDeclarations(mark, &look);
            }
        }
    }
    finishCell();
    if (cells.isEmpty()) {
        return clip;
    }
    qint32 rows = 0;
    qint32 cols = 0;
    for (const PCell &c : std::as_const(cells)) {
        rows = qMax(rows, c.row + c.rowspan);
        cols = qMax(cols, c.col + c.colspan);
    }
    if (qint64(rows) * cols > 4'000'000) {
        return clip;
    }
    clip.rows = rows;
    clip.cols = cols;
    clip.cells = QList<ClipCell>(qsizetype(rows) * cols);
    clip.colWidths = QList<qreal>(cols, 0);
    for (qsizetype i = 0; i < widths.size() && i < cols; ++i) {
        clip.colWidths[i] = widths.at(i);
    }
    clip.rowHeights = QList<qreal>(rows, 0);
    for (const PCell &c : std::as_const(cells)) {
        ClipCell &cc = clip.at(c.row, c.col);
        const QString trimmed = c.text.trimmed();
        CellStyle style = c.look.style;
        cc.text = trimmed;
        if (!trimmed.isEmpty()) {
            cc.present = true;
            if (c.number.has_value()) {
                cc.value = *c.number;
            } else {
                const Parsed parsed = readText(trimmed);
                cc.value = parsed.value;
                if (!parsed.format.isEmpty() && style.numberFormat == QLatin1String("General")) {
                    style.numberFormat = parsed.format;
                    cc.style = style;
                }
            }
        }
        if (c.look.styled) {
            cc.style = style;
        }
        if (!c.href.isEmpty()) {
            Hyperlink link;
            link.range = {{c.row, c.col}, {c.row, c.col}};
            setHyperlinkTarget(&link, c.href);
            link.display = trimmed;
            cc.link = link;
            cc.present = cc.present || !trimmed.isEmpty();
        }
        if (c.colspan > 1 || c.rowspan > 1) {
            clip.merges.append(CellRange{{c.row, c.col}, {c.row + c.rowspan - 1, c.col + c.colspan - 1}});
        }
    }
    return clip;
}

} // namespace QindaOffice::Apps::QindaCalc
