// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "chart_model.h"
#include <QRectF>

namespace QindaOffice::Chart::Modern {
// Missing category dimensions use Excel's automatic 1-based point labels.
[[nodiscard]] QString categoryLabel(const Series &series, int point);
struct Bin { double low = 0, high = 0, count = 0; QString label; };
// Finite observations only; bounded to 10,000 bins even for hostile input.
[[nodiscard]] QList<Bin> histogram(const QList<double> &values, const ModernOptions &options);
struct Box { bool valid = false; double low = 0, q1 = 0, median = 0, q3 = 0, high = 0, mean = 0; QList<double> outliers, inner; };
// Excel's box-chart "inclusive/exclusive median" applies to the halves
// of odd-sized samples, not PERCENTILE.INC/EXC interpolation.
[[nodiscard]] Box box(const QList<double> &values, bool inclusiveMedian);
struct BoxGroup { int series = 0; QString label; Box distribution; QList<int> points; int category = 0; };
// ChartEx may encode a box plot as one flat numeric dimension with repeated
// categories. Keep category groups separate; a category-free series is one box.
[[nodiscard]] QList<BoxGroup> boxGroups(const QList<Series> &series, bool inclusiveMedian);
struct Step { int index = 0; double start = 0, end = 0; bool total = false; };
[[nodiscard]] QList<Step> waterfall(const Series &series, const ModernOptions &options);
struct Ranked { QString label; double value = 0, cumulative = 0; int index = 0; };
[[nodiscard]] QList<Ranked> pareto(const Series &series, const ModernOptions &options);
struct Node { QString label; double value = 0; int parent = -1, depth = 0, point = -1; QList<int> children; double ownValue = 0; };
// Empty parent labels inherit the preceding parent at the same level.
// Nonpositive leaves cannot have area and are omitted. Root is index 0.
[[nodiscard]] QList<Node> hierarchy(const Series &series);
struct Tile { int node = 0; QRectF rect; };
[[nodiscard]] QList<Tile> treemap(const QList<Node> &nodes, const QRectF &rect);
struct Arc { int node = 0; double start = 0, sweep = 0; int depth = 0; };
[[nodiscard]] QList<Arc> sunburst(const QList<Node> &nodes);
} // namespace QindaOffice::Chart::Modern
