// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The six groups of a cell format (M107, D-124) — Excel's Format Cells tabs
// and the "Style includes" boxes of a cell style: Number, Alignment, Font,
// Border, Fill, Protection. A named style says some of them; applying it
// copies those groups onto a cell, modifying it carries a change into the
// groups of the cells that still follow it. Qt Core only.

#include "cell_style.h"

namespace QindaOffice::Calc {

enum class StyleGroup : quint8 { Number, Alignment, Font, Border, Fill, Protection };
inline constexpr int kStyleGroupCount = 6;

using StyleGroups = quint8; // a set of StyleGroup bits
inline constexpr StyleGroups kAllStyleGroups = 0x3F;

[[nodiscard]] constexpr StyleGroups groupBit(StyleGroup group)
{
    return StyleGroups(1u << unsigned(group));
}
[[nodiscard]] constexpr bool hasGroup(StyleGroups groups, StyleGroup group)
{
    return (groups & groupBit(group)) != 0;
}

// The group's own name ("Number", "Font", …).
[[nodiscard]] QString styleGroupName(StyleGroup group);

// Whether `a` and `b` say the same about the group.
[[nodiscard]] bool groupsEqual(const CellStyle &a, const CellStyle &b, StyleGroup group);
// `to`'s group taken from `from`.
void copyGroup(const CellStyle &from, CellStyle *to, StyleGroup group);
// The groups (a bit set) in which the two formats differ.
[[nodiscard]] StyleGroups differingGroups(const CellStyle &a, const CellStyle &b);
// `to` takes `from`'s groups in `groups`.
void copyGroups(const CellStyle &from, CellStyle *to, StyleGroups groups);

} // namespace QindaOffice::Calc
