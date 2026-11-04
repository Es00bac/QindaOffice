// SPDX-License-Identifier: GPL-3.0-or-later
// Data ▸ Forecast Sheet and Data ▸ Data Analysis: their commands and the tool
// list (calc_analysis.h, M108, D-125). The dialogs' models are in
// calc_analysis_forecast.cpp and calc_analysis_fields.cpp.

#include "calc_analysis.h"

#include "calc_host.h"
#include "standard_actions.h"

#include "toolpak.h"

namespace QindaOffice::Apps::QindaCalc {

using Quick::ActionEntry;
namespace ActionId = Quick::ActionId;

CalcAnalysis::CalcAnalysis(CalcHost *host)
    : QObject(host)
    , m_host(host)
{
}

void CalcAnalysis::createActions(Quick::ActionModel *model)
{
    connect(model->add(QString::fromLatin1(ActionId::kCalcForecastSheet), tr("Forecast S&heet…"), {}, QStringLiteral("trending-up")),
            &ActionEntry::triggered, this, [this] {
                if (!m_host->m_syncing) {
                    emit forecastRequested();
                }
            });
    connect(model->add(QString::fromLatin1(ActionId::kCalcDataAnalysis), tr("Data A&nalysis…"), {}, QStringLiteral("chart-scatter")),
            &ActionEntry::triggered, this, [this] {
                if (!m_host->m_syncing) {
                    emit dataAnalysisRequested();
                }
            });
}

void CalcAnalysis::insertMenus(Quick::MenuTree *tree)
{
    // AGENT-GUARD: the Data menu is one of the merged QindaCalc tree's views
    // (the panel exports it); two entries here, the rest of the Forecast and
    // Analyze groups' reach is the ribbon (the menu budget, D-125).
    tree->appendTo(QStringLiteral("calcDataMenu"), Quick::MenuNode::separator());
    tree->appendTo(QStringLiteral("calcDataMenu"), Quick::MenuNode::action(QString::fromLatin1(ActionId::kCalcForecastSheet)));
    tree->appendTo(QStringLiteral("calcDataMenu"), Quick::MenuNode::action(QString::fromLatin1(ActionId::kCalcDataAnalysis)));
}

void CalcAnalysis::sync(Quick::ActionModel *model, bool worksheet)
{
    // Both write a sheet; a chart sheet has no cells to read or to write.
    model->setEnabled(QString::fromLatin1(ActionId::kCalcForecastSheet), worksheet);
    model->setEnabled(QString::fromLatin1(ActionId::kCalcDataAnalysis), worksheet);
}

QStringList CalcAnalysis::toolNames() const
{
    QStringList names;
    for (int i = 0; i < CalcEng::ToolPak::kToolCount; ++i) {
        names.append(CalcEng::ToolPak::toolName(CalcEng::ToolPak::Tool(i)));
    }
    return names;
}

} // namespace QindaOffice::Apps::QindaCalc
