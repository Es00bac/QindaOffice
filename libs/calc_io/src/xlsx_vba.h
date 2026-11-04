// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Macro workbooks' VBA projects (M114, D-131) between the package and the
// model (Workbook::vba, vba_store.h), through vba_project:
//
//   - read: the workbook part's vbaProject relationship names
//     xl/vbaProject.bin; its modules become Workbook::vba (Editable, or
//     ReadOnly when locked for viewing or in a code page this build cannot
//     write back, or Unreadable with the reason). The file itself stays in
//     the carried package (D-075) — nothing else keeps a copy.
//   - write: a project whose code changed (`vba.edited`) is written again
//     over the source's file (references, designers and protection kept)
//     into the post-pass manifest; the carry stage then leaves the source's
//     project — and its now-invalid digital signature — behind. An untouched
//     project is carried byte for byte as before.
//
// AGENT-CONTRACT: readWorkbookFeatures (xlsx_read_features.cpp) calls
// readVbaProject; an unreadable project is said by the model (state
// Unreadable and its note: QindaCalc's message bar and editor), not as an
// open warning. xlsx_write.cpp fills PatchManifest::vbaProject through
// vbaProjectForSave; xlsx_post.cpp places it (applyVbaProject) and
// xlsx_carry_book.cpp skips the source's project while one is written.

#include "xlsx_manifest.h"

#include <QByteArray>
#include <QHash>
#include <QStringList>

namespace QXlsx {
class ZipReader;
}

namespace QindaOffice::Calc {
class Workbook;
}

namespace QindaOffice::Calc::IO {

void readVbaProject(QXlsx::ZipReader &zip, Workbook *wb);

// The vbaProject.bin a save writes for `wb` (empty: carry the source's, or
// there is no project); false with `*error` when an edited project cannot
// be written (the save then fails rather than lose the edits).
[[nodiscard]] bool vbaProjectForSave(const Workbook &wb, bool macroEnabled, QByteArray *out, QString *error);

// The written project as xl/vbaProject.bin, its content type and the
// workbook's relationship to it; no-op without one.
[[nodiscard]] bool applyVbaProject(QHash<QString, QByteArray> *parts, const PatchManifest &manifest, QString *error);

// The VBA project file inside a carried package (empty when there is none).
[[nodiscard]] QByteArray carriedVbaProject(const QByteArray &carried);

} // namespace QindaOffice::Calc::IO
