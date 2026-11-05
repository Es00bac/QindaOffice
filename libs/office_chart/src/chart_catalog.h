// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The chart kinds Excel's Insert Chart and Change Chart Type dialogs offer
// (M105, D-122): column and bar (clustered, stacked, 100 %), line and area
// variants, pie (exploded, pie of pie, bar of pie) and doughnut, scatter,
// bubble, radar, stock, surface and the 3-D variants, each as the plot
// element and options Excel writes for it. A kind has a stable id; the
// dialogs, the ribbon, the menu tree and the edit operations all name kinds
// by it.
//
// AGENT-CONTRACT: ids are stored nowhere in a file (the file holds the plot
// element and its options); they are stable only inside the app's actions
// and tests ("column.clustered", "line.markers", ...). Modern kinds use
// native ChartEx series layouts (M110, D-127).

#include "chart_model.h"

#include <QList>
#include <QString>
#include <QStringList>

namespace QindaOffice::Chart {

struct ChartKind {
    bool extended = false; // native cx:chartSpace
    QString id;                  // "column.clustered"
    QString family;              // column bar line pie area scatter bubble radar stock surface
    QString label;               // "Clustered Column"
    QString icon;                // a QindaTK (Lucide) icon name
    QString element;             // barChart, lineChart, ...
    QString barDir;              // bar charts: col | bar
    QString grouping;            // clustered stacked percentStacked standard ("" = none)
    bool markers = false;        // line / radar: markers shown
    bool smooth = false;         // scatter: smoothed lines
    bool lines = true;           // scatter: lines between the points
    bool threeD = false;
    bool exploded = false;       // pie, doughnut: slices pulled out
    bool filled = false;         // radar
    bool wireframe = false;      // surface
    bool contour = false;        // surface: top view (rotX 90)
    bool volume = false;         // stock: the volume variants (a column plot under)
    bool open = false;           // stock: open-high-low-close
    QString ofPieType;           // "pie" | "bar" for ofPieChart
};

// Every kind, in the order of Excel's dialog.
[[nodiscard]] const QList<ChartKind> &chartKinds();
[[nodiscard]] const ChartKind *kindById(const QString &id);
[[nodiscard]] QStringList chartFamilies();
// "Column", "Bar", ... for a family.
[[nodiscard]] QString familyLabel(const QString &family);
[[nodiscard]] QList<const ChartKind *> kindsOfFamily(const QString &family);

// The kind a plot of a read model is, best match ("" for a plot no kind
// describes, e.g. a custom combination of options).
[[nodiscard]] QString kindIdOf(const Model &model, int plot);

// The minimum number of series a kind needs (stock: 3 or 4, bubble 1, ...).
[[nodiscard]] int minimumSeries(const ChartKind &kind);

} // namespace QindaOffice::Chart
