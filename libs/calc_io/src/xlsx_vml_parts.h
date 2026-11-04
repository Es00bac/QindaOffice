// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QHash>
#include <QSet>
#include <QStringList>
#include <functional>
#include <optional>
namespace QindaOffice::Calc::IO::Carry {
struct VmlParts {
    QStringList objects; // whole groups or individual objects; notes excluded
    QHash<QString, QString> types; // shapetype id → original lexical fragment
    QStringList shapeIds; // numeric _x0000_s identities, in source order
    QSet<QString> typeRefs;
    QString error;
};
// Capture XML-token boundaries, not prefix-specific regex matches. Preserve
// lexical content and materialize inherited namespaces on each fragment.
[[nodiscard]] VmlParts vmlParts(const QString &xml);
// Changes only identity/relationship attribute values. Alt/title/text and all
// element prefixes/layout survive unchanged. Nullopt with a parse error.
[[nodiscard]] std::optional<QString> rewriteVmlObject(const QString &xml, const QHash<QString, QString> &ids,
    const std::function<QString(const QString &)> &copyRelationship, QString *error);
} // namespace QindaOffice::Calc::IO::Carry
