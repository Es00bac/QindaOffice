// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Read-only inventory of the CURRENT workbook, including retained drawing and
// connection parts. It never opens an external relationship or runs VBA.
// Object addresses belong to this workbook revision; discard them after edits.
#include "workbook.h"

namespace QindaOffice::Calc::IO {
struct InventoryCount {
    qint64 value = 0;
    bool complete = true; // false: value is a known lower bound, never an exact zero
    InventoryCount &operator+=(const InventoryCount &other) { value += other.value; complete = complete && other.complete; return *this; }
};
struct InventoryObject {
    enum class Kind { Chart, Image, FormControl, ActiveX, Shape, Group, Ole, Other, Selector };
    Kind kind = Kind::Other;
    QString key;
    QString name;
    QString title;
    QString description;
    bool decorative = false;
    bool metadataKnown = true;
    CellAddr cell; // invalid for absolute/unpositioned objects
    QString sourcePart;
    QList<int> sourcePath;
    int sourceObject = -1;
    QString parentKey; // grouped children are separate inspection items, not top-level objects
    int modelIndex = -1; // chart/image/shape list index, or -1 for an opaque object
};
struct SheetInventory {
    bool chartSheet = false;
    CellAddr lastCell{0, 0};
    InventoryCount cells, formulas, tables, pivots, charts, images, formControls, objects, comments, notes;
    QList<InventoryObject> drawingObjects;
    QStringList warnings;
};
struct WorkbookInventory {
    QList<SheetInventory> sheets;
    InventoryCount connections;
    QStringList warnings;
};
[[nodiscard]] WorkbookInventory workbookInventory(const Workbook &book);
// Hydrate pre-metadata recovery records using their retained source identities
// (or an unambiguous image-byte/anchor match). Never overwrite known edits.
void hydrateDrawingInfo(Workbook *book, QStringList *warnings = nullptr);
} // namespace QindaOffice::Calc::IO
