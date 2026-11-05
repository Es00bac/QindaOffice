// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_modern_stats.h"
#include <QHash>
#include <algorithm>
#include <cmath>
#include <numeric>
#include <functional>

namespace QindaOffice::Chart::Modern {
namespace {
QList<double> finite(const QList<double> &values)
{
    QList<double> out;
    for (double v : values) if (std::isfinite(v)) out.append(v);
    std::sort(out.begin(), out.end());
    return out;
}
double median(const QList<double> &v)
{
    if (v.isEmpty()) return 0;
    return v.size() % 2 ? v[v.size() / 2] : std::midpoint(v[v.size() / 2 - 1], v[v.size() / 2]);
}
QString number(double v) { return QString::number(v, 'g', 8); }
}
QString categoryLabel(const Series &series, int point)
{
    return series.categories.isEmpty() ? QString::number(point + 1) : series.categories.value(point);
}
QList<Bin> histogram(const QList<double> &values, const ModernOptions &o)
{
    const QList<double> v = finite(values);
    if (v.isEmpty()) return {};
    const double lo = o.underflow.value_or(v.first());
    const double hi = o.overflow.value_or(v.last());
    if (!std::isfinite(lo) || !std::isfinite(hi) || !std::isfinite(hi - lo)) return {};
    if (hi < lo) {
        if (o.underflow && !o.overflow) return {{-INFINITY, lo, double(v.size()), QStringLiteral("≤ %1").arg(number(lo))}};
        if (o.overflow && !o.underflow) return {{hi, INFINITY, double(v.size()), QStringLiteral("> %1").arg(number(hi))}};
        return {};
    }
    // Microsoft Histogram options count the underflow/overflow bins in binCount.
    const int extras = int(o.underflow.has_value()) + int(o.overflow.has_value());
    const int requested = o.binCount > 0 ? qBound(1, o.binCount - extras, 10000 - extras) : 0;
    double width = o.binWidth.value_or(0);
    if (!(width > 0 && std::isfinite(width))) {
        if (requested > 0) width = (hi - lo) / requested;
        else {
            const double mean = std::accumulate(v.begin(), v.end(), 0.0) / double(v.size());
            double variance = 0;
            for (double x : v) variance += (x - mean) * (x - mean);
            width = v.size() > 1 ? 3.5 * std::sqrt(variance / double(v.size() - 1)) / std::cbrt(double(v.size())) : 1;
        }
    }
    if (!(width > 0 && std::isfinite(width))) width = 1;
    const double rawCount = std::ceil((hi - lo) / width);
    const int count = requested > 0 && !o.binWidth ? requested : int(qBound(1.0, rawCount, double(10000 - extras)));
    if (rawCount > 10000 - extras) width = (hi - lo) / count;
    QList<Bin> bins;
    if (o.underflow) bins.append({-INFINITY, lo, 0, QStringLiteral("≤ %1").arg(number(lo))});
    const int offset = int(bins.size());
    for (int i = 0; i < count; ++i) {
        const double a = lo + i * width, b = o.overflow ? qMin(hi, lo + (i + 1) * width) : lo + (i + 1) * width;
        bins.append({a, b, 0, QStringLiteral("%1%2, %3%4").arg(i == 0 && !o.underflow ? u"[" : (o.closedRight ? u"(" : u"["), number(a), number(b), o.closedRight ? u"]" : u")")});
    }
    if (o.overflow) bins.append({hi, INFINITY, 0, QStringLiteral("> %1").arg(number(hi))});
    for (double x : v) {
        int i = 0;
        if (o.underflow && x <= lo) i = 0;
        else if (o.overflow && x > hi) i = int(bins.size()) - 1;
        else {
            const double t = (x - lo) / width;
            i = qBound(0, int(o.closedRight ? std::ceil(t) - 1 : std::floor(t)), count - 1) + offset;
        }
        bins[i].count += 1;
    }
    return bins;
}
Box box(const QList<double> &values, bool inclusive)
{
    const QList<double> v = finite(values);
    Box b;
    if (v.isEmpty()) return b;
    b.valid = true;
    b.median = median(v);
    const qsizetype half = v.size() / 2;
    const qsizetype n = half + (inclusive && v.size() % 2 ? 1 : 0);
    b.q1 = n ? median(v.first(n)) : v.first();
    b.q3 = n ? median(v.last(n)) : v.last();
    b.mean = std::accumulate(v.begin(), v.end(), 0.0) / double(v.size());
    b.low = v.last(); b.high = v.first();
    const double fence = 1.5 * (b.q3 - b.q1);
    for (double x : v) {
        if (x < b.q1 - fence || x > b.q3 + fence) b.outliers.append(x);
        else { b.inner.append(x); b.low = qMin(b.low, x); b.high = qMax(b.high, x); }
    }
    return b;
}
QList<BoxGroup> boxGroups(const QList<Series> &series, bool inclusive)
{
    QList<BoxGroup> out;
    for (int index = 0; index < series.size(); ++index) {
        const auto &s = series[index];
        QHash<QString, int> groupIds;
        QList<QList<double>> samples;
        QList<BoxGroup> groups;
        // A producer's category dimension is the grouping variable. Numeric
        // columns created without that dimension each form their own sample.
        const bool categories = !s.categories.isEmpty();
        QStringList parents(s.outerLevels.size(), QString());
        for (int point = 0; point < s.values.size(); ++point) {
            if (!std::isfinite(s.values[point])) continue;
            const QString category = categories ? s.categories.value(point) : QString();
            QStringList path;
            if (categories) {
                for (qsizetype level = 0; level < s.outerLevels.size(); ++level) {
                    QString label = s.outerLevels[s.outerLevels.size() - 1 - level].value(point);
                    if (label.isEmpty()) label = parents[level];
                    else if (label != parents[level]) { parents[level] = label; for (qsizetype deeper = level + 1; deeper < parents.size(); ++deeper) parents[deeper].clear(); }
                    path.append(label);
                }
                path.append(category);
            }
            QString key;
            for (const auto &label : path) key += QString::number(label.size()) + u':' + label;
            int group = groupIds.value(key, -1);
            if (group < 0) {
                group = int(groups.size()); groupIds.insert(key, group);
                QString label = categories ? path.join(QStringLiteral(" / ")) : s.name;
                if (label.isEmpty()) label = categories ? QStringLiteral("(blank)") : QStringLiteral("Series%1").arg(index + 1);
                if (categories && series.size() > 1) label = (s.name.isEmpty() ? QStringLiteral("Series%1").arg(index + 1) : s.name) + QStringLiteral(" · ") + label;
                groups.append({index, label, {}, {}, group}); samples.append(QList<double>());
            }
            samples[group].append(s.values[point]); groups[group].points.append(point);
        }
        for (int group = 0; group < groups.size(); ++group) { groups[group].distribution = box(samples[group], s.modern ? s.modern->inclusiveMedian : inclusive); out.append(groups[group]); }
    }
    return out;
}
QList<Step> waterfall(const Series &s, const ModernOptions &o)
{
    QList<Step> steps;
    double running = 0;
    for (int i = 0; i < s.values.size(); ++i) {
        const double value = s.values[i];
        if (!std::isfinite(value)) continue;
        const bool total = o.totals.contains(i);
        const double start = total ? 0 : running;
        const double end = total ? value : running + value;
        steps.append({i, start, end, total});
        running = end;
    }
    return steps;
}
QList<Ranked> pareto(const Series &s, const ModernOptions &o)
{
    QList<Ranked> out;
    if (o.aggregateCategories) {
        QHash<QString, int> ids;
        for (int i = 0; i < s.values.size(); ++i) {
            if (!std::isfinite(s.values[i]) || s.values[i] < 0) continue;
            const QString label = categoryLabel(s, i);
            if (!ids.contains(label)) { ids.insert(label, int(out.size())); out.append({label, 0, 0, i}); }
            out[ids[label]].value += s.values[i];
        }
    } else {
        const auto bins = histogram(s.values, o);
        for (int i = 0; i < bins.size(); ++i) out.append({bins[i].label, bins[i].count, 0, i});
    }
    std::stable_sort(out.begin(), out.end(), [](const Ranked &a, const Ranked &b) { return a.value > b.value; });
    double total = 0, running = 0;
    for (const auto &r : out) total += r.value;
    for (auto &r : out) { running += r.value; r.cumulative = total > 0 ? running / total : 0; }
    return out;
}
QList<Node> hierarchy(const Series &s)
{
    QList<Node> nodes{{QString(), 0, -1, 0, -1, {}, 0}};
    QStringList previous;
    previous.resize(s.outerLevels.size());
    for (int point = 0; point < s.values.size(); ++point) {
        const double v = s.values[point];
        if (!(std::isfinite(v) && v > 0)) continue;
        QStringList path;
        for (qsizetype level = s.outerLevels.size(); level > 0; --level) path.append(s.outerLevels[level - 1].value(point));
        path.append(categoryLabel(s, point));
        // Native ChartEx uses trailing empty labels for a leaf that ends
        // before the deepest column. Those are not extra "(blank)" nodes.
        while (path.size() > 1 && path.last().isEmpty()) path.removeLast();
        int parent = 0;
        for (int depth = 0; depth < path.size(); ++depth) {
            const bool leaf = depth + 1 == path.size();
            QString label = path[depth];
            if (depth < previous.size()) {
                if (label.isEmpty()) label = previous[depth];
                else if (label != previous[depth]) { previous[depth] = label; for (qsizetype d = depth + 1; d < previous.size(); ++d) previous[d].clear(); }
            }
            if (label.isEmpty()) label = QStringLiteral("(blank)");
            int node = -1;
            for (int child : std::as_const(nodes[parent].children)) if (nodes[child].label == label) { node = child; break; }
            if (node < 0) {
                node = int(nodes.size()); nodes[parent].children.append(node);
                nodes.append({label, 0, parent, depth + 1, -1, {}, 0});
            }
            nodes[node].value += v;
            if (leaf) { nodes[node].ownValue += v; if (nodes[node].point < 0) nodes[node].point = point; }
            parent = node;
        }
        nodes[0].value += v;
    }
    // A row can give a parent its own value alongside more detailed child
    // rows. Materialize that residual as a leaf so no weight disappears.
    const int count = int(nodes.size());
    for (int n = 1; n < count; ++n) {
        if (nodes[n].children.isEmpty() || nodes[n].ownValue <= 0) continue;
        const Node own = nodes[n]; const int leaf = int(nodes.size());
        nodes[n].children.append(leaf); nodes[n].point = -1; nodes[n].ownValue = 0;
        nodes.append({own.label, own.ownValue, n, own.depth + 1, own.point, {}, own.ownValue});
    }
    return nodes;
}
QList<Tile> treemap(const QList<Node> &nodes, const QRectF &rect)
{
    QList<Tile> tiles;
    if (nodes.isEmpty() || nodes[0].value <= 0) return tiles;
    // Binary area partition: deterministic, proportional, bounded recursion.
    std::function<void(QList<int>, QRectF)> split;
    split = [&](QList<int> children, QRectF area) {
        if (children.isEmpty()) return;
        if (children.size() == 1) {
            const int n = children.first();
            tiles.append({n, area});
            split(nodes[n].children, area);
            return;
        }
        std::stable_sort(children.begin(), children.end(), [&](int a, int b) { return nodes[a].value > nodes[b].value; });
        double total = 0, first = 0;
        for (int c : children) total += nodes[c].value;
        int cut = 0;
        while (cut < children.size() - 1 && first < total / 2) first += nodes[children[cut++]].value;
        QRectF a = area, b = area;
        if (area.width() >= area.height()) { a.setWidth(area.width() * first / total); b.setLeft(a.right()); }
        else { a.setHeight(area.height() * first / total); b.setTop(a.bottom()); }
        split(children.first(cut), a); split(children.sliced(cut), b);
    };
    split(nodes[0].children, rect);
    return tiles;
}
QList<Arc> sunburst(const QList<Node> &nodes)
{
    QList<Arc> arcs;
    if (nodes.isEmpty() || nodes[0].value <= 0) return arcs;
    std::function<void(int, double, double)> visit = [&](int n, double start, double sweep) {
        if (n) arcs.append({n, start, sweep, nodes[n].depth});
        // AGENT-CONTRACT: painter arcs sweep clockwise (negative QPainter angle);
        // sibling starts advance in the same direction, or sectors overlap.
        double at = start;
        for (int c : nodes[n].children) { const double angle = sweep * nodes[c].value / nodes[n].value; visit(c, at, angle); at -= angle; }
    };
    visit(0, 90, 360);
    return arcs;
}
} // namespace QindaOffice::Chart::Modern
