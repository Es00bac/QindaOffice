// SPDX-License-Identifier: GPL-3.0-or-later
// CalcHost's M108 (D-125) wiring: the Data-tab tools create their commands
// here, join the Data menu and follow the cursor. Each tool's work is in its
// own file (calc_host_sort.cpp, calc_host_filter.cpp, …); this file only
// lists them, so a tool added later is one line.

#include "calc_host.h"

#include "calc_analysis.h"
#include "calc_queries.h"
#include "standard_actions.h"

namespace QindaOffice::Apps::QindaCalc {

using Quick::MenuNode;
namespace ActionId = Quick::ActionId;

void CalcHost::createDataM108Actions()
{
    createSortActions();
    createFilterActions();
    createAdvancedFilterActions();
    createSubtotalActions();
    m_analysis = new CalcAnalysis(this);
    m_analysis->createActions(actions());
    m_queries = new CalcQueries(this);
    m_queries->createActions(actions());
}

void CalcHost::insertDataM108Menus()
{
    const auto a = [](const char *id) { return MenuNode::action(QString::fromLatin1(id)); };
    Quick::MenuTree *tree = menuTree();
    tree->appendTo(QStringLiteral("calcDataMenu"), MenuNode::separator());
    tree->appendTo(QStringLiteral("calcDataMenu"), a(ActionId::kCalcSortCustom));
    tree->appendTo(QStringLiteral("calcDataMenu"), a(ActionId::kCalcFilterClear));
    tree->appendTo(QStringLiteral("calcDataMenu"), a(ActionId::kCalcFilterReapply));
    tree->appendTo(QStringLiteral("calcDataMenu"), a(ActionId::kCalcAdvancedFilter));
    tree->appendTo(QStringLiteral("calcDataMenu"),
                   MenuNode::submenu(QStringLiteral("calcFilterSelectionMenu"), tr("Filter by &Selection"),
                                     {a(ActionId::kCalcFilterSelectedValue), a(ActionId::kCalcFilterSelectedFill),
                                      a(ActionId::kCalcFilterSelectedFont), a(ActionId::kCalcFilterSelectedIcon)}));
    tree->appendTo(QStringLiteral("calcDataMenu"), MenuNode::separator());
    tree->appendTo(QStringLiteral("calcDataMenu"), a(ActionId::kCalcSubtotal));
    tree->appendTo(QStringLiteral("calcDataMenu"), a(ActionId::kCalcAutoOutline));
    tree->appendTo(QStringLiteral("calcDataMenu"), a(ActionId::kCalcClearOutline));
    tree->appendTo(QStringLiteral("calcDataMenu"), a(ActionId::kCalcOutlineSettings));
    m_analysis->insertMenus(tree);
    m_queries->insertMenus(tree);
}

void CalcHost::syncDataM108FromCursor()
{
    m_syncing = true;
    syncFilterActions();
    m_analysis->sync(actions(), !sheet().isChartSheet());
    m_queries->sync(actions(), !sheet().isChartSheet());
    m_syncing = false;
}

} // namespace QindaOffice::Apps::QindaCalc
