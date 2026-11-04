// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A VBA project as Office stores it (M114, D-131): [MS-OVBA] over an MS-CFB
// compound file — xl/vbaProject.bin in a macro workbook. readProject() gives
// the modules' names, kinds and source code; writeProject() writes a project
// whose code changed, the way MS-OVBA tells a writer to:
//
//   - VBA/_VBA_PROJECT is CC 61 FF FF 00 00 00 — version 0xFFFF and no
//     performance cache, so Office compiles the project again from source;
//   - every module stream is its compressed source (MODULEOFFSET 0), and
//     VBA/__SRP_* (compiled state) streams are dropped;
//   - VBA/dir keeps the source's project information and references byte for
//     byte and lists the modules as they now are;
//   - PROJECT keeps every line but the module lines (rewritten in module
//     order, an existing module's line as it was) and drops [Workspace]
//     entries of removed modules; PROJECTwm is rewritten;
//   - every other storage and stream — UserForm designers, PROJECTlk — is
//     kept as read.
//
// Without a source a new project is made with Excel's defaults (code page
// 1252, the stdole and Office references, no protection).
//
// AGENT-CONTRACT: calc_io calls these with the bytes of xl/vbaProject.bin;
// a project nobody edited is never passed to writeProject (it is carried
// byte for byte, D-075). The input is untrusted: every failure is an error
// string, never an assertion.

#include <QByteArray>
#include <QList>
#include <QString>

namespace QindaOffice::Vba {

enum class ModuleKind : quint8 { Standard, Class, Document, Form };

struct Module {
    QString name;
    QString streamName;     // the module's stream in VBA/ (usually its name)
    ModuleKind kind = ModuleKind::Standard;
    QString code;           // the source with its Attribute lines, '\n' line ends
    QString docString;
    quint32 helpContext = 0;
    bool readOnly = false;
    bool isPrivate = false;
    bool operator==(const Module &) const = default;
};

struct Project {
    QString name = QStringLiteral("VBAProject");
    quint16 codePage = 1252;
    // "Lock project for viewing" (PROJECT CMG fUserProtected, or GC not
    // visible): the code is not shown or changed.
    bool locked = false;
    QList<Module> modules;
    bool operator==(const Project &) const = default;
};

// False with `*error` when `bin` is not a readable VBA project. A project
// in a code page this build cannot convert reads with `*writable` false.
[[nodiscard]] bool readProject(const QByteArray &bin, Project *out, QString *error, bool *writable = nullptr);

// `project` as a vbaProject.bin; `source` is the file it was read from
// (empty for a new project). False with `*error` when a module name is not
// a VBA identifier, two modules share a name, a name or the code has no
// form in the project's code page, or `source` cannot be read.
[[nodiscard]] bool writeProject(const Project &project, const QByteArray &source, QByteArray *out, QString *error);

// A valid VBA module name: a letter, then letters, digits and underscores,
// at most 31 characters (a stream name must fit MS-CFB's limit).
[[nodiscard]] bool isModuleName(const QString &name);

} // namespace QindaOffice::Vba
