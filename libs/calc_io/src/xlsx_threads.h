// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QByteArray>
#include <QHash>
#include <QStringList>
namespace QindaOffice::Calc { class Workbook; }
namespace QindaOffice::Calc::IO {
struct PatchManifest;
// Reads the reduced source package already kept by WorkbookSource. Malformed
// thread metadata stays on the existing opaque carry path and yields a warning.
void readThreadedComments(Workbook *book, QStringList *warnings, bool onlyUnclaimed = false);
// Writes model-owned thread/person parts after carry, before atomic package save.
[[nodiscard]] bool applyThreadedComments(QHash<QString, QByteArray> *parts, const PatchManifest &manifest, QString *error);
}
