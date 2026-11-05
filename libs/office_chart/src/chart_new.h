// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A chart made here, written as Excel writes one (M105, D-122): the
// c:chartSpace of any kind in the catalogue (chart_catalog.h) with Excel's
// default look — flat 2013+ style, light-grey gridlines and borders, the
// legend at the bottom, the accent colours of the theme — series that are
// formulas into the workbook with caches holding what they showed, and the
// axes (and secondary axes for the stock volume variants) the kind needs.
//
// AGENT-GUARD: every element is placed through the schema order tables
// (chart_xml.h); a generated chart is validated against dml-chart.xsd in
// tests/office_chart (a part out of order is the defect Excel reports as
// "We found a problem with some content").

#include "chart_catalog.h"

#include "ooxml_xml.h"

#include <QList>
#include <QString>
#include <QStringList>

namespace QindaOffice::Chart {

struct NewSeries {
    QString name;                // typed name, used when `nameFormula` is empty
    QString nameFormula;         // Sheet1!$B$1
    QString categoryFormula;     // Sheet1!$A$2:$A$5
    QString valueFormula;        // Sheet1!$B$2:$B$5
    QString xFormula;            // scatter and bubble: the x values
    QString sizeFormula;         // bubble: the sizes
    // What the formulas showed (the caches).
    QStringList categories;
    QList<QStringList> outerLevels; // nearest parent first
    bool categoriesNumeric = false;
    QString categoryFormat;
    QList<double> values;
    QString valueFormat;
    QList<double> xValues;
    QList<double> sizes;
    std::optional<ModernOptions> modern; // absent inherits NewChart::modern
};

struct NewChart {
    ModernOptions modern;
    QString kindId = QStringLiteral("column.clustered");
    QString title;               // "" = no title
    QString legendPosition = QStringLiteral("b"); // "" = no legend
    QList<NewSeries> series;
    bool date1904 = false;
};

// The c:chartSpace of `spec`; nullptr for an unknown kind or no series.
[[nodiscard]] Ooxml::XmlElementPtr newChartSpace(const NewChart &spec);

// The plot area for a kind with the given series — the building block
// Change Chart Type uses to rebuild one plot (chart_doc.h).
[[nodiscard]] QString defaultLegendPosition(const ChartKind &kind);

} // namespace QindaOffice::Chart
