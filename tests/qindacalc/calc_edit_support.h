// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Shared by the M106 (D-123) window tests (tst_calc_edit_ui, tst_calc_group_ui): cells read
// back, the selection set, points of the grid in window pixels, the selection's border dragged,
// Ctrl+click, and the sheet tabs clicked with modifiers.

#include "calc_m78_support.h"

#include "sheet.h"

#include <QUndoStack>

namespace CalcTest::M106Edit {

namespace Calc = QindaOffice::Calc;
using namespace CalcTest;

inline QString shown(Scene &scene, int row, int col, int sheet = 0)
{
    return Calc::toText(scene.doc->workbook()->cellValue(sheet, row, col));
}

inline QString input(Scene &scene, int row, int col)
{
    return scene.doc->inputTextAt({row, col});
}

inline void select(Scene &scene, int row0, int col0, int row1, int col1)
{
    scene.grid->setCursorCell(row0, col0, false);
    scene.grid->setCursorCell(row1, col1, true);
}

inline QPoint at(Scene &scene, const QPointF &itemPos)
{
    return scene.grid->mapToScene(itemPos).toPoint();
}

inline QPoint centre(Scene &scene, int row, int col)
{
    return at(scene, scene.grid->rangeItemRect(row, col, row, col).center());
}

// The middle of the selection's left border, level with its first row.
inline QPoint borderOf(Scene &scene, int row0, int col0, int row1, int col1)
{
    const QRectF rect = scene.grid->rangeItemRect(row0, col0, row1, col1);
    const QRectF first = scene.grid->rangeItemRect(row0, col0, row0, col0);
    return at(scene, QPointF(rect.left(), first.center().y()));
}

inline void dragBorder(Scene &scene, const QPoint &from, int toRow, int toCol, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    const QPoint to = centre(scene, toRow, toCol);
    QTest::mousePress(scene.window, Qt::LeftButton, Qt::NoModifier, from);
    for (int step = 1; step <= 6; ++step) {
        QTest::mouseMove(scene.window, from + (to - from) * step / 6);
    }
    QTest::mouseRelease(scene.window, Qt::LeftButton, modifiers, to);
}

inline void ctrlClick(Scene &scene, int row, int col)
{
    QTest::mouseClick(scene.window, Qt::LeftButton, Qt::ControlModifier, centre(scene, row, col));
}

inline bool isBold(Scene &scene, int row, int col, int sheet = 0)
{
    const Calc::Sheet &s = scene.doc->workbook()->sheetAt(sheet);
    const Calc::CellStyle *style = scene.doc->workbook()->style(s.styleIdAt({row, col}));
    return style != nullptr && style->bold;
}

// The centre of a sheet tab in window pixels.
inline QPoint tabCentre(Scene &scene, int index)
{
    QQuickItem *tab = scene.item(QStringLiteral("tab_%1").arg(index));
    return tab != nullptr ? tab->mapToScene(QPointF(tab->width() / 2, tab->height() / 2)).toPoint() : QPoint();
}

inline void clickTab(Scene &scene, int index, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QTest::mouseClick(scene.window, Qt::LeftButton, modifiers, tabCentre(scene, index));
}

// Three sheets, the first on show.
inline void threeSheets(Scene &scene)
{
    scene.doc->insertSheet(QStringLiteral("Two"));
    scene.doc->insertSheet(QStringLiteral("Three"));
    scene.host.setActiveSheet(0);
    scene.doc->undoStack()->clear();
}

} // namespace CalcTest::M106Edit
