// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Name syntax shared by defined_names.cpp (the Name Manager's rules and edits)
// and defined_names_labels.cpp (Create from Selection). Not a public interface:
// the public one is defined_names.h.

#include <QString>

namespace QindaOffice::Calc::Names {

constexpr int kMaxNameLength = 255; // Excel's limit on a name's length

// A1 ("AB12", a column up to XFD and a row up to 1048576) or R1C1 ("R5C5", "R", "C") spelling:
// a name may not look like a cell.
[[nodiscard]] bool isCellReferenceName(const QString &name);
// Names compare without regard to case.
[[nodiscard]] bool sameName(const QString &a, const QString &b);

} // namespace QindaOffice::Calc::Names
