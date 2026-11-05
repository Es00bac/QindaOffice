// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_clip_css.h"

#include "workbook.h"

#include <QRegularExpression>

namespace QindaOffice::Apps::QindaCalc::ClipCss {

using namespace CalcEng;

// ---- CSS -------------------------------------------------------------------------

std::optional<Rgb> parseColor(QString text)
{
    text = text.trimmed().toLower();
    static const QHash<QString, quint32> names = {
        {QStringLiteral("black"), 0x000000},  {QStringLiteral("windowtext"), 0x000000}, {QStringLiteral("white"), 0xffffff},
        {QStringLiteral("window"), 0xffffff}, {QStringLiteral("red"), 0xff0000},        {QStringLiteral("green"), 0x008000},
        {QStringLiteral("blue"), 0x0000ff},   {QStringLiteral("yellow"), 0xffff00},     {QStringLiteral("orange"), 0xffa500},
        {QStringLiteral("purple"), 0x800080}, {QStringLiteral("gray"), 0x808080},       {QStringLiteral("grey"), 0x808080},
        {QStringLiteral("silver"), 0xc0c0c0}, {QStringLiteral("maroon"), 0x800000},     {QStringLiteral("navy"), 0x000080},
        {QStringLiteral("teal"), 0x008080},   {QStringLiteral("lime"), 0x00ff00},       {QStringLiteral("aqua"), 0x00ffff},
        {QStringLiteral("cyan"), 0x00ffff},   {QStringLiteral("fuchsia"), 0xff00ff},    {QStringLiteral("magenta"), 0xff00ff},
        {QStringLiteral("olive"), 0x808000},  {QStringLiteral("brown"), 0xa52a2a},      {QStringLiteral("pink"), 0xffc0cb},
    };
    if (names.contains(text)) {
        const quint32 v = names.value(text);
        return Rgb{quint8(v >> 16), quint8(v >> 8), quint8(v)};
    }
    if (text.startsWith(QLatin1Char('#'))) {
        QString digits = text.mid(1);
        if (digits.size() == 3) {
            digits = QString{digits.at(0)} + digits.at(0) + digits.at(1) + digits.at(1) + digits.at(2) + digits.at(2);
        }
        bool ok = false;
        const uint v = digits.size() == 6 ? digits.toUInt(&ok, 16) : 0;
        if (ok) {
            return Rgb{quint8(v >> 16), quint8(v >> 8), quint8(v)};
        }
        return std::nullopt;
    }
    static const QRegularExpression rgb(QStringLiteral("^rgba?\\(\\s*(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*(\\d+)"));
    const QRegularExpressionMatch m = rgb.match(text);
    if (m.hasMatch()) {
        return Rgb{quint8(qMin(255, m.captured(1).toInt())), quint8(qMin(255, m.captured(2).toInt())),
                   quint8(qMin(255, m.captured(3).toInt()))};
    }
    return std::nullopt;
}

QHash<QString, QString> parseDeclarations(const QString &css)
{
    QHash<QString, QString> out;
    for (const QString &part : css.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const qsizetype colon = part.indexOf(QLatin1Char(':'));
        if (colon <= 0) {
            continue;
        }
        QString value = part.mid(colon + 1).trimmed();
        value.remove(QRegularExpression(QStringLiteral("\\s*!important\\s*$")));
        out.insert(part.left(colon).trimmed().toLower(), value);
    }
    return out;
}

// Excel's mso-number-format: a quoted code with backslash-escaped characters,
// or one of its keywords.
QString msoNumberFormat(QString value)
{
    value = value.trimmed();
    if (value.size() >= 2 && value.startsWith(QLatin1Char('"')) && value.endsWith(QLatin1Char('"'))) {
        value = value.mid(1, value.size() - 2);
    }
    const QString keyword = value.toLower();
    if (keyword == QLatin1String("general") || value.isEmpty()) {
        return QStringLiteral("General");
    }
    if (keyword == QLatin1String("short date")) {
        return QStringLiteral("m/d/yyyy");
    }
    if (keyword == QLatin1String("long date")) {
        return QStringLiteral("dddd, mmmm d, yyyy");
    }
    if (keyword == QLatin1String("general date")) {
        return QStringLiteral("m/d/yyyy h:mm");
    }
    if (keyword == QLatin1String("percent")) {
        return QStringLiteral("0%");
    }
    if (keyword == QLatin1String("fixed")) {
        return QStringLiteral("0.00");
    }
    if (keyword == QLatin1String("standard")) {
        return QStringLiteral("#,##0.00");
    }
    if (keyword == QLatin1String("currency")) {
        return QStringLiteral("$#,##0.00");
    }
    return value.replace(QRegularExpression(QStringLiteral("\\\\(.)")), QStringLiteral("\\1"));
}

BorderEdge parseBorder(const QString &value)
{
    BorderEdge edge;
    double width = 1;
    QString style = QStringLiteral("solid");
    for (const QString &token : value.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts)) {
        const QString t = token.toLower();
        if (t == QLatin1String("none") || t == QLatin1String("hidden")) {
            return edge;
        }
        if (t == QLatin1String("thin")) {
            width = 1;
        } else if (t == QLatin1String("medium")) {
            width = 2;
        } else if (t == QLatin1String("thick")) {
            width = 3;
        } else if (t == QLatin1String("solid") || t == QLatin1String("dashed") || t == QLatin1String("dotted")
                   || t == QLatin1String("double")) {
            style = t;
        } else if (t.at(0).isDigit() || t.at(0) == QLatin1Char('.')) {
            bool ok = false;
            const double n = t.left(t.indexOf(QRegularExpression(QStringLiteral("[a-z%]")))).toDouble(&ok);
            if (ok) {
                width = t.endsWith(QLatin1String("pt")) ? n * 1.333 : n;
            }
        } else if (const auto color = parseColor(t)) {
            edge.color = StyleColor(*color);
        }
    }
    const bool heavy = width >= 2.9;
    const bool medium = width >= 1.9;
    edge.style = style == QLatin1String("double")   ? BorderStyle::Double
        : style == QLatin1String("dashed")          ? (medium ? BorderStyle::MediumDashed : BorderStyle::Dashed)
        : style == QLatin1String("dotted")          ? BorderStyle::Dotted
        : heavy                                     ? BorderStyle::Thick
        : medium                                    ? BorderStyle::Medium
                                                    : BorderStyle::Thin;
    return edge;
}

void applyDeclarations(const QHash<QString, QString> &css, Look *look)
{
    CellStyle &s = look->style;
    for (auto it = css.constBegin(); it != css.constEnd(); ++it) {
        const QString &p = it.key();
        const QString &v = it.value();
        const QString lower = v.toLower();
        if (p == QLatin1String("font-weight")) {
            s.bold = lower == QLatin1String("bold") || lower == QLatin1String("bolder") || lower.toInt() >= 600;
            look->styled = true;
        } else if (p == QLatin1String("font-style")) {
            s.italic = lower == QLatin1String("italic") || lower == QLatin1String("oblique");
            look->styled = true;
        } else if (p == QLatin1String("text-decoration") || p == QLatin1String("text-decoration-line")) {
            s.underline = lower.contains(QLatin1String("underline"));
            s.strikeout = lower.contains(QLatin1String("line-through"));
            look->styled = true;
        } else if (p == QLatin1String("color")) {
            if (const auto color = parseColor(v)) {
                s.fg = StyleColor(*color);
                look->styled = true;
            }
        } else if (p == QLatin1String("font-family")) {
            QString family = v.section(QLatin1Char(','), 0, 0).trimmed();
            family.remove(QLatin1Char('\'')).remove(QLatin1Char('"'));
            if (!family.isEmpty()) {
                s.fontFamily = family;
                s.fontTraits.scheme.clear();
                look->styled = true;
            }
        } else if (p == QLatin1String("font-size")) {
            bool ok = false;
            double n = lower.left(lower.indexOf(QRegularExpression(QStringLiteral("[a-z%]")))).toDouble(&ok);
            if (ok && n > 0) {
                s.fontSize = lower.endsWith(QLatin1String("px")) ? n * 0.75 : n;
                look->styled = true;
            }
        } else if (p == QLatin1String("background") || p == QLatin1String("background-color")) {
            if (const auto color = parseColor(lower.section(QLatin1Char(' '), 0, 0))) {
                s.bg = StyleColor(*color);
                s.pattern = FillPattern::Solid;
                look->styled = true;
            }
        } else if (p == QLatin1String("text-align")) {
            s.alignment = lower == QLatin1String("left")      ? kAlignLeft
                : lower == QLatin1String("center")            ? kAlignCenter
                : lower == QLatin1String("right")             ? kAlignRight
                : lower == QLatin1String("justify")           ? kAlignJustify
                                                              : s.alignment;
            look->styled = look->styled || s.alignment != kAlignGeneral;
        } else if (p == QLatin1String("vertical-align")) {
            s.vAlign = lower == QLatin1String("top") ? kVAlignTop : lower == QLatin1String("bottom") ? kVAlignBottom : kVAlignCenter;
            look->styled = true;
        } else if (p == QLatin1String("white-space")) {
            s.wrap = lower == QLatin1String("normal") || lower == QLatin1String("pre-wrap") || lower == QLatin1String("pre-line");
            look->styled = look->styled || s.wrap;
        } else if (p == QLatin1String("mso-number-format")) {
            s.numberFormat = msoNumberFormat(v);
            look->styled = true;
        } else if (p == QLatin1String("border")) {
            s.borders.left = s.borders.right = s.borders.top = s.borders.bottom = parseBorder(v);
            look->styled = look->styled || s.borders.left.visible();
        } else if (p == QLatin1String("border-left")) {
            s.borders.left = parseBorder(v);
            look->styled = look->styled || s.borders.left.visible();
        } else if (p == QLatin1String("border-right")) {
            s.borders.right = parseBorder(v);
            look->styled = look->styled || s.borders.right.visible();
        } else if (p == QLatin1String("border-top")) {
            s.borders.top = parseBorder(v);
            look->styled = look->styled || s.borders.top.visible();
        } else if (p == QLatin1String("border-bottom")) {
            s.borders.bottom = parseBorder(v);
            look->styled = look->styled || s.borders.bottom.visible();
        }
    }
}

// The rules of a <style> block that name td, a class, or td.class.
void collectRules(const QString &css, QHash<QString, QHash<QString, QString>> *rules)
{
    static const QRegularExpression block(QStringLiteral("([^{}]+)\\{([^}]*)\\}"));
    QString clean = css;
    clean.remove(QRegularExpression(QStringLiteral("/\\*.*?\\*/"), QRegularExpression::DotMatchesEverythingOption));
    auto it = block.globalMatch(clean);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QHash<QString, QString> declarations = parseDeclarations(m.captured(2));
        for (QString selector : m.captured(1).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            selector = selector.trimmed().toLower();
            if (selector.startsWith(QLatin1String("td."))) {
                selector = selector.mid(2);
            } else if (selector.startsWith(QLatin1String("th."))) {
                selector = selector.mid(2);
            }
            if (selector == QLatin1String("td") || selector == QLatin1String("th") || selector.startsWith(QLatin1Char('.'))) {
                auto &target = (*rules)[selector];
                for (auto d = declarations.constBegin(); d != declarations.constEnd(); ++d) {
                    target.insert(d.key(), d.value());
                }
            }
        }
    }
}

double widthPx(const QString &text)
{
    bool ok = false;
    const QString lower = text.trimmed().toLower();
    const double n = lower.left(lower.indexOf(QRegularExpression(QStringLiteral("[a-z%]")))).toDouble(&ok);
    if (!ok) {
        return 0;
    }
    return lower.endsWith(QLatin1String("pt")) ? n * 1.333 : n;
}

// ---- values ------------------------------------------------------------------------

Parsed readText(const QString &text)
{
    Parsed out;
    out.value = Workbook::inputValue(text);
    if (!isText(out.value)) {
        if (text.endsWith(QLatin1Char('%')) && isNumber(out.value)) {
            out.format = text.contains(QLatin1Char('.')) ? QStringLiteral("0.00%") : QStringLiteral("0%");
        }
        return out;
    }
    static const QRegularExpression grouped(QStringLiteral("^[+-]?\\d{1,3}(,\\d{3})+(\\.\\d+)?$"));
    if (grouped.match(text).hasMatch()) {
        QString plain = text;
        plain.remove(QLatin1Char(','));
        bool ok = false;
        const double n = plain.toDouble(&ok);
        if (ok) {
            const qsizetype dot = plain.indexOf(QLatin1Char('.'));
            out.value = n;
            out.format = dot < 0 ? QStringLiteral("#,##0") : QStringLiteral("#,##0.") + QString(plain.size() - dot - 1, QLatin1Char('0'));
        }
    }
    return out;
}


} // namespace QindaOffice::Apps::QindaCalc::ClipCss
