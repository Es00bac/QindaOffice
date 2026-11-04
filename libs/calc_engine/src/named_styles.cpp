// SPDX-License-Identifier: GPL-3.0-or-later
// Named cell styles as model state (named_styles.h, M107, D-124).

#include "named_styles.h"

#include "theme_colors.h"
#include "workbook.h"

#include <QCoreApplication>

namespace QindaOffice::Calc {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("CellStyles", text);
}

QVector<Rgb> paletteOf(const Workbook &book)
{
    return themePalette(book.source.themeXml);
}

// The format table after the reserved id 0, as the workbook holds it.
QVector<CellStyle> styleTable(const Workbook &book)
{
    QVector<CellStyle> table;
    for (qint32 id = 1; id < book.styleCount(); ++id) {
        table.append(*book.style(id));
    }
    return table;
}

void resolveColor(std::optional<StyleColor> *color, const QVector<Rgb> &palette)
{
    if (color->has_value() && (*color)->kind == StyleColor::Kind::Theme) {
        const Rgb resolved = themeColor(palette, (*color)->index, (*color)->tint, **color);
        static_cast<Rgb &>(**color) = resolved;
    }
}

void resolveEdge(BorderEdge *edge, const QVector<Rgb> &palette)
{
    resolveColor(&edge->color, palette);
}

} // namespace

void resolveThemeColors(CellStyle *style, const QVector<Rgb> &palette)
{
    resolveColor(&style->fg, palette);
    resolveColor(&style->bg, palette);
    resolveColor(&style->patternBg, palette);
    if (style->gradient.has_value()) {
        for (GradientStop &stop : style->gradient->stops) {
            std::optional<StyleColor> color = stop.color;
            resolveColor(&color, palette);
            stop.color = *color;
        }
    }
    for (BorderEdge *edge : {&style->borders.left, &style->borders.right, &style->borders.top, &style->borders.bottom,
                             &style->borders.diagonal}) {
        resolveEdge(edge, palette);
    }
}

qint32 namedStyleIndex(const Workbook &book, const QString &name)
{
    const QList<NamedStyle> &styles = book.formats.namedStyles;
    for (qsizetype i = 0; i < styles.size(); ++i) {
        if (!styles.at(i).name.isEmpty() && styles.at(i).name.compare(name, Qt::CaseInsensitive) == 0) {
            return qint32(i);
        }
    }
    return -1;
}

QString namedStyleNameProblem(const Workbook &book, const QString &name, qint32 except)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return tr("Type a name for the style.");
    }
    if (trimmed.size() > 255) {
        return tr("A style name can have at most 255 characters.");
    }
    const qint32 found = namedStyleIndex(book, trimmed);
    if (found >= 0 && found != except) {
        return tr("This style name already exists. Type a different name.");
    }
    // A built-in's name is taken even while the workbook has not stored it yet.
    if (except < 0 && found < 0) {
        for (const BuiltinStyle &builtin : builtinNamedStyles(paletteOf(book))) {
            if (builtin.style.name.compare(trimmed, Qt::CaseInsensitive) == 0) {
                return tr("This style name already exists. Type a different name.");
            }
        }
    }
    return {};
}

CellStyle appliedNamedStyle(const CellStyle &cell, const NamedStyle &style, qint32 index)
{
    CellStyle out = cell;
    copyGroups(style.format, &out, style.includes);
    out.parentStyle = index;
    return out;
}

void ensureNormalStyle(Workbook &book)
{
    if (!book.formats.namedStyles.isEmpty()) {
        return;
    }
    NamedStyle normal;
    normal.name = QStringLiteral("Normal");
    normal.builtinId = 0;
    normal.format.vAlign = kVAlignBottom; // the file's default, as Excel's Normal
    book.formats.namedStyles.append(normal);
}

qint32 ensureNamedStyle(Workbook &book, const QString &name)
{
    ensureNormalStyle(book);
    if (const qint32 found = namedStyleIndex(book, name); found >= 0) {
        return found;
    }
    for (const BuiltinStyle &builtin : builtinNamedStyles(paletteOf(book))) {
        if (builtin.style.name.compare(name, Qt::CaseInsensitive) == 0) {
            book.formats.namedStyles.append(builtin.style);
            return qint32(book.formats.namedStyles.size()) - 1;
        }
    }
    return -1;
}

qint32 addNamedStyle(Workbook &book, NamedStyle style)
{
    ensureNormalStyle(book);
    style.name = style.name.trimmed();
    style.builtinId = -1;
    style.customBuiltin = false;
    style.format.parentStyle = 0;
    book.formats.namedStyles.append(style);
    return qint32(book.formats.namedStyles.size()) - 1;
}

bool modifyNamedStyle(Workbook &book, qint32 index, const NamedStyle &changed)
{
    ensureNormalStyle(book);
    QList<NamedStyle> &styles = book.formats.namedStyles;
    if (index < 0 || index >= styles.size()) {
        return false;
    }
    const NamedStyle old = styles.at(index);
    const CellStyle plain;
    QVector<CellStyle> table = styleTable(book);
    for (CellStyle &cell : table) {
        if (cell.parentStyle != index) {
            continue;
        }
        for (int g = 0; g < kStyleGroupCount; ++g) {
            const StyleGroup group = StyleGroup(g);
            if (!hasGroup(changed.includes, group)) {
                continue;
            }
            // The cell follows the style in a group it has no value of its own for.
            const bool follows = hasGroup(old.includes, group) ? groupsEqual(cell, old.format, group)
                                                                : groupsEqual(cell, plain, group);
            if (follows) {
                copyGroup(changed.format, &cell, group);
            }
        }
    }
    book.replaceStyles(table);
    NamedStyle next = changed;
    next.format.parentStyle = 0;
    next.builtinId = old.builtinId;
    next.customBuiltin = old.isBuiltin() && (old.customBuiltin || old.format != next.format || old.includes != next.includes);
    next.iLevel = old.iLevel;
    next.extLst = old.extLst;
    styles[index] = next;
    return true;
}

bool deleteNamedStyle(Workbook &book, qint32 index)
{
    QList<NamedStyle> &styles = book.formats.namedStyles;
    if (index <= 0 || index >= styles.size()) {
        return false;
    }
    const NamedStyle old = styles.at(index);
    const CellStyle &normal = styles.first().format;
    QVector<CellStyle> table = styleTable(book);
    for (CellStyle &cell : table) {
        if (cell.parentStyle == index) {
            for (int g = 0; g < kStyleGroupCount; ++g) {
                // What the cell took from the style goes back to Normal's.
                if (groupsEqual(cell, old.format, StyleGroup(g))) {
                    copyGroup(normal, &cell, StyleGroup(g));
                }
            }
            cell.parentStyle = 0;
        } else if (cell.parentStyle > index) {
            --cell.parentStyle;
        }
    }
    book.replaceStyles(table);
    styles.removeAt(index);
    return true;
}

qint32 duplicateNamedStyle(Workbook &book, qint32 index, const QString &name)
{
    if (index < 0 || index >= book.formats.namedStyles.size()) {
        return -1;
    }
    NamedStyle copy = book.formats.namedStyles.at(index);
    copy.name = name;
    copy.iLevel = -1;
    copy.hidden = false;
    copy.extLst.clear();
    return addNamedStyle(book, copy);
}

int mergeNamedStyles(Workbook &into, const Workbook &from, bool replace)
{
    ensureNormalStyle(into);
    const QVector<Rgb> palette = paletteOf(into);
    int merged = 0;
    for (qsizetype i = 1; i < from.formats.namedStyles.size(); ++i) {
        NamedStyle incoming = from.formats.namedStyles.at(i);
        if (incoming.name.isEmpty()) {
            continue;
        }
        resolveThemeColors(&incoming.format, palette);
        const qint32 found = namedStyleIndex(into, incoming.name);
        if (found < 0) {
            const bool builtin = incoming.isBuiltin();
            const bool custom = incoming.customBuiltin;
            const int id = incoming.builtinId;
            const qint32 index = addNamedStyle(into, incoming);
            into.formats.namedStyles[index].builtinId = builtin ? id : -1;
            into.formats.namedStyles[index].customBuiltin = custom;
            ++merged;
        } else if (replace && found > 0) {
            NamedStyle next = incoming;
            if (into.formats.namedStyles.at(found).format != next.format || into.formats.namedStyles.at(found).includes != next.includes) {
                modifyNamedStyle(into, found, next);
                ++merged;
            }
        }
    }
    return merged;
}

QList<StyleGalleryEntry> styleGallery(const Workbook &book)
{
    QList<StyleGalleryEntry> entries;
    const QList<BuiltinStyle> builtins = builtinNamedStyles(paletteOf(book));
    QSet<QString> builtinNames;
    for (const BuiltinStyle &builtin : builtins) {
        builtinNames.insert(builtin.style.name.toLower());
    }
    // The user's own first, as Excel's gallery shows them.
    const QList<NamedStyle> &styles = book.formats.namedStyles;
    for (qsizetype i = 0; i < styles.size(); ++i) {
        const NamedStyle &style = styles.at(i);
        if (style.name.isEmpty() || style.hidden || style.isBuiltin() || builtinNames.contains(style.name.toLower())) {
            continue;
        }
        entries.append({style, tr("Custom"), qint32(i)});
    }
    for (const BuiltinStyle &builtin : builtins) {
        if (builtin.section.isEmpty()) {
            continue; // the hyperlink styles are not in the gallery
        }
        const qint32 index = namedStyleIndex(book, builtin.style.name);
        if (index >= 0 && styles.at(index).hidden) {
            continue;
        }
        entries.append({index >= 0 ? styles.at(index) : builtin.style, builtin.section, index});
    }
    return entries;
}

} // namespace QindaOffice::Calc
