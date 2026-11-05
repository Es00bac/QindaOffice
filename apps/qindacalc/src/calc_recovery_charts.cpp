// SPDX-License-Identifier: GPL-3.0-or-later
// The charts of the crash-recovery payload (calc_recovery_charts.h).

#include "calc_recovery_charts.h"

#include "ooxml_xml.h"

#include <QJsonArray>

namespace CalcEng = QindaOffice::Calc;
namespace QindaOffice::Apps::QindaCalc {

QJsonObject chartToJson(const CalcEng::ChartSpec &chart)
{
    QJsonArray series;
    for (const CalcEng::ChartSeriesSpec &ser : chart.series) {
        series.append(QJsonObject{{QStringLiteral("name"), ser.name},
                                  {QStringLiteral("cat"), ser.catRange},
                                  {QStringLiteral("val"), ser.valRange}});
    }
    QJsonObject object{
        {QStringLiteral("kind"), int(chart.kind)},
        {QStringLiteral("title"), chart.title},
        {QStringLiteral("range"), chart.rangeText},
        {QStringLiteral("headerH"), chart.headerH},
        {QStringLiteral("headerV"), chart.headerV},
        {QStringLiteral("series"), series},
        {QStringLiteral("sheet"), chart.sheet},
        {QStringLiteral("row"), chart.anchorRow},
        {QStringLiteral("col"), chart.anchorCol},
        {QStringLiteral("w"), chart.widthPx},
        {QStringLiteral("h"), chart.heightPx},
        {QStringLiteral("pivotSource"), chart.pivotSource}, // M112: linked editable PivotChart
        {QStringLiteral("offsetX"), chart.offsetX},         // M105 (D-122): the DrawingML chart and where it sits
        {QStringLiteral("offsetY"), chart.offsetY},
        {QStringLiteral("geometryEdited"), chart.geometryEdited},
        {QStringLiteral("info"), CalcEng::drawingInfoToJson(chart.info)},
    };
    if (chart.part && chart.part->tree) {
        // The tree is the chart: recovered as written (an edit's undo history
        // is not recovered, the document is).
        object.insert(QStringLiteral("part"), Ooxml::serializeFragment(*chart.part->tree));
        object.insert(QStringLiteral("partSource"), chart.part->sourcePart);
        object.insert(QStringLiteral("partSheet"), chart.part->sourceSheet);
        object.insert(QStringLiteral("partObject"), int(chart.part->sourceObject));
        object.insert(QStringLiteral("partEdited"), chart.part->edited);
    }
    return object;
}

CalcEng::ChartSpec chartFromJson(const QJsonObject &object)
{
    CalcEng::ChartSpec chart;
    chart.kind = CalcEng::ChartSpec::Kind(
        qBound(0, object.value(QStringLiteral("kind")).toInt(0), int(CalcEng::ChartSpec::Kind::Scatter)));
    chart.title = object.value(QStringLiteral("title")).toString();
    chart.rangeText = object.value(QStringLiteral("range")).toString();
    chart.headerH = object.value(QStringLiteral("headerH")).toBool(false);
    chart.headerV = object.value(QStringLiteral("headerV")).toBool(false);
    for (const QJsonValue &entry : object.value(QStringLiteral("series")).toArray()) {
        const QJsonObject ser = entry.toObject();
        chart.series.append(CalcEng::ChartSeriesSpec{
            ser.value(QStringLiteral("name")).toString(),
            ser.value(QStringLiteral("cat")).toString(),
            ser.value(QStringLiteral("val")).toString()});
    }
    chart.sheet = object.value(QStringLiteral("sheet")).toInt(0);
    chart.anchorRow = object.value(QStringLiteral("row")).toInt(0);
    chart.anchorCol = object.value(QStringLiteral("col")).toInt(0);
    chart.widthPx = object.value(QStringLiteral("w")).toInt(480);
    chart.heightPx = object.value(QStringLiteral("h")).toInt(320);
    chart.pivotSource = object.value(QStringLiteral("pivotSource")).toString();
    chart.offsetX = object.value(QStringLiteral("offsetX")).toInt(0);
    chart.offsetY = object.value(QStringLiteral("offsetY")).toInt(0);
    chart.geometryEdited = object.value(QStringLiteral("geometryEdited")).toBool(false);
    chart.info = CalcEng::drawingInfoFromJson(object.value(QStringLiteral("info")).toObject());
    if (object.contains(QStringLiteral("part"))) {
        CalcEng::ChartPart part;
        part.tree = Ooxml::parseFragment(object.value(QStringLiteral("part")).toString());
        if (part.tree) {
            part.sourcePart = object.value(QStringLiteral("partSource")).toString();
            part.sourceSheet = object.value(QStringLiteral("partSheet")).toString();
            part.sourceObject = qint32(object.value(QStringLiteral("partObject")).toInt(-1));
            part.edited = object.value(QStringLiteral("partEdited")).toBool(false);
            chart.part = std::make_shared<const CalcEng::ChartPart>(part);
        }
    }
    return chart;
}

} // namespace QindaOffice::Apps::QindaCalc
