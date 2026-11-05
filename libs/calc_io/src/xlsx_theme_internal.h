// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QByteArray>
#include <QHash>
#include <QString>
namespace QindaOffice::Calc { class Workbook; struct WorkbookSource; }
namespace QindaOffice::Calc::IO {
struct PatchManifest;
void refreshThemeColorCriteria(Workbook &book, const QByteArray &oldTheme, const QByteArray &newTheme);
bool readThemeResources(const QString &packagePath, WorkbookSource *source, QString *error);
// Final theme pass: author current XML and bind its explicit resource owner
// into the output package without borrowing stale carried relationship ids.
bool applyThemeResources(QHash<QString, QByteArray> *parts, const PatchManifest &manifest, QString *error);
}
