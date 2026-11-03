// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Defined names as Formulas ▸ Name Manager shows and edits them (M104,
// D-121): one list over the engine's two stores (the workbook's plain range
// names and the DefinedName list — scoped, constant, formula and LAMBDA
// names, with their comments), Excel's rules for what a name may be, the
// edits (New, Edit, Delete — a rename follows into the formulas that use the
// name), Create from Selection and the lookups Use in Formula / Paste Names
// need.
//
// AGENT-CONTRACT (with apps/qindacalc calc_formulas_names.cpp): every edit
// here is a plain mutation of the workbook; the document wraps one in a
// snapshot step. A name made or edited here is a DefinedName whose body is
// stored as Excel stores it — relative references counted as if the name
// were used in A1 (D-078, shiftNodeWrapped) — while `refersTo` in a NameEntry
// is what the dialog shows and takes: the body as read from the active cell
// (relative references moved to it), with its "=".
// A name that was one of the workbook's plain range names becomes a
// DefinedName when it is edited; deleting removes it from whichever store
// holds it. A table is listed (Excel lists tables among the names) and is
// changed only through Table Design.

#include "workbook.h"

#include <QList>
#include <QString>

namespace QindaOffice::Calc {

struct NameEntry {
    QString name;
    qint32 scope = -1;    // -1: the workbook; else the sheet's index
    QString refersTo;     // "=Sheet1!$A$1:$A$9", "=0.075", "=LAMBDA(x,x*2)"
    QString comment;
    bool hidden = false;
    bool isTable = false; // a table's name: shown, not edited here

    // What listNames fills in.
    QString scopeName;    // "Workbook" or the sheet's name
    QString value;        // the current value as Name Manager shows it
    bool hasError = false; // the name's value is an error, or its body cannot be read
};

// Every visible name of the workbook (hidden names — Solver's — and the
// engine's built-ins are left out) and every table, ordered by name, with
// the value each has where the active cell sits and the references read from
// there.
[[nodiscard]] QList<NameEntry> listNames(const Workbook &book, qint32 activeSheet, const CellAddr &activeCell);

// Why `name` cannot be a name in `scope`: Excel's rules (letters, digits,
// underscores and periods; starts with a letter, underscore or backslash; no
// spaces; not a cell reference in A1 or R1C1 style; at most 255 characters;
// not already a name in that scope or a table's), or an empty string. When
// editing, `ownScope` / `ownName` name the entry being changed, which does
// not clash with itself.
[[nodiscard]] QString nameProblem(const Workbook &book, const QString &name, qint32 scope,
                                  const QString &ownName = {}, qint32 ownScope = -2);
// Why `refersTo` cannot be a name's body (empty, does not parse), or "".
[[nodiscard]] QString refersToProblem(const QString &refersTo);

// New Name: false with `*error`. `at` is the active cell relative references
// are counted from.
bool addName(Workbook &book, const NameEntry &entry, const CellAddr &at, QString *error);
// Edit Name: changes the entry (oldName, scope) to `entry` (its scope is
// kept). A different name is followed into every formula that uses the old
// one — cells, other names, conditional formats and validations.
bool editName(Workbook &book, const QString &oldName, qint32 scope, const NameEntry &entry, const CellAddr &at,
              QString *error);
// Delete: formulas that used it show #NAME?, as in Excel.
bool deleteName(Workbook &book, const QString &name, qint32 scope);

// Create from Selection: the names a block's labels make and what each refers
// to. Per checked side, the cells of that edge are the labels and the rest of
// their column (top / bottom row) or row (left / right column) is the data;
// the corner cells of two checked sides are not labels. A label becomes a
// name as Excel makes it (spaces and other characters to underscores, a
// leading underscore when it starts with a digit or reads as a reference); a
// blank label, or one that cannot be made a name, is skipped.
struct CreateNamesSides {
    bool top = false;
    bool left = false;
    bool bottom = false;
    bool right = false;
};
[[nodiscard]] QList<NameEntry> namesFromSelection(const Workbook &book, qint32 sheet, const CellRange &selection,
                                                  const CreateNamesSides &sides, QStringList *skipped = nullptr);
// A label as a name; empty when nothing usable is left.
[[nodiscard]] QString nameFromLabel(const QString &label);

// The one area a name stands for, when its body is a reference: where Go To
// and the name box take you. Relative references are read from `at`. A name
// on `sheet` wins over a workbook-wide one.
[[nodiscard]] std::optional<RangeRef> nameRangeTarget(const Workbook &book, const QString &name, qint32 sheet,
                                                      const CellAddr &at);

// Paste List: the names as rows of {name, refersTo}, for the sheet to hold.
[[nodiscard]] QList<QPair<QString, QString>> pasteListRows(const Workbook &book, qint32 sheet, const CellAddr &at);

} // namespace QindaOffice::Calc
