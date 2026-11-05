// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ooxml_package.h"
#include "cell_style.h"
#include <QByteArray>
#include <QString>
namespace QindaOffice::Calc { class Workbook; struct WorkbookSource; }
namespace QindaOffice::Calc::IO {
// The package that owns the relationship ids in source.themeXml. Explicit
// resources win even for an asset-free theme; carried-source fallback exists
// only for documents created before theme resources became native state.
struct ThemeResources {
    std::shared_ptr<const Ooxml::Package> package;
    QString themePart;
};
ThemeResources workbookThemeResources(const WorkbookSource &source);
QByteArray defaultThemeXml();
// One-time migration of old native recovery rules that lack theme-color identities.
void rehydrateThemeMetadata(Workbook &book);
// Apply XML whose relationship ids belong to resources, normalizing both
// together before changing the workbook. An empty owner means no assets.
bool setDocumentTheme(Workbook &book, const QByteArray &xml, const ThemeResources &resources,
                      QString *error = nullptr, const CellStyle *implicitDefaults = nullptr);
// Capture the theme's relationship graph as a standalone Office theme package.
// The XML may be edited later without changing the captured resource owners.
QByteArray captureThemeResources(const Ooxml::Package &package, const QString &themePart,
                                QString *error = nullptr);
bool importDocumentTheme(Workbook &book, const QString &path, QString *error = nullptr,
                         const CellStyle *implicitDefaults = nullptr);
// Replaces only the DrawingML effect/style matrix, retaining current colors
// and fonts. Both old and incoming relationship owners remain unambiguous.
bool setDocumentThemeEffects(Workbook &book, const QByteArray &xml, const ThemeResources &resources,
                             QString *error = nullptr, const CellStyle *implicitDefaults = nullptr);
bool importDocumentThemeEffects(Workbook &book, const QString &path, QString *error = nullptr,
                                const CellStyle *implicitDefaults = nullptr);
bool exportDocumentTheme(const Workbook &book, const QString &path, QString *error = nullptr);
}
