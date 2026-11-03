// SPDX-License-Identifier: GPL-3.0-or-later
// Grouping, ordering and totals (groupby_axis.h, M102, D-118).

#include "groupby_axis.h"

#include <algorithm>
#include <memory>
#include <vector>

namespace QindaOffice::Calc::Grouping {

namespace {

int rankOf(const Value &value)
{
    if (isNumber(value)) return 0;
    if (isText(value)) return 1;
    if (isBool(value)) return 2;
    return isErr(value) ? 3 : 4;
}

// One group of the hierarchy.
struct Node {
    Value key;
    QVector<int> rows;
    std::vector<std::unique_ptr<Node>> children;
    QHash<QString, Node *> byKey;
};

class Builder {
public:
    Builder(const QVector<QVector<Value>> &keys, const AxisSpec &spec, const Metric &metric)
        : m_keys(keys)
        , m_spec(spec)
        , m_metric(metric)
    {
    }

    QVector<Entry> build();

private:
    const QVector<QVector<Value>> &m_keys;
    const AxisSpec &m_spec;
    const Metric &m_metric;
    QVector<Entry> m_out;

    // The comparison deciding the order of `a` before `b`, children of a node
    // at `level` (their own level is level + 1). 0: keep the order met.
    int compareSiblings(const Node &a, const Node &b, int level) const
    {
        const auto keysFor = [&]() {
            QVector<SortKey> keys = m_spec.sort;
            if (keys.isEmpty()) {
                for (int field = 1; field <= m_spec.fields; ++field) {
                    keys.append({field, false});
                }
            }
            return keys;
        };
        for (const SortKey &key : keysFor()) {
            int cmp = 0;
            if (key.column <= m_spec.fields) {
                if (m_spec.hierarchy ? key.column != level + 1 : false) {
                    continue; // another level's field: it orders that level
                }
                cmp = compareForGrouping(a.key, b.key);
            } else {
                cmp = compareForGrouping(m_metric(a.rows, key.column - m_spec.fields - 1),
                                         m_metric(b.rows, key.column - m_spec.fields - 1));
            }
            if (cmp != 0) {
                return key.descending ? -cmp : cmp;
            }
        }
        return 0;
    }

    void sortChildren(Node &node, int level) const
    {
        std::stable_sort(node.children.begin(), node.children.end(),
                         [&](const std::unique_ptr<Node> &a, const std::unique_ptr<Node> &b) {
                             return compareSiblings(*a, *b, level) < 0;
                         });
        for (const auto &child : node.children) {
            sortChildren(*child, level + 1);
        }
    }

    void walk(const Node &node, const QVector<Value> &prefix, int level, QVector<bool> *firstOfGroup)
    {
        const bool top = m_spec.totalDepth < 0;
        const int subtotalLevels = qAbs(m_spec.totalDepth) - 1; // levels 1 .. n-1 get one
        for (const auto &childPtr : node.children) {
            const Node &child = *childPtr;
            QVector<Value> key = prefix;
            key.append(child.key);
            const int childLevel = level + 1;
            if (childLevel == m_spec.fields) {
                Entry leaf{Entry::Kind::Leaf, childLevel, key, child.rows, {}};
                leaf.showLabel.resize(m_spec.fields);
                for (int f = 0; f < m_spec.fields; ++f) {
                    leaf.showLabel[f] = f == childLevel - 1 || firstOfGroup->at(f);
                }
                firstOfGroup->fill(false);
                m_out.append(leaf);
                continue;
            }
            const bool withSubtotal = childLevel <= subtotalLevels;
            QVector<bool> mark = *firstOfGroup;
            mark[childLevel - 1] = true; // the group's label shows on its first line
            if (withSubtotal && top) {
                Entry subtotal{Entry::Kind::Subtotal, childLevel, key, child.rows, {}};
                subtotal.showLabel.fill(false, m_spec.fields);
                m_out.append(subtotal);
            }
            walk(child, key, childLevel, &mark);
            if (withSubtotal && !top) {
                Entry subtotal{Entry::Kind::Subtotal, childLevel, key, child.rows, {}};
                subtotal.showLabel.fill(false, m_spec.fields);
                m_out.append(subtotal);
            }
            // The next sibling's first line shows its own label again; what
            // was outer stays hidden.
            firstOfGroup->fill(false);
        }
    }
};

QVector<Entry> Builder::build()
{
    Node root;
    for (int row = 0; row < m_keys.size(); ++row) {
        root.rows.append(row);
        if (m_spec.fields <= 0) {
            continue;
        }
        if (m_spec.hierarchy) {
            Node *node = &root;
            for (int field = 0; field < m_spec.fields; ++field) {
                const Value &key = m_keys.at(row).at(field);
                const QString id = groupKey(key);
                Node *&found = node->byKey[id];
                if (found == nullptr) {
                    node->children.push_back(std::make_unique<Node>());
                    found = node->children.back().get();
                    found->key = key;
                }
                found->rows.append(row);
                node = found;
            }
        } else {
            // One group per combination: a flat list under the root.
            QString id;
            for (const Value &key : m_keys.at(row)) {
                id += groupKey(key) + QLatin1Char('\x1f');
            }
            Node *&found = root.byKey[id];
            if (found == nullptr) {
                root.children.push_back(std::make_unique<Node>());
                found = root.children.back().get();
                found->key = m_keys.at(row).first();
            }
            found->rows.append(row);
        }
    }
    const bool top = m_spec.totalDepth < 0;
    const bool grand = m_spec.totalDepth != 0;
    if (!m_spec.hierarchy) {
        // The table: sort the combinations by the sort keys, fields compared
        // across the whole key.
        std::stable_sort(root.children.begin(), root.children.end(), [&](const std::unique_ptr<Node> &a, const std::unique_ptr<Node> &b) {
            QVector<SortKey> keys = m_spec.sort;
            if (keys.isEmpty()) {
                for (int field = 1; field <= m_spec.fields; ++field) keys.append({field, false});
            }
            for (const SortKey &key : keys) {
                const int column = key.column - 1;
                int cmp = 0;
                if (key.column <= m_spec.fields) {
                    cmp = compareForGrouping(m_keys.at(a->rows.first()).at(column), m_keys.at(b->rows.first()).at(column));
                } else {
                    cmp = compareForGrouping(m_metric(a->rows, column - m_spec.fields), m_metric(b->rows, column - m_spec.fields));
                }
                if (cmp != 0) return (key.descending ? -cmp : cmp) < 0;
            }
            return false;
        });
    } else {
        sortChildren(root, 0);
    }
    if (grand && top) {
        Entry total{Entry::Kind::Total, 0, {}, root.rows, {}};
        total.showLabel.fill(false, m_spec.fields);
        m_out.append(total);
    }
    if (m_spec.hierarchy) {
        QVector<bool> first(m_spec.fields, true);
        walk(root, QVector<Value>(), 0, &first);
    } else {
        for (const auto &child : root.children) {
            const QVector<Value> &fields = m_keys.at(child->rows.first());
            Entry leaf{Entry::Kind::Leaf, m_spec.fields, fields, child->rows, {}};
            leaf.showLabel.fill(true, m_spec.fields);
            m_out.append(leaf);
        }
    }
    if (grand && !top) {
        Entry total{Entry::Kind::Total, 0, {}, root.rows, {}};
        total.showLabel.fill(false, m_spec.fields);
        m_out.append(total);
    }
    return m_out;
}

} // namespace

QString groupKey(const Value &value)
{
    if (const auto *number = std::get_if<double>(&value)) {
        return QStringLiteral("n") + QString::number(*number, 'g', 17);
    }
    if (const auto *text = std::get_if<QString>(&value)) {
        return QStringLiteral("s") + text->toCaseFolded();
    }
    if (const auto *flag = std::get_if<bool>(&value)) {
        return *flag ? QStringLiteral("b1") : QStringLiteral("b0");
    }
    if (const auto *err = std::get_if<Err>(&value)) {
        return QStringLiteral("e") + QString::number(int(*err));
    }
    return QStringLiteral("z");
}

int compareForGrouping(const Value &a, const Value &b)
{
    const int ra = rankOf(a);
    const int rb = rankOf(b);
    if (ra != rb) {
        return ra < rb ? -1 : 1;
    }
    switch (ra) {
    case 0: return std::get<double>(a) < std::get<double>(b) ? -1 : (std::get<double>(a) > std::get<double>(b) ? 1 : 0);
    case 1: return QString::compare(std::get<QString>(a), std::get<QString>(b), Qt::CaseInsensitive);
    case 2: return int(std::get<bool>(a)) - int(std::get<bool>(b));
    case 3: return int(std::get<Err>(a)) - int(std::get<Err>(b));
    default: return 0;
    }
}

QVector<Entry> buildAxis(const QVector<QVector<Value>> &keys, const AxisSpec &spec, const Metric &metric)
{
    return Builder(keys, spec, metric).build();
}

} // namespace QindaOffice::Calc::Grouping
