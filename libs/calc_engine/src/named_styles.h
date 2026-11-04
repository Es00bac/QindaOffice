// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Named cell styles (M107, D-124): Excel's `cellStyleXfs` and `cellStyles`
// as model state. A NamedStyle is a format (a CellStyle: number format, font,
// fill, border, alignment, protection), the groups of it the style SAYS
// ("Style includes" — a style that includes only Font and Fill leaves a
// cell's number format, borders, alignment and protection alone), and the
// names the file gives it (builtinId, iLevel, hidden, customBuiltin). Its
// index in Workbook::formats.namedStyles is the `xfId` a cell format's
// `parentStyle` names; index 0 is Normal.
//
//  * Applying a style (appliedNamedStyle) copies the included groups onto the
//    cell's format and links it to the style.
//  * Modifying one (modifyNamedStyle) carries the change into every cell
//    format that derives from it — in the groups the cell still follows
//    (a group the cell has its own value for, because it was formatted
//    directly afterwards, stays) — as ONE rewrite of the format table: no
//    cell moves, every style id keeps its meaning.
//  * Deleting one (deleteNamedStyle) sends its cells back to Normal.
//  * Merge Styles brings the styles of another workbook in, re-resolving
//    their theme colours against this workbook's theme.
//
// The built-in styles (builtinNamedStyles) are the ones Excel's gallery
// shows with the definitions Excel gives them (ECMA-376 Part 1 §18.8.7);
// a workbook stores one only once it is used or edited. Qt Core only; callers
// own undo.

#include "cell_style_groups.h"

#include <QList>
#include <QString>
#include <QVector>

namespace QindaOffice::Calc {

class Workbook;

struct NamedStyle {
    QString name;          // empty: an xf no cellStyle names (kept for its index)
    int builtinId = -1;    // Excel's builtinId; -1 for a style of the user's own
    bool customBuiltin = false; // a built-in the user changed
    int iLevel = -1;       // outline level of RowLevel_n / ColLevel_n (-1: none)
    bool hidden = false;
    CellStyle format;      // what the style says (its included groups)
    StyleGroups includes = kAllStyleGroups;
    QString extLst;        // the <cellStyle>'s own <extLst>, as written
    [[nodiscard]] bool isBuiltin() const { return builtinId >= 0; }
    bool operator==(const NamedStyle &) const = default;
};

// ---- Excel's built-in styles ------------------------------------------------

struct BuiltinStyle {
    NamedStyle style;
    QString section; // the gallery section: "Good, Bad and Neutral", "Data and Model", …
};
// The gallery's built-in styles in Excel's order, their theme colours
// resolved against `palette` (themePalette order: lt1, dk1, lt2, dk2, accents…).
[[nodiscard]] QList<BuiltinStyle> builtinNamedStyles(const QVector<Rgb> &palette);

// ---- the gallery ------------------------------------------------------------

struct StyleGalleryEntry {
    NamedStyle style;
    QString section;
    qint32 index = -1; // the style's index in the workbook, -1 while it is only built in
};
// Custom styles first, then Excel's sections; a style the workbook holds
// (same name) shows the workbook's definition. Hidden styles are left out.
[[nodiscard]] QList<StyleGalleryEntry> styleGallery(const Workbook &book);

// ---- operations on a workbook ------------------------------------------------

// The index of the style called `name` (case-insensitive), or -1.
[[nodiscard]] qint32 namedStyleIndex(const Workbook &book, const QString &name);
// "" when `name` can name a style — not empty, at most 255 characters, no other style
// of the workbook called that (`except`: the style being renamed) — else Excel's message.
[[nodiscard]] QString namedStyleNameProblem(const Workbook &book, const QString &name, qint32 except = -1);

// The format a cell gets when style `index` (`style`) is applied to `cell`.
[[nodiscard]] CellStyle appliedNamedStyle(const CellStyle &cell, const NamedStyle &style, qint32 index);

// Normal first: the list of a workbook that has none gets it.
void ensureNormalStyle(Workbook &book);
// The workbook's style called `name`; a built-in it lacks is added with Excel's
// definition. -1 when it is neither.
qint32 ensureNamedStyle(Workbook &book, const QString &name);
// Adds a style of the user's own (the name must pass namedStyleNameProblem); its index.
qint32 addNamedStyle(Workbook &book, NamedStyle style);
// Replaces the style at `index`, carrying the change into the cell formats that derive
// from it. False for an index out of range.
bool modifyNamedStyle(Workbook &book, qint32 index, const NamedStyle &changed);
// Removes the style; its cells go back to Normal. Normal cannot be deleted.
bool deleteNamedStyle(Workbook &book, qint32 index);
// A copy under `name`; its index (-1 when `index` is out of range).
qint32 duplicateNamedStyle(Workbook &book, qint32 index, const QString &name);
// A style's theme colours resolved again against `palette` (themePalette order): the
// slot and tint stay, the colour painted follows the theme. Merge Styles uses it.
void resolveThemeColors(CellStyle *style, const QVector<Rgb> &palette);

// Merge Styles: every style of `from` that this workbook lacks is added; one it has
// (same name) is replaced when `replace`. Returns how many styles changed or arrived.
int mergeNamedStyles(Workbook &into, const Workbook &from, bool replace);

} // namespace QindaOffice::Calc
