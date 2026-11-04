// SPDX-License-Identifier: GPL-3.0-or-later
// CalcEditing's wiring (calc_editing.h, M106, D-123): the actions of every
// group, their menus and their enabled states. The work of each group is in
// its own file.

#include "calc_editing.h"

#include "calc_host.h"
#include "spreadsheet_document.h"
#include "spreadsheet_item.h"
#include "standard_actions.h"

namespace QindaOffice::Apps::QindaCalc {

using Quick::ActionEntry;
using Quick::MenuNode;
namespace ActionId = Quick::ActionId;

CalcEditing::CalcEditing(CalcHost *host)
    : QObject(host)
    , m_host(host)
{
}

void CalcEditing::attachGrid(SpreadsheetItem *grid)
{
    connect(grid, &SpreadsheetItem::fillRequested, this,
            [this](const CalcEng::CellRange &source, const CalcEng::CellRange &extended, bool ctrl) {
                autoFillDragged(source, extended, ctrl);
            });
    connect(grid, &SpreadsheetItem::fillDoubleClicked, this,
            [this](const CalcEng::CellRange &source) { autoFillDoubleClicked(source); });
    connect(grid, &SpreadsheetItem::moveRequested, this,
            [this](const CalcEng::CellRange &source, const CalcEng::CellAddr &to, bool copy, bool insert) {
                moveDragged(source, to, copy, insert);
            });
}

void CalcEditing::createActions(Quick::ActionModel *model)
{
    createPasteActions(model);
    createFillActions(model);
    createCellsActions(model);
    createSelectActions(model);
    createGroupActions(model);
}

void CalcEditing::insertMenus(Quick::MenuTree *tree)
{
    // Edit ▸ Paste Special… after Paste; the Edit menu is the shell's.
    tree->insertInto(QStringLiteral("editMenu"), QString::fromLatin1(ActionId::kEditSelectAll),
                     MenuNode::action(QString::fromLatin1(ActionId::kCalcPasteSpecial)));
    insertFillMenus(tree);
    insertCellsMenus(tree);
    insertSelectMenus(tree);
}

void CalcEditing::sync(Quick::ActionModel *model)
{
    syncPaste(model);
    syncFill(model);
    syncCells(model);
    syncSelect(model);
    syncGroup(model);
}

} // namespace QindaOffice::Apps::QindaCalc
