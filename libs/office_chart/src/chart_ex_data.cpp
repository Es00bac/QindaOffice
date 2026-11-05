// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_ex_series.h"
#include "chart_xml.h"
#include <QHash>
#include <QSet>
#include <QUuid>
#include <limits>
#include <algorithm>
#include <cmath>
namespace QindaOffice::Chart::Ex {
using Ooxml::XmlElement;
using Ooxml::XmlElementPtr;
namespace {
XmlElementPtr literal(const QString &name, const QString &text) { auto e = element(name); e->appendText(text); return e; }
void setDataId(XmlElement &series, quint32 id)
{
    if (Detail::dataId(series) == std::optional<quint32>(id)) return;
    const auto *old = series.child(ns(), u"dataId"); auto e = old ? old->clone() : element(QStringLiteral("dataId"));
    e->setAttribute({}, QStringLiteral("val"), QString::number(id)); put(series, QStringLiteral("dataId"), e);
}
void title(XmlElement &series, const SeriesRef &ref)
{
    auto tx = element(QStringLiteral("tx")); auto &data = tx->appendElement(ns(), QStringLiteral("txData"));
    if (!ref.nameFormula.isEmpty()) data.appendElement(literal(QStringLiteral("f"), ref.nameFormula));
    data.appendElement(literal(QStringLiteral("v"), ref.name)); put(series, QStringLiteral("tx"), tx);
}
XmlElement *dimension(XmlElement &data, bool category, bool hierarchy)
{
    const QString type = category ? QStringLiteral("cat") : hierarchy ? QStringLiteral("size") : QStringLiteral("val");
    for (auto &child : data.children) if (child.element && child.element->ns == ns() && child.element->attr(u"type") == type
        && child.element->name == (category ? u"strDim" : u"numDim")) return child.element.get();
    return nullptr;
}
void setFormula(XmlElement &data, bool category, bool hierarchy, const QString &formula)
{
    auto *dim = dimension(data, category, hierarchy);
    if (formula.isEmpty() && category) {
        data.children.removeIf([&](const auto &child) { return child.element.get() == dim; });
        return;
    }
    if (!dim) {
        auto fresh = element(category ? QStringLiteral("strDim") : QStringLiteral("numDim"));
        fresh->setAttribute({}, QStringLiteral("type"), category ? QStringLiteral("cat") : hierarchy ? QStringLiteral("size") : QStringLiteral("val"));
        dim = &data.insertElementBefore(fresh, {u"extLst"});
    }
    const auto *oldFormula = dim->child(ns(), u"f");
    auto f = oldFormula ? oldFormula->clone() : element(QStringLiteral("f")); f->children.clear(); f->appendText(formula);
    dim->removeChildren(ns(), u"f");
    if (!formula.isEmpty()) dim->insertElementBefore(f, {u"nf", u"lvl", u"extLst"});
    const auto *oldLevel = dim->child(ns(), u"lvl");
    auto level = oldLevel ? oldLevel->clone() : element(QStringLiteral("lvl"));
    level->removeChildren(ns(), u"pt"); level->setAttribute({}, QStringLiteral("ptCount"), QStringLiteral("0"));
    if (dim->name == u"numDim" && !level->hasAttribute({}, u"formatCode")) level->setAttribute({}, QStringLiteral("formatCode"), QStringLiteral("General"));
    dim->removeChildren(ns(), u"lvl"); dim->insertElementBefore(level, {u"extLst"});
}
void freshIdentity(XmlElement &series, int color)
{
    if (series.hasAttribute({}, u"uniqueId")) series.setAttribute({}, QStringLiteral("uniqueId"), QUuid::createUuid().toString());
    if (series.hasAttribute({}, u"formatIdx")) series.setAttribute({}, QStringLiteral("formatIdx"), QString::number(color));
    series.removeChildren(ns(), u"dataPt");
    if (auto *labels = series.child(ns(), u"dataLabels")) { labels->removeChildren(ns(), u"dataLabel"); labels->removeChildren(ns(), u"dataLabelHidden"); }
    if (auto *layout = series.child(ns(), u"layoutPr")) layout->removeChildren(ns(), u"subtotals");
    const auto advance = [&](const auto &self, XmlElement &e) -> void {
        if (e.is(Xml::nsA(), u"schemeClr") && e.attr(u"val").startsWith(u"accent"))
            e.setAttribute({}, QStringLiteral("val"), QStringLiteral("accent%1").arg(color % 6 + 1));
        for (auto &child : e.children) if (child.element) self(self, *child.element);
    };
    if (auto *shape = series.child(ns(), u"spPr")) advance(advance, *shape);
}
}
bool refresh(XmlElement &root, const Resolver &resolve)
{
    bool changed = false;
    const auto visit = [&](const auto &self, XmlElement &e) -> void {
        if (e.ns != ns() || (e.name != u"numDim" && e.name != u"strDim" && e.name != u"txData")) {
            for (auto &c : e.children) if (c.element) self(self, *c.element);
            return;
        }
        const auto *f = e.child(ns(), u"f"); CellData cells;
        if (!f || !resolve(f->text(), true, &cells)) return;
        const auto before = Ooxml::serializeDocument(e);
        if (e.name == u"txData") {
            const auto *old = e.child(ns(), u"v"); const QString text = cells.texts.join(u' ');
            if (!old || old->text() != text) { auto value = old ? old->clone() : element(QStringLiteral("v")); value->children.clear(); value->appendText(text); put(e, QStringLiteral("v"), value); }
        } else {
            const bool numeric = e.name == u"numDim";
            QList<QStringList> values;
            if (numeric) {
                QStringList text;
                for (double number : cells.rawNumbers.size() == cells.numbers.size() ? cells.rawNumbers : cells.numbers)
                    text.append(std::isfinite(number) ? QString::number(number, 'g', 17) : QString());
                values.append(text);
            } else { values.append(cells.texts); for (const auto &outer : cells.outer) values.append(outer); }
            const auto oldLevels = e.elements(ns(), u"lvl"); QList<XmlElementPtr> levels;
            for (int i = 0; i < values.size(); ++i) {
                auto level = i < oldLevels.size() ? oldLevels[i]->clone() : element(QStringLiteral("lvl"));
                QHash<int, const XmlElement *> oldPoints;
                for (const auto *point : level->elements(ns(), u"pt")) { bool ok = false; const int index = point->attr(u"idx").toInt(&ok); if (ok) oldPoints.insert(index, point); }
                QList<XmlElementPtr> points;
                for (int index = 0; index < values[i].size(); ++index) {
                    const QString &text = values[i][index]; if (text.isEmpty()) continue;
                    const auto *old = oldPoints.value(index); auto point = old ? old->clone() : element(QStringLiteral("pt"));
                    bool same = old && old->text() == text;
                    if (numeric && old && !same) { bool a = false, b = false; const double x = old->text().toDouble(&a), y = text.toDouble(&b); same = a && b && x == y; }
                    if (!same) { point->children.clear(); point->appendText(text); }
                    if (!old) point->setAttribute({}, QStringLiteral("idx"), QString::number(index));
                    points.append(point);
                }
                level->removeChildren(ns(), u"pt");
                for (const auto &point : points) level->insertElementBefore(point, {u"extLst"});
                if (level->attr(u"ptCount").toLongLong() != values[i].size() || !level->hasAttribute({}, u"ptCount"))
                    level->setAttribute({}, QStringLiteral("ptCount"), QString::number(values[i].size()));
                if (numeric && (!cells.formatCode.isEmpty() || !level->hasAttribute({}, u"formatCode")))
                    level->setAttribute({}, QStringLiteral("formatCode"), cells.formatCode.isEmpty() ? QStringLiteral("General") : cells.formatCode);
                if (i == 0) { CellData name; const auto *nf = e.child(ns(), u"nf"); if (nf && resolve(nf->text(), true, &name)) level->setAttribute({}, QStringLiteral("name"), name.texts.join(u' ')); }
                levels.append(level);
            }
            e.removeChildren(ns(), u"lvl"); for (const auto &level : levels) e.insertElementBefore(level, {u"extLst"});
        }
        changed |= before != Ooxml::serializeDocument(e);
    };
    visit(visit, root); return changed;
}

bool setRefs(XmlElement &root, const QList<SeriesRef> &requestedRefs)
{
    auto *chart = root.child(ns(), u"chart"); auto *area = chart ? chart->child(ns(), u"plotArea") : nullptr;
    auto *region = area ? area->child(ns(), u"plotAreaRegion") : nullptr; auto *allData = root.child(ns(), u"chartData");
    if (!region || !allData || requestedRefs.isEmpty()) return false;
    const auto oldRefs = Ex::refs(root); auto refs = requestedRefs;
    for (auto &ref : refs) if (ref.index >= 0 && ref.index < oldRefs.size() && !ref.nameFormula.isEmpty()
        && ref.nameFormula == oldRefs[ref.index].nameFormula) ref.name = oldRefs[ref.index].name;
    if (refs == oldRefs) return false;
    const auto all = region->elements(ns(), u"series"); QList<int> editable;
    for (int i = 0; i < all.size(); ++i) if (Detail::editable(*all[i])) editable.append(i);
    if (editable.isEmpty() || editable.size() != oldRefs.size()) return false;
    QSet<int> requested;
    for (const auto &ref : refs) {
        if (ref.index < -1 || ref.index >= editable.size() || (ref.index >= 0 && requested.contains(ref.index))) return false;
        if (ref.index >= 0) requested.insert(ref.index);
    }
    QHash<int, QList<int>> companions; QSet<int> owned;
    for (int i = 0; i < all.size(); ++i) {
        const int owner = Detail::owner(all, i);
        if (!editable.contains(owner)) continue;
        if (all[i]->attr(u"layoutId") == u"paretoLine") { companions[owner].append(i); owned.insert(i); }
        else if (!Detail::editable(*all[i]) && !requested.contains(editable.indexOf(owner))) return false;
    }
    QHash<quint32, const XmlElement *> sourceData; QSet<quint32> usedIds, protectedIds, editableIds;
    for (const auto *data : allData->elements(ns(), u"data")) if (const auto id = Detail::id(data, u"id")) {
        if (sourceData.contains(*id)) return false;
        sourceData.insert(*id, data); usedIds.insert(*id);
    }
    for (int i = 0; i < all.size(); ++i) if (const auto id = Detail::dataId(*all[i])) {
        if (editable.contains(i) || owned.contains(i)) editableIds.insert(*id);
        else protectedIds.insert(*id);
    }
    const auto allocate = [&]() -> std::optional<quint32> {
        quint64 id = 0; while (id <= std::numeric_limits<quint32>::max() && usedIds.contains(quint32(id))) ++id;
        if (id > std::numeric_limits<quint32>::max()) return {};
        usedIds.insert(quint32(id)); return quint32(id);
    };
    struct Placed { XmlElementPtr series; int oldIndex = -1; int owner = -1; }; // owner: index in final region
    QList<QList<Placed>> replacements; QHash<quint32, XmlElementPtr> updates; QSet<quint32> assignedIds;
    for (int i = 0; i < refs.size(); ++i) {
        const auto &ref = refs[i]; const bool fresh = ref.index < 0;
        const int old = editable[fresh ? 0 : ref.index]; const auto &prototype = *all[old];
        auto id = fresh ? std::optional<quint32>{} : Detail::dataId(prototype);
        if (!id || protectedIds.contains(*id) || assignedIds.contains(*id)) id = allocate();
        if (!id) return false;
        assignedIds.insert(*id); usedIds.insert(*id);
        const auto sourceId = fresh ? std::optional<quint32>{} : Detail::dataId(prototype);
        const auto *source = sourceId ? sourceData.value(*sourceId) : nullptr;
        if (!source && ref.valueFormula.isEmpty() && ref.categoryFormula.isEmpty()) return false;
        auto data = source ? source->clone() : element(QStringLiteral("data"));
        if (!source || sourceId != id) data->setAttribute({}, QStringLiteral("id"), QString::number(*id));
        const bool hierarchy = prototype.attr(u"layoutId") == u"treemap" || prototype.attr(u"layoutId") == u"sunburst";
        if (fresh || ref.categoryFormula != oldRefs[ref.index].categoryFormula) setFormula(*data, true, hierarchy, ref.categoryFormula);
        if (fresh || ref.valueFormula != oldRefs[ref.index].valueFormula) setFormula(*data, false, hierarchy, ref.valueFormula);
        updates.insert(*id, data);
        auto series = prototype.clone();
        if (fresh) freshIdentity(*series, i);
        if (fresh || ref.name != oldRefs[ref.index].name || ref.nameFormula != oldRefs[ref.index].nameFormula) title(*series, ref);
        setDataId(*series, *id);
        QList<Placed> group{{series, fresh ? -1 : old, -1}};
        for (int line : companions.value(old)) {
            auto companion = all[line]->clone(); if (fresh) freshIdentity(*companion, i);
            if (fresh || Detail::dataId(*all[line]) == Detail::dataId(prototype))
                setDataId(*companion, *id);
            group.append({companion, fresh ? -1 : line, 0}); // owner will become this group's final first index
        }
        replacements.append(group);
    }
    QList<Placed> placed; int replacement = 0;
    const auto appendGroup = [&]() {
        const int owner = int(placed.size());
        for (auto item : replacements[replacement++]) { if (item.owner >= 0) item.owner = owner; placed.append(item); }
    };
    for (int i = 0; i < all.size(); ++i) {
        if (editable.contains(i)) { if (replacement < replacements.size()) appendGroup(); }
        else if (!owned.contains(i)) placed.append({all[i]->clone(), i, -1});
    }
    while (replacement < replacements.size()) appendGroup();
    QHash<int, int> remapped;
    for (int i = 0; i < placed.size(); ++i) if (placed[i].oldIndex >= 0) remapped.insert(placed[i].oldIndex, i);
    for (auto &item : placed) {
        if (item.owner >= 0) item.series->setAttribute({}, QStringLiteral("ownerIdx"), QString::number(item.owner));
        else if (const auto owner = Detail::id(item.series.get(), u"ownerIdx")) {
            if (!remapped.contains(int(*owner))) return false;
            item.series->setAttribute({}, QStringLiteral("ownerIdx"), QString::number(remapped.value(int(*owner))));
        }
    }
    QSet<quint32> live;
    for (const auto &item : placed) if (const auto id = Detail::dataId(*item.series)) live.insert(*id);
    auto newData = allData->clone();
    for (auto &child : newData->children) if (child.element && child.element->is(ns(), u"data")) {
        const auto id = Detail::id(child.element.get(), u"id");
        if (id && updates.contains(*id)) { child.element = updates.take(*id); }
    }
    newData->children.removeIf([&](const auto &child) {
        const auto id = child.element && child.element->is(ns(), u"data") ? Detail::id(child.element.get(), u"id") : std::nullopt;
        return id && editableIds.contains(*id) && !live.contains(*id);
    });
    auto ids = updates.keys(); std::sort(ids.begin(), ids.end());
    for (quint32 id : ids) newData->insertElementBefore(updates.value(id), {u"extLst"});
    auto newRegion = region->clone(); newRegion->removeChildren(ns(), u"series");
    for (const auto &item : placed) newRegion->insertElementBefore(item.series, {u"extLst"});
    // All validation and allocation above used clones. Invalid requests leave
    // canonical XML byte-for-byte intact rather than partially replacing it.
    *allData = *newData; *region = *newRegion;
    return true;
}
} // namespace QindaOffice::Chart::Ex
