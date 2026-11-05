// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "shape_spec.h"
#include "ooxml_package.h"
#include "xlsx_manifest.h"
namespace QindaOffice::Calc::IO {
class DrawingIds;
// Unsupported or unresolved assets leave the complete original anchor in
// the carry path. No external resource is fetched while reading a workbook.
bool readShapeAnchor(const Ooxml::XmlElement &, const Sheet &, const Ooxml::Package &,
                     const QString &drawingPart, ShapeSpec *);
bool applyShapePatches(QHash<QString, QByteArray> *, const QList<PatchManifest::ShapePatch> &,
                       DrawingIds &, int *drawingCount, int *mediaCount, QString *error);
}
