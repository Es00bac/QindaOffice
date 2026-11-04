// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The decompressed `dir` stream of a VBA project ([MS-OVBA] 2.3.4.2) and
// the PROJECT / PROJECTwm streams (2.3.1, 2.3.3) — internal to vba_project.
//
// `dir` is a run of records: Id (2 bytes), Size (4 bytes), Size bytes —
// with one exception, PROJECTVERSION (0x0009), whose Size field is 4 but
// which carries 6 bytes. The records before PROJECTMODULES (0x000F) are the
// project information and references; they are kept as one verbatim block
// (`head`), so a rewrite never disturbs a reference it does not understand.

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace QindaOffice::Vba::Detail {

struct DirModule {
    QByteArray name;            // MODULENAME (MBCS)
    QString nameUnicode;        // MODULENAMEUNICODE; empty when absent
    QByteArray streamName;      // MODULESTREAMNAME (MBCS)
    QString streamNameUnicode;
    QByteArray docString;
    QString docStringUnicode;
    quint32 textOffset = 0;
    quint32 helpContext = 0;
    bool procedural = true;     // MODULETYPE 0x0021 (else 0x0022: class, document, designer)
    bool readOnly = false;
    bool isPrivate = false;
};

struct DirInfo {
    QByteArray head;            // PROJECTINFORMATION + PROJECTREFERENCES, verbatim
    quint16 codePage = 1252;
    QByteArray projectName;     // MBCS
    QList<DirModule> modules;
};

[[nodiscard]] bool parseDir(const QByteArray &dir, DirInfo *out, QString *error);
// The decompressed stream: `head`, the module records, the terminator.
[[nodiscard]] QByteArray writeDir(const DirInfo &info);
// A new project's information and references, the way Excel writes them:
// Win32, LCID 0x0409, `codePage`, the name, no doc string or help file, the
// stdole and Office references.
[[nodiscard]] QByteArray defaultDirHead(quint16 codePage, const QByteArray &projectName);

// The PROJECT stream as decoded lines (CRLF-separated), and what they say.
struct ProjectText {
    QStringList lines;
    QHash<QString, QString> kinds;   // upper-case module name -> "Document" | "Module" | "Class" | "BaseClass"
    QHash<QString, QString> moduleLines; // upper-case module name -> its line as written
    QString id;                      // the ID line's value with quotes, e.g. "{…}"
    bool locked = false;
};
[[nodiscard]] ProjectText parseProjectText(const QString &text);
// The PROJECT text for `modules` (name, kind keyword) over `source` (empty:
// a new project with id `projectId` and Excel's default lines).
[[nodiscard]] QString writeProjectText(const ProjectText &source, const QList<QPair<QString, QString>> &modules,
                                       const QString &projectName, const QByteArray &projectIdMbcs);
// PROJECTwm: each module's MBCS name and UTF-16 name, NUL-terminated.
[[nodiscard]] QByteArray writeNameMap(const QList<QPair<QByteArray, QString>> &names);

} // namespace QindaOffice::Vba::Detail
