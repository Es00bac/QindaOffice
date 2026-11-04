// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The tables the chart commands share (calc_charts.cpp, calc_charts_actions.cpp;
// M105, D-122): which action id is which axis, gridline, label position or
// legend placement. Internal to the QindaCalc chart controller.

#include "standard_actions.h"

#include "chart_doc.h"

#include <QObject>
#include <QString>

namespace QindaOffice::Apps::QindaCalc::ChartTables {

namespace Chart = QindaOffice::Chart;
namespace ActionId = QindaOffice::Quick::ActionId;

struct RoleId {
    const char *id;
    Chart::AxisRole role;
    const char *text;
};
inline const RoleId kAxes[] = {
    {ActionId::kCalcChartAxisPrimaryH, Chart::AxisRole::PrimaryHorizontal, QT_TR_NOOP("Primary &Horizontal")},
    {ActionId::kCalcChartAxisPrimaryV, Chart::AxisRole::PrimaryVertical, QT_TR_NOOP("Primary &Vertical")},
    {ActionId::kCalcChartAxisSecondaryH, Chart::AxisRole::SecondaryHorizontal, QT_TR_NOOP("Secondary H&orizontal")},
    {ActionId::kCalcChartAxisSecondaryV, Chart::AxisRole::SecondaryVertical, QT_TR_NOOP("Secondary V&ertical")}};
inline const RoleId kAxisTitles[] = {
    {ActionId::kCalcChartAxisTitlePrimaryH, Chart::AxisRole::PrimaryHorizontal, QT_TR_NOOP("Primary &Horizontal")},
    {ActionId::kCalcChartAxisTitlePrimaryV, Chart::AxisRole::PrimaryVertical, QT_TR_NOOP("Primary &Vertical")},
    {ActionId::kCalcChartAxisTitleSecondaryH, Chart::AxisRole::SecondaryHorizontal, QT_TR_NOOP("Secondary H&orizontal")},
    {ActionId::kCalcChartAxisTitleSecondaryV, Chart::AxisRole::SecondaryVertical, QT_TR_NOOP("Secondary V&ertical")}};
// Excel's "Horizontal gridlines" are the lines of the VERTICAL axis and the reverse.
struct GridId {
    const char *id;
    Chart::AxisRole role;
    bool major;
    const char *text;
};
inline const GridId kGrids[] = {
    {ActionId::kCalcChartGridMajorH, Chart::AxisRole::PrimaryVertical, true, QT_TR_NOOP("Primary Major &Horizontal")},
    {ActionId::kCalcChartGridMajorV, Chart::AxisRole::PrimaryHorizontal, true, QT_TR_NOOP("Primary Major &Vertical")},
    {ActionId::kCalcChartGridMinorH, Chart::AxisRole::PrimaryVertical, false, QT_TR_NOOP("Primary Minor H&orizontal")},
    {ActionId::kCalcChartGridMinorV, Chart::AxisRole::PrimaryHorizontal, false, QT_TR_NOOP("Primary Minor V&ertical")}};
struct LabelId {
    const char *id;
    const char *position; // "" = none
    const char *text;
};
inline const LabelId kLabels[] = {
    {ActionId::kCalcChartLabelsNone, "", QT_TR_NOOP("&None")},
    {ActionId::kCalcChartLabelsCenter, "ctr", QT_TR_NOOP("&Center")},
    {ActionId::kCalcChartLabelsInsideEnd, "inEnd", QT_TR_NOOP("&Inside End")},
    {ActionId::kCalcChartLabelsInsideBase, "inBase", QT_TR_NOOP("Inside &Base")},
    {ActionId::kCalcChartLabelsOutsideEnd, "outEnd", QT_TR_NOOP("&Outside End")},
    {ActionId::kCalcChartLabelsBestFit, "bestFit", QT_TR_NOOP("Best &Fit")},
    {ActionId::kCalcChartLabelsLeft, "l", QT_TR_NOOP("&Left")},
    {ActionId::kCalcChartLabelsRight, "r", QT_TR_NOOP("&Right")},
    {ActionId::kCalcChartLabelsAbove, "t", QT_TR_NOOP("&Above")},
    {ActionId::kCalcChartLabelsBelow, "b", QT_TR_NOOP("Be&low")}};
struct LegendId {
    const char *id;
    Chart::LegendMode mode;
    const char *position;
    const char *text;
};
inline const LegendId kLegends[] = {
    {ActionId::kCalcChartLegendNone, Chart::LegendMode::None, "", QT_TR_NOOP("&None")},
    {ActionId::kCalcChartLegendRight, Chart::LegendMode::Right, "r", QT_TR_NOOP("&Right")},
    {ActionId::kCalcChartLegendTop, Chart::LegendMode::Top, "t", QT_TR_NOOP("&Top")},
    {ActionId::kCalcChartLegendLeft, Chart::LegendMode::Left, "l", QT_TR_NOOP("&Left")},
    {ActionId::kCalcChartLegendBottom, Chart::LegendMode::Bottom, "b", QT_TR_NOOP("&Bottom")}};

inline QString id(const char *text)
{
    return QString::fromLatin1(text);
}

} // namespace QindaOffice::Apps::QindaCalc::ChartTables
