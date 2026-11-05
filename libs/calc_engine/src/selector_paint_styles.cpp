// SPDX-License-Identifier: GPL-3.0-or-later
#include "selector_paint.h"
#include "workbook.h"
#include "theme_colors.h"
#include "ooxml_theme.h"
#include <QRegularExpression>
namespace QindaOffice::Calc {
namespace {
const QString S = QStringLiteral("http://schemas.openxmlformats.org/spreadsheetml/2006/main");
const QString X14 = QStringLiteral("http://schemas.microsoft.com/office/spreadsheetml/2009/9/main");
const QString X15 = QStringLiteral("http://schemas.microsoft.com/office/spreadsheetml/2010/11/main");
QColor color(const Rgb &rgb) { return QColor(rgb.r, rgb.g, rgb.b); }
QColor nativeColor(const Ooxml::XmlElement *element, const QVector<Rgb> &palette, const QColor &fallback)
{
    if (!element) return fallback;
    if (element->hasAttribute({}, u"rgb")) {
        auto text = element->attr(u"rgb"); if (text.size() == 8) text = text.right(6);
        const QColor direct(QLatin1Char('#') + text); if (direct.isValid()) return direct;
    }
    if (element->hasAttribute({}, u"theme")) {
        const int index = element->attr(u"theme").toInt();
        if (index >= 0 && index < palette.size()) return color(tinted(palette.at(index), element->attr(u"tint").toDouble()));
    }
    return fallback;
}
void applyDxf(SelectorPaintStyle &style, const Ooxml::XmlElement &dxf, const QVector<Rgb> &palette)
{
    if (const auto *font = dxf.child(S, u"font")) {
        if (const auto *name = font->child(S, u"name")) style.font.setFamily(name->attr(u"val"));
        if (const auto *size = font->child(S, u"sz")) style.font.setPixelSize(qMax(1, qRound(size->attr(u"val").toDouble() * 96 / 72)));
        if (const auto *bold = font->child(S, u"b")) style.font.setBold(bold->attr(u"val") != u"0" && bold->attr(u"val") != u"false");
        if (const auto *italic = font->child(S, u"i")) style.font.setItalic(italic->attr(u"val") != u"0" && italic->attr(u"val") != u"false");
        if (const auto *strike = font->child(S, u"strike")) style.font.setStrikeOut(strike->attr(u"val") != u"0");
        style.ink = nativeColor(font->child(S, u"color"), palette, style.ink);
    }
    if (const auto *pattern = dxf.descendant(S, u"patternFill")) style.fill = nativeColor(pattern->child(S, u"fgColor"), palette, style.fill);
    if (const auto *border = dxf.child(S, u"border"))
        for (const auto *edge : border->elements()) if (edge->hasAttribute({}, u"style")) {
            style.border = nativeColor(edge->child(S, u"color"), palette, style.border); break;
        }
}
}
QStringList selectorStyleNames(const Workbook &book, SelectorKind kind)
{
    QStringList names;
    const QString prefix = kind == SelectorKind::Timeline ? QStringLiteral("TimelineStyle") : QStringLiteral("SlicerStyle");
    for (int i = 1; i <= 6; ++i) names.append(prefix + QStringLiteral("Light") + QString::number(i));
    if (kind == SelectorKind::Slicer) for (int i = 1; i <= 2; ++i) names.append(prefix + QStringLiteral("Other") + QString::number(i));
    for (int i = 1; i <= 6; ++i) names.append(prefix + QStringLiteral("Dark") + QString::number(i));
    const auto ext = Ooxml::parseXml(book.source.styles.extLst.toUtf8());
    const auto ns = kind == SelectorKind::Timeline ? X15 : X14;
    const auto element = kind == SelectorKind::Timeline ? QStringLiteral("timelineStyles") : QStringLiteral("slicerStyles");
    const auto *list = ext ? ext->descendant(ns, element) : nullptr;
    if (list) for (const auto *style : list->elements()) if (!style->attr(u"name").isEmpty() && !names.contains(style->attr(u"name"))) names.append(style->attr(u"name"));
    return names;
}
QHash<QString, SelectorPaintStyle> selectorPaintStyles(const Workbook &book, const SelectorView &view, SelectorKind kind)
{
    const auto palette = themePalette(book.source.themeXml);
    const auto xml = Ooxml::parseXml(book.source.themeXml);
    const auto theme = xml ? Ooxml::parseTheme(*xml) : Ooxml::defaultOfficeTheme();
    QFont font(theme.minorLatin.isEmpty() ? QStringLiteral("Calibri") : theme.minorLatin); font.setPixelSize(14);
    int accent = 0;
    const auto match = QRegularExpression(QStringLiteral("(\\d+)$")).match(view.style);
    if (match.hasMatch()) accent = qBound(0, match.captured(1).toInt() - 1, 5);
    const QColor ink = color(palette.value(1, Rgb{0, 0, 0}));
    const QColor paper = color(palette.value(0, Rgb{255, 255, 255}));
    const auto rgb = palette.value(4 + accent, Rgb{68, 114, 196});
    const QColor key = color(rgb), soft = color(tinted(rgb, 0.82)), faint = color(tinted(rgb, 0.94)), border = color(tinted(rgb, 0.4));
    const bool dark = view.style.contains(QStringLiteral("Dark"));
    QHash<QString, SelectorPaintStyle> styles;
    styles.insert(QStringLiteral("whole"), {paper, ink, border, font});
    auto bold = font; bold.setBold(true);
    styles.insert(QStringLiteral("header"), {dark ? key : paper, dark ? paper : ink, border, bold});
    styles.insert(QStringLiteral("selectedItemWithData"), {dark ? key : soft, dark ? paper : ink, key, font});
    styles.insert(QStringLiteral("unselectedItemWithData"), {paper, ink, border, font});
    styles.insert(QStringLiteral("selectedItemWithNoData"), {faint, color(tinted(rgb, 0.15)), border, font});
    styles.insert(QStringLiteral("unselectedItemWithNoData"), {paper, color(tinted(Rgb{0, 0, 0}, 0.55)), faint, font});
    for (const auto &state : {QStringLiteral("selectedItemWithData"), QStringLiteral("unselectedItemWithData"), QStringLiteral("selectedItemWithNoData"), QStringLiteral("unselectedItemWithNoData")}) {
        auto hovered = styles.value(state); hovered.fill = color(tinted(rgb, 0.65));
        auto name = state; name[0] = name.at(0).toUpper(); styles.insert(QStringLiteral("hovered") + name, hovered);
    }
    styles.insert(QStringLiteral("selectedTimeBlock"), styles.value(QStringLiteral("selectedItemWithData")));
    styles.insert(QStringLiteral("unselectedTimeBlock"), styles.value(QStringLiteral("unselectedItemWithData")));
    styles.insert(QStringLiteral("selectionLabel"), {paper, ink, Qt::transparent, font});
    styles.insert(QStringLiteral("timeLevel"), {paper, key, Qt::transparent, font});
    styles.insert(QStringLiteral("periodLabel1"), {paper, ink, Qt::transparent, bold});
    styles.insert(QStringLiteral("periodLabel2"), {paper, ink, Qt::transparent, font});
    const auto ext = Ooxml::parseXml(book.source.styles.extLst.toUtf8());
    const auto ns = kind == SelectorKind::Timeline ? X15 : X14;
    const auto *list = ext ? ext->descendant(ns, kind == SelectorKind::Timeline ? u"timelineStyles" : u"slicerStyles") : nullptr;
    if (list) for (const auto *custom : list->elements()) {
        if (custom->attr(u"name").compare(view.style, Qt::CaseInsensitive) != 0) continue;
        const auto *elements = custom->child(ns, kind == SelectorKind::Timeline ? u"timelineStyleElements" : u"slicerStyleElements");
        if (!elements) continue;
        for (const auto *element : elements->elements()) {
            bool ok = false; const auto index = element->attr(u"dxfId").toInt(&ok);
            const auto *dxfs = ext ? ext->descendant(ns, u"dxfs") : nullptr;
            const auto formats = dxfs ? dxfs->elements(S, u"dxf") : QList<const Ooxml::XmlElement *>{};
            if (!ok || index < 0 || index >= formats.size()) continue;
            const auto dxf = formats.at(index)->clone();
            if (dxf) { auto style = styles.value(element->attr(u"type"), styles.value(QStringLiteral("whole"))); applyDxf(style, *dxf, palette); styles.insert(element->attr(u"type"), style); }
        }
    }
    for (const auto &custom : book.formats.tableStyles.custom) if (custom.name.compare(view.style, Qt::CaseInsensitive) == 0) {
        for (const auto &[element, format] : custom.elements) {
            const auto role = element == TableElement::WholeTable ? QStringLiteral("whole") : element == TableElement::HeaderRow ? QStringLiteral("header") : QString();
            if (role.isEmpty()) continue;
            auto &style = styles[role];
            if (format.fill) style.fill = color(*format.fill);
            if (format.fontColor) style.ink = color(*format.fontColor);
            if (format.bold) style.font.setBold(*format.bold);
            if (format.italic) style.font.setItalic(*format.italic);
            if (format.left && format.left->color) style.border = color(*format.left->color);
        }
    }
    return styles;
}
}
