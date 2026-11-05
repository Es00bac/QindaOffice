// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "chart_ex.h"
#include <optional>
namespace QindaOffice::Chart::Ex::Detail {
inline bool hidden(const Ooxml::XmlElement &series) { return series.attr(u"hidden") == u"1" || series.attr(u"hidden") == u"true"; }
inline bool editable(const Ooxml::XmlElement &series)
{
    return series.is(ns(), u"series") && !hidden(series) && series.attr(u"layoutId") != u"paretoLine" && series.attr(u"layoutId") != u"regionMap";
}
inline std::optional<quint32> id(const Ooxml::XmlElement *element, QStringView name)
{
    bool ok = false; const auto value = element ? element->attr(name).toUInt(&ok) : 0;
    return ok ? std::optional<quint32>(value) : std::nullopt;
}
inline std::optional<quint32> dataId(const Ooxml::XmlElement &series) { return id(series.child(ns(), u"dataId"), u"val"); }
inline int owner(const QList<const Ooxml::XmlElement *> &all, int index)
{
    const auto &series = *all[index];
    if (const auto explicitOwner = id(&series, u"ownerIdx")) return *explicitOwner < quint32(all.size()) ? int(*explicitOwner) : -1;
    // A few producers omit ownerIdx on a Pareto companion. A unique shared
    // data id with a clustered-column parent supplies an unambiguous owner.
    if (series.attr(u"layoutId") != u"paretoLine") return -1;
    const auto data = dataId(series); if (!data) return -1;
    int parent = -1;
    for (int i = 0; i < all.size(); ++i) if (i != index && all[i]->attr(u"layoutId") == u"clusteredColumn" && dataId(*all[i]) == data) {
        if (parent >= 0) return -1;
        parent = i;
    }
    return parent;
}
}
