// SPDX-License-Identifier: GPL-3.0-or-later
// The groups of a cell format (cell_style_groups.h, M107, D-124).

#include "cell_style_groups.h"

#include <QCoreApplication>

namespace QindaOffice::Calc {

QString styleGroupName(StyleGroup group)
{
    switch (group) {
    case StyleGroup::Number: return QCoreApplication::translate("CellStyles", "Number");
    case StyleGroup::Alignment: return QCoreApplication::translate("CellStyles", "Alignment");
    case StyleGroup::Font: return QCoreApplication::translate("CellStyles", "Font");
    case StyleGroup::Border: return QCoreApplication::translate("CellStyles", "Border");
    case StyleGroup::Fill: return QCoreApplication::translate("CellStyles", "Fill");
    case StyleGroup::Protection: return QCoreApplication::translate("CellStyles", "Protection");
    }
    return {};
}

bool groupsEqual(const CellStyle &a, const CellStyle &b, StyleGroup group)
{
    switch (group) {
    case StyleGroup::Number:
        return a.numberFormat == b.numberFormat;
    case StyleGroup::Alignment:
        return a.alignment == b.alignment && a.vAlign == b.vAlign && a.wrap == b.wrap && a.indent == b.indent
            && a.rotation == b.rotation && a.shrinkToFit == b.shrinkToFit && a.readingOrder == b.readingOrder
            && a.justifyLastLine == b.justifyLastLine && a.relativeIndent == b.relativeIndent;
    case StyleGroup::Font:
        return a.fontFamily == b.fontFamily && a.fontSize == b.fontSize && a.bold == b.bold && a.italic == b.italic
            && a.underline == b.underline && a.strikeout == b.strikeout && a.script == b.script && a.fg == b.fg
            && a.fontTraits == b.fontTraits;
    case StyleGroup::Border:
        return a.borders == b.borders;
    case StyleGroup::Fill:
        return a.bg == b.bg && a.pattern == b.pattern && a.patternBg == b.patternBg && a.gradient == b.gradient;
    case StyleGroup::Protection:
        return a.locked == b.locked && a.hiddenFormula == b.hiddenFormula;
    }
    return true;
}

void copyGroup(const CellStyle &from, CellStyle *to, StyleGroup group)
{
    switch (group) {
    case StyleGroup::Number:
        to->numberFormat = from.numberFormat;
        break;
    case StyleGroup::Alignment:
        to->alignment = from.alignment;
        to->vAlign = from.vAlign;
        to->wrap = from.wrap;
        to->indent = from.indent;
        to->rotation = from.rotation;
        to->shrinkToFit = from.shrinkToFit;
        to->readingOrder = from.readingOrder;
        to->justifyLastLine = from.justifyLastLine;
        to->relativeIndent = from.relativeIndent;
        break;
    case StyleGroup::Font:
        to->fontFamily = from.fontFamily;
        to->fontSize = from.fontSize;
        to->bold = from.bold;
        to->italic = from.italic;
        to->underline = from.underline;
        to->strikeout = from.strikeout;
        to->script = from.script;
        to->fg = from.fg;
        to->fontTraits = from.fontTraits;
        break;
    case StyleGroup::Border:
        to->borders = from.borders;
        break;
    case StyleGroup::Fill:
        to->bg = from.bg;
        to->pattern = from.pattern;
        to->patternBg = from.patternBg;
        to->gradient = from.gradient;
        break;
    case StyleGroup::Protection:
        to->locked = from.locked;
        to->hiddenFormula = from.hiddenFormula;
        break;
    }
}

StyleGroups differingGroups(const CellStyle &a, const CellStyle &b)
{
    StyleGroups groups = 0;
    for (int g = 0; g < kStyleGroupCount; ++g) {
        if (!groupsEqual(a, b, StyleGroup(g))) {
            groups |= groupBit(StyleGroup(g));
        }
    }
    return groups;
}

void copyGroups(const CellStyle &from, CellStyle *to, StyleGroups groups)
{
    for (int g = 0; g < kStyleGroupCount; ++g) {
        if (hasGroup(groups, StyleGroup(g))) {
            copyGroup(from, to, StyleGroup(g));
        }
    }
}

} // namespace QindaOffice::Calc
