// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "selector.h"
#include "ooxml_package.h"
#include <QHash>
namespace QindaOffice::Calc::IO {
struct PatchManifest;
class DrawingIds;
// Import cache state before PivotTable layout verification. Unsupported data
// sources remain carried; no filter is applied until every connection resolves.
void readSelectorCaches(const Ooxml::Package &, Workbook &, const QHash<QString, qint32> &cacheIds,
                        QHash<QString, qint32> &cacheIndex, QHash<qint32, QString> &cacheReasons);
void validateSelectorConnections(Workbook &);
void attachSelectorFilters(Workbook &, PivotTable &);
void finishSelectorRead(const Ooxml::Package &, Workbook &, QStringList *warnings);
// Recognises a top-level native selector frame through MC wrappers, never a
// nested group member. Picture import must not claim its fallback image.
const Ooxml::XmlElement *findSelectorAnchor(const Ooxml::XmlElement &);
void planSelectorParts(const Workbook &, PatchManifest *);
bool applySelectorDrawings(QHash<QString, QByteArray> *, const PatchManifest &, DrawingIds &, int *drawingCount, QString *);
bool applySelectorParts(QHash<QString, QByteArray> *, const PatchManifest &, QString *);
}
