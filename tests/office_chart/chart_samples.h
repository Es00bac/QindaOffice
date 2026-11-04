// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Sample charts for the office_chart gates (M105, D-122): the data each
// family of the catalogue is drawn from, as NewChart specs with formulas
// into a "Sheet1" and the caches those cells would hold.

#include "chart_new.h"

namespace QindaOffice::Test::ChartSamples {

using namespace QindaOffice::Chart;

inline NewSeries categorySeries(const QString &name, const QString &column, const QStringList &categories,
                                const QList<double> &values)
{
    NewSeries s;
    s.name = name;
    s.nameFormula = QStringLiteral("Sheet1!$%1$1").arg(column);
    s.categoryFormula = QStringLiteral("Sheet1!$A$2:$A$%1").arg(categories.size() + 1);
    s.valueFormula = QStringLiteral("Sheet1!$%1$2:$%1$%2").arg(column).arg(values.size() + 1);
    s.categories = categories;
    s.values = values;
    return s;
}

inline NewChart sample(const QString &kindId)
{
    const ChartKind *kind = kindById(kindId);
    NewChart chart;
    chart.kindId = kindId;
    chart.title = kind != nullptr ? kind->label : QString();
    const QStringList quarters{QStringLiteral("Q1"), QStringLiteral("Q2"), QStringLiteral("Q3"), QStringLiteral("Q4")};
    if (kind == nullptr) {
        return chart;
    }
    chart.legendPosition = defaultLegendPosition(*kind);
    if (kind->family == u"pie") {
        const QStringList regions{QStringLiteral("North"), QStringLiteral("South"), QStringLiteral("East"), QStringLiteral("West"),
                                  QStringLiteral("Plains"), QStringLiteral("Coast"), QStringLiteral("Hills")};
        const bool ofPie = kind->element == u"ofPieChart";
        const QList<double> values = ofPie ? QList<double>{40, 25, 18, 10, 4, 2, 1} : QList<double>{40, 25, 18, 10, 7};
        chart.series.append(categorySeries(QStringLiteral("Sales"), QStringLiteral("B"), regions.mid(0, int(values.size())), values));
        if (kind->element == u"doughnutChart") {
            chart.series.append(categorySeries(QStringLiteral("Plan"), QStringLiteral("C"), regions.mid(0, int(values.size())),
                                               {30, 30, 20, 12, 8}));
        }
    } else if (kind->family == u"scatter" || kind->family == u"bubble") {
        for (int k = 0; k < 2; ++k) {
            NewSeries s;
            const QString y = k == 0 ? QStringLiteral("B") : QStringLiteral("C");
            s.name = QStringLiteral("Trial %1").arg(k + 1);
            s.nameFormula = QStringLiteral("Sheet1!$%1$1").arg(y);
            s.xFormula = QStringLiteral("Sheet1!$A$2:$A$7");
            s.valueFormula = QStringLiteral("Sheet1!$%1$2:$%1$7").arg(y);
            s.sizeFormula = QStringLiteral("Sheet1!$%1$2:$%1$7").arg(k == 0 ? QStringLiteral("D") : QStringLiteral("E"));
            s.xValues = {1, 2, 3, 4, 5, 6};
            s.values = k == 0 ? QList<double>{2, 4, 3, 6, 8, 7} : QList<double>{1, 3, 4, 6, 7, 10};
            s.sizes = k == 0 ? QList<double>{10, 40, 20, 60, 30, 50} : QList<double>{20, 10, 50, 30, 60, 40};
            chart.series.append(s);
        }
    } else if (kind->family == u"stock") {
        const QStringList days{QStringLiteral("Mon"), QStringLiteral("Tue"), QStringLiteral("Wed"), QStringLiteral("Thu"),
                               QStringLiteral("Fri"), QStringLiteral("Sat")};
        QList<QPair<QString, QList<double>>> columns;
        if (kind->volume) {
            columns.append({QStringLiteral("Volume"), {120, 90, 150, 80, 200, 110}});
        }
        if (kind->open) {
            columns.append({QStringLiteral("Open"), {20, 21, 23, 22, 25, 24}});
        }
        columns.append({QStringLiteral("High"), {23, 24, 26, 25, 28, 27}});
        columns.append({QStringLiteral("Low"), {19, 20, 21, 20, 23, 22}});
        columns.append({QStringLiteral("Close"), {21, 23, 22, 24, 26, 23}});
        for (int c = 0; c < columns.size(); ++c) {
            chart.series.append(categorySeries(columns.at(c).first, QString(QChar('B' + c)), days, columns.at(c).second));
        }
    } else if (kind->family == u"surface") {
        const QStringList cols{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d"), QStringLiteral("e")};
        for (int r = 0; r < 4; ++r) {
            QList<double> z;
            for (int c = 0; c < 5; ++c) {
                z.append(2 + 3 * std::sin(0.8 * c + r) + r * 1.5 + c);
            }
            chart.series.append(categorySeries(QStringLiteral("Row %1").arg(r + 1), QString(QChar('B' + r)), cols, z));
        }
    } else {
        chart.series.append(categorySeries(QStringLiteral("North"), QStringLiteral("B"), quarters, {10, 14, 9, 17}));
        chart.series.append(categorySeries(QStringLiteral("South"), QStringLiteral("C"), quarters, {6, 8, 12, 7}));
        chart.series.append(categorySeries(QStringLiteral("East"), QStringLiteral("D"), quarters, {4, 5, 3, 9}));
    }
    return chart;
}

} // namespace QindaOffice::Test::ChartSamples
