// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A workbook's VBA project as the document holds it (M114, D-131): the
// modules' names, kinds and source text. calc_io fills it from
// xl/vbaProject.bin (vba_project reads the file) and writes it back only
// when `edited` — a project nobody changed is carried byte for byte from
// the source package (WorkbookSource::carried, D-075). The editor, the
// macro runtime (calc_vba) and the recovery journal work on this; undo
// snapshots carry it like the sheets.
//
// AGENT-CONTRACT: `code` is the module's whole stored text with '\n' line
// ends — the Attribute lines Office keeps at the top of a module and after
// a procedure's first line included (vba_runtime's vba_source.h hides them
// from the editor and puts them back). `name` is the module's VBA name;
// a Document module's name is the codeName of the workbook
// (WorkbookSource::codeName) or of a sheet (SheetSource::codeName).

#include <QList>
#include <QString>

namespace QindaOffice::Calc {

struct VbaModuleSource {
    enum class Kind : quint8 { Standard, Class, Document, Form };
    QString name;
    Kind kind = Kind::Standard;
    QString code;
    bool operator==(const VbaModuleSource &) const = default;
};

struct WorkbookVba {
    enum class State : quint8 {
        None,     // no VBA project
        Editable, // read (or made here); the code may change
        ReadOnly, // shown and run, never written: locked for viewing, or a
                  // code page this build cannot write back
        Unreadable, // the project could not be read: carried as it is
    };
    State state = State::None;
    QString note;            // why it is ReadOnly or Unreadable, for the editor
    bool edited = false;     // a save writes `modules` instead of carrying the source's file
    QString projectName = QStringLiteral("VBAProject");
    quint16 codePage = 1252;
    QList<VbaModuleSource> modules;

    [[nodiscard]] bool present() const { return state != State::None; }
    [[nodiscard]] bool runnable() const { return state == State::Editable || state == State::ReadOnly; }
    // The module of that name (VBA names compare without case), or nullptr.
    [[nodiscard]] const VbaModuleSource *module(const QString &name) const
    {
        for (const VbaModuleSource &m : modules) {
            if (m.name.compare(name, Qt::CaseInsensitive) == 0) return &m;
        }
        return nullptr;
    }
    bool operator==(const WorkbookVba &) const = default;
};

} // namespace QindaOffice::Calc
