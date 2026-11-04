// SPDX-License-Identifier: GPL-3.0-or-later
// A ClipBlock as the HTML table Excel and LibreOffice put on the clipboard
// (M106, D-123): a <table> whose cells carry their look as inline CSS —
// bold, italic, underline, colours, fill, alignment, borders — and their
// value as Excel's x:num / x:fmla attributes, so a program that understands
// the shape (QindaWrite, LibreOffice, a browser, a mail composer) keeps the
// formatting. The reader is calc_clip_html_parse.cpp.

#include "calc_clip_block.h"

#include "range_math.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

QString escaped(const QString &text)
{
    QString out;
    out.reserve(text.size() + 8);
    for (const QChar c : text) {
        switch (c.unicode()) {
        case '&':
            out += QStringLiteral("&amp;");
            break;
        case '<':
            out += QStringLiteral("&lt;");
            break;
        case '>':
            out += QStringLiteral("&gt;");
            break;
        case '"':
            out += QStringLiteral("&quot;");
            break;
        case '\n':
            out += QStringLiteral("<br>");
            break;
        case '\r':
            break;
        default:
            out += c;
        }
    }
    return out;
}

QString hex(const Rgb &c)
{
    return QStringLiteral("#%1%2%3").arg(c.r, 2, 16, QLatin1Char('0')).arg(c.g, 2, 16, QLatin1Char('0')).arg(c.b, 2, 16, QLatin1Char('0'));
}

QString borderCss(const char *side, const BorderEdge &edge)
{
    if (!edge.visible()) {
        return {};
    }
    QString style = QStringLiteral("solid");
    int width = 1;
    switch (edge.style) {
    case BorderStyle::Medium:
        width = 2;
        break;
    case BorderStyle::Thick:
        width = 3;
        break;
    case BorderStyle::Dashed:
    case BorderStyle::DashDot:
    case BorderStyle::DashDotDot:
    case BorderStyle::SlantDashDot:
        style = QStringLiteral("dashed");
        break;
    case BorderStyle::MediumDashed:
    case BorderStyle::MediumDashDot:
    case BorderStyle::MediumDashDotDot:
        style = QStringLiteral("dashed");
        width = 2;
        break;
    case BorderStyle::Dotted:
    case BorderStyle::Hair:
        style = QStringLiteral("dotted");
        break;
    case BorderStyle::Double:
        style = QStringLiteral("double");
        width = 3;
        break;
    default:
        break;
    }
    const QString color = edge.color.has_value() && edge.color->kind != StyleColor::Kind::Auto ? hex(edge.color->rgb())
                                                                                                : QStringLiteral("#000000");
    return QStringLiteral("border-%1:%2px %3 %4;").arg(QLatin1StringView(side)).arg(width).arg(style, color);
}

QString cellCss(const CellStyle &style)
{
    QString css;
    if (style.bold) {
        css += QStringLiteral("font-weight:700;");
    }
    if (style.italic) {
        css += QStringLiteral("font-style:italic;");
    }
    if (style.underline || style.strikeout) {
        css += QStringLiteral("text-decoration:%1%2;")
                   .arg(style.underline ? QStringLiteral("underline") : QString(),
                        style.strikeout ? (style.underline ? QStringLiteral(" line-through") : QStringLiteral("line-through")) : QString());
    }
    if (style.fg.has_value() && style.fg->kind != StyleColor::Kind::Auto) {
        css += QStringLiteral("color:%1;").arg(hex(style.fg->rgb()));
    }
    if (!style.fontFamily.isEmpty()) {
        css += QStringLiteral("font-family:'%1';").arg(style.fontFamily);
    }
    if (style.fontSize > 0) {
        css += QStringLiteral("font-size:%1pt;").arg(style.fontSize);
    }
    if (style.bg.has_value() && style.isSolidFill() && style.bg->kind != StyleColor::Kind::Auto) {
        css += QStringLiteral("background:%1;").arg(hex(style.bg->rgb()));
    }
    switch (style.alignment) {
    case kAlignLeft:
        css += QStringLiteral("text-align:left;");
        break;
    case kAlignCenter:
    case kAlignCenterContinuous:
        css += QStringLiteral("text-align:center;");
        break;
    case kAlignRight:
        css += QStringLiteral("text-align:right;");
        break;
    case kAlignJustify:
    case kAlignDistributed:
        css += QStringLiteral("text-align:justify;");
        break;
    default:
        break;
    }
    css += style.vAlign == kVAlignTop ? QStringLiteral("vertical-align:top;")
        : style.vAlign == kVAlignBottom ? QStringLiteral("vertical-align:bottom;")
                                        : QStringLiteral("vertical-align:middle;");
    if (style.wrap) {
        css += QStringLiteral("white-space:normal;");
    }
    css += borderCss("left", style.borders.left) + borderCss("right", style.borders.right)
        + borderCss("top", style.borders.top) + borderCss("bottom", style.borders.bottom);
    return css;
}

} // namespace

QString clipToHtml(const ClipBlock &clip)
{
    QString html;
    html += QStringLiteral("<html xmlns:x=\"urn:schemas-microsoft-com:office:excel\"><head><meta charset=\"utf-8\"></head><body>\n"
                           "<!--StartFragment--><table cellspacing=\"0\" cellpadding=\"2\" style=\"border-collapse:collapse\">\n");
    for (qint32 col = 0; col < clip.cols; ++col) {
        const qreal width = col < clip.colWidths.size() ? clip.colWidths.at(col) : 0;
        html += width > 0 ? QStringLiteral("<col width=\"%1\">").arg(qRound(width)) : QStringLiteral("<col>");
    }
    html += QLatin1Char('\n');
    for (qint32 row = 0; row < clip.rows; ++row) {
        html += QStringLiteral("<tr>");
        for (qint32 col = 0; col < clip.cols; ++col) {
            // A merged block is its first cell, spanning; the rest are not written.
            const CellRange *merge = nullptr;
            bool covered = false;
            for (const CellRange &candidate : clip.merges) {
                if (candidate.contains({row, col})) {
                    merge = &candidate;
                    covered = candidate.topLeft != CellAddr{row, col};
                }
            }
            if (covered) {
                continue;
            }
            const ClipCell &cc = clip.at(row, col);
            QString attributes;
            if (merge != nullptr) {
                const qint32 spanCols = merge->bottomRight.col - merge->topLeft.col + 1;
                const qint32 spanRows = merge->bottomRight.row - merge->topLeft.row + 1;
                if (spanCols > 1) {
                    attributes += QStringLiteral(" colspan=\"%1\"").arg(spanCols);
                }
                if (spanRows > 1) {
                    attributes += QStringLiteral(" rowspan=\"%1\"").arg(spanRows);
                }
            }
            if (cc.present) {
                if (const auto *number = std::get_if<double>(&cc.value)) {
                    attributes += QStringLiteral(" x:num=\"%1\"").arg(*number, 0, 'g', 17);
                }
                if (!cc.formula.isEmpty()) {
                    attributes += QStringLiteral(" x:fmla=\"=%1\"").arg(escaped(cc.formula));
                }
            }
            if (cc.style.has_value()) {
                attributes += QStringLiteral(" style=\"%1\"").arg(cellCss(*cc.style));
            }
            QString body = escaped(cc.text);
            if (cc.link.has_value() && !cc.link->isInternal()) {
                body = QStringLiteral("<a href=\"%1\">%2</a>").arg(escaped(cc.link->address), body);
            }
            html += QStringLiteral("<td%1>%2</td>").arg(attributes, body);
        }
        html += QStringLiteral("</tr>\n");
    }
    html += QStringLiteral("</table><!--EndFragment-->\n</body></html>\n");
    return html;
}

} // namespace QindaOffice::Apps::QindaCalc
