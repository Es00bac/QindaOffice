// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A module's stored text and what the Visual Basic editor shows (M114,
// D-131). Office keeps lines the editor hides: a class or form header
// (VERSION … END) and `Attribute VB_…` lines at the top, and per-procedure
// attributes right after a procedure's first line — the Macro Options'
// description (`Attribute Macro1.VB_Description = "…"`) and shortcut
// (`Attribute Macro1.VB_ProcData.VB_Invoke_Func = "k\n14"`). The editor
// edits the visible code; merging puts the hidden lines back, so a save
// keeps what Office wrote.

#include <QString>
#include <QStringList>

#include <optional>

namespace QindaOffice::Vba {

enum class NewModuleKind { Standard, Class, Workbook, Worksheet };

// The text the editor shows ('\n' line ends).
[[nodiscard]] QString visibleCode(const QString &stored);
// `visible` with `stored`'s header and the attributes of procedures that
// still exist; a renamed or deleted procedure's attributes go.
[[nodiscard]] QString mergeVisibleCode(const QString &stored, const QString &visible);
// A new module's stored text, as Excel writes one.
[[nodiscard]] QString newModuleCode(NewModuleKind kind, const QString &name);

struct MacroOptions {
    QString description;
    QChar shortcut; // a letter; upper case = Ctrl+Shift; null = none
};
[[nodiscard]] MacroOptions macroOptions(const QString &stored, const QString &procedure);
[[nodiscard]] QString withMacroOptions(const QString &stored, const QString &procedure, const MacroOptions &options);

// The 0-based [first, last] stored lines of `procedure` (its declaration
// to its End line, attribute lines included); nullopt when it is absent.
[[nodiscard]] std::optional<QPair<int, int>> procedureLines(const QString &stored, const QString &procedure);
// `stored` without `procedure`.
[[nodiscard]] QString withoutProcedure(const QString &stored, const QString &procedure);
// `stored` with `text` appended as a new procedure (a blank line before).
[[nodiscard]] QString withProcedure(const QString &stored, const QString &text);

} // namespace QindaOffice::Vba
