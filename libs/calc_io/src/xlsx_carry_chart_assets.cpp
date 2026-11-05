// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_carry_chart_assets.h"

namespace QindaOffice::Calc::IO::Carry {
bool carryChartAssets(Context &ctx, const QString &destination, const QString &source,
                      bool copiedDestination, QString *error)
{
    if (source.isEmpty()) return true;
    auto tree = parse(copiedDestination ? ctx.copiedData(destination) : ctx.part(destination));
    if (!tree || !ctx.source().contains(source)) {
        if (error) *error = QStringLiteral("Could not preserve the original assets of copied chart %1.").arg(source);
        return false;
    }
    const auto resolved = [&](auto &&self, const Ooxml::XmlElement &element) -> bool {
        for (const auto &attribute : element.attributes) if (Ooxml::isRelationshipIdAttribute(attribute)
            && !attribute.value.isEmpty() && !ctx.source().relationship(source, attribute.value)) return false;
        for (const auto &child : element.children) if (child.element && !self(self, *child.element)) return false;
        return true;
    };
    if (!resolved(resolved, *tree)) {
        if (error) *error = QStringLiteral("A copied chart asset reference cannot be resolved in %1.").arg(source);
        return false;
    }
    // Styles and color palettes are related parts with no r:id in the
    // chart XML. Copy every relationship, then rewrite explicit ids using
    // the same copier memo table so both paths share their destinations.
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
