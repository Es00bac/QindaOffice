// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_carry_chart_assets.h"
#include <QSet>

namespace QindaOffice::Calc::IO::Carry {
namespace {
class AssetGraph {
public:
    AssetGraph(const Ooxml::Package &package, QString *error) : m_package(package), m_error(error) {}
    bool relationship(const QString &owner, const QString &id)
    {
        const auto rel = m_package.relationship(owner, id);
        if (!rel) return fail(QStringLiteral("Chart asset relationship %1 is missing from %2.").arg(id, owner));
        if (rel->external) return true;
        const QString target = m_package.targetPart(owner, *rel);
        if (target.isEmpty() || !m_package.contains(target))
            return fail(QStringLiteral("Chart asset %1 referenced by %2 is missing.").arg(target.isEmpty() ? rel->target : target, owner));
        if (m_visited.contains(target)) return true;
        m_visited.insert(target);
        for (const auto &child : m_package.relationships(target))
            if (!relationship(target, child.id)) return false;
        return true;
    }
    bool references(const QString &owner, const Ooxml::XmlElement &element)
    {
        for (const auto &attribute : element.attributes)
            if (Ooxml::isRelationshipIdAttribute(element, attribute) && !attribute.value.isEmpty()
                && !relationship(owner, attribute.value)) return false;
        for (const auto &child : element.children)
            if (child.element && !references(owner, *child.element)) return false;
        return true;
    }
private:
    bool fail(const QString &why) { if (m_error) *m_error = why; return false; }
    const Ooxml::Package &m_package;
    QString *m_error = nullptr;
    QSet<QString> m_visited;
};
}
bool chartReferencesAvailable(const Ooxml::Package &source, const QString &owner,
                              const Ooxml::XmlElement &tree, QString *error)
{
    return AssetGraph(source, error).references(owner, tree);
}
bool carryChartAssets(Context &ctx, const QString &destination, const QString &source,
                      bool copiedDestination, QString *error)
{
    if (source.isEmpty()) return true;
    auto tree = parse(copiedDestination ? ctx.copiedData(destination) : ctx.part(destination));
    if (!tree || !ctx.source().contains(source)) {
        if (error) *error = QStringLiteral("Could not preserve the original assets of copied chart %1.").arg(source);
        return false;
    }
    AssetGraph graph(ctx.source(), error);
    if (!graph.references(source, *tree)) return false;
    // Implicit style/color relationships have no r:id in chart XML. Validate
    // their complete graph before the copier can replace a missing asset with
    // an empty part or silently remove an unresolved relationship attribute.
    for (const auto &relationship : ctx.source().relationships(source))
        if (!graph.relationship(source, relationship.id)) return false;
    for (const auto &relationship : ctx.source().relationships(source)) {
        if (ctx.copyRelationship(source, relationship.id, destination).isEmpty()) {
            if (error) *error = QStringLiteral("Could not preserve chart relationship %1 in %2.").arg(relationship.id, source);
            return false;
        }
    }
    ctx.rewrite(*tree, source, destination);
    const auto bytes = Ooxml::serializeDocument(*tree);
    if (copiedDestination) ctx.replaceCopied(destination, bytes); else ctx.setPart(destination, bytes);
    return true;
}
} // namespace QindaOffice::Calc::IO::Carry
