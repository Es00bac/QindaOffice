// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ooxml_package.h"
namespace QindaOffice::Calc { struct WorkbookSource; }
namespace QindaOffice::Calc::IO {
// An isolated drawing follows only its own image/hyperlink relationships.
// External targets are preserved as links, never fetched by these functions.
bool drawingFragmentRelationships(const Ooxml::XmlElement &, const Ooxml::Package &,
                                   const QString &owner, QString *error, bool externalImages = false);
// Materialize source theme values and copy only referenced matrix assets.
// Mutates the caller's private clone/writer; no live workbook is touched.
bool freezeDrawingTheme(Ooxml::XmlElement &, const WorkbookSource &, Ooxml::PackageWriter &,
                         const QString &owner, QString *error);
}
