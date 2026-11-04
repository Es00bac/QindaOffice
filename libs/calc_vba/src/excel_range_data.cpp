// SPDX-License-Identifier: GPL-3.0-or-later
// Range's data tools (excel_objects.h): Sort (up to three keys, through
// calc_engine's stable sortRange, last key first), AutoFilter (value
// lists, as the sheet's filter model holds them) and Find / FindNext /
// FindPrevious.

#include "excel_objects.h"

#include "structure.h"

namespace QindaOffice::CalcVba {

Value RangeObject::sort(const Args &args)
{
    refresh();
    const ArgList a(args, {QStringLiteral("KEY1"), QStringLiteral("ORDER1"), QStringLiteral("KEY2"), QStringLiteral("TYPE"),
                           QStringLiteral("ORDER2"), QStringLiteral("KEY3"), QStringLiteral("ORDER3"), QStringLiteral("HEADER"),
                           QStringLiteral("ORDERCUSTOM"), QStringLiteral("MATCHCASE"), QStringLiteral("ORIENTATION")});
    const qint32 index = sheetIndex();
    Vba::Interpreter &vm = *m_st->vm;
    if (a.has(10) && vm.scalar(a.at(10)).toLong() == 2) raise(1004, QStringLiteral("Sorting left to right is not available in QindaCalc macros"));
    if (a.has(9) && vm.scalar(a.at(9)).toBool()) raise(1004, QStringLiteral("Case-sensitive sorting is not available in QindaCalc macros"));
    // A single cell sorts its current region, as Excel does.
    Calc::CellRange area = m_range;
    if (m_range.cellCount() == 1) area = static_cast<RangeObject *>(currentRegion().objectRef().get())->range();
    qint64 header = a.has(7) ? vm.scalar(a.at(7)).toLong() : 2;
    if (header == 0) { // xlGuess: a text first row over a column that has numbers
        const Calc::Value first = m_st->wb->cellValue(index, area.topLeft.row, area.topLeft.col);
        const Calc::Value second = m_st->wb->cellValue(index, qMin(area.topLeft.row + 1, area.bottomRight.row), area.topLeft.col);
        header = std::holds_alternative<QString>(first) && !std::holds_alternative<QString>(second) ? 1 : 2;
    }
    const int keys[3][2] = {{0, 1}, {2, 4}, {5, 6}};
    QList<QPair<qint32, bool>> plan;
    for (const auto &k : keys) {
        if (!a.has(k[0])) continue;
        const auto [keySheet, keyRange] = m_st->rangeArg(a.at(k[0]), sheetPtr());
        Q_UNUSED(keySheet);
        if (keyRange.topLeft.col < area.topLeft.col || keyRange.topLeft.col > area.bottomRight.col)
            raise(1004, QStringLiteral("The sort key is outside the range to sort"));
        const bool ascending = !a.has(k[1]) || vm.scalar(a.at(k[1])).toLong() != 2;
        plan.append({keyRange.topLeft.col, ascending});
    }
    if (plan.isEmpty()) raise(1004, QStringLiteral("Sort needs Key1"));
    if (m_st->macroProtected(sheetPtr()) && sheet().protection().sort) raise(1004, QStringLiteral("The sheet's protection does not allow sorting"));
    m_st->beforeChange(sheetPtr(), area);
    for (qsizetype i = plan.size() - 1; i >= 0; --i)
        Calc::sortRange(*m_st->wb, index, area, plan.at(i).first, plan.at(i).second, header == 1);
    m_st->afterChange(sheetPtr(), area);
    return Value::boolean(true);
}

Value RangeObject::autoFilter(const Args &args)
{
    refresh();
    const ArgList a(args, {QStringLiteral("FIELD"), QStringLiteral("CRITERIA1"), QStringLiteral("OPERATOR"),
                           QStringLiteral("CRITERIA2"), QStringLiteral("VISIBLEDROPDOWN")});
    Vba::Interpreter &vm = *m_st->vm;
    Calc::Sheet &s = sheet();
    if (m_st->macroProtected(sheetPtr()) && (s.protection().autoFilter || !s.autoFilter().active || !a.has(0)))
        raise(1004, QStringLiteral("Protection only permits changing criteria on an existing AutoFilter when AllowFiltering is enabled"));
    m_st->beforeChange(sheetPtr(), m_range, false);
    Calc::AutoFilter filter = s.autoFilter();
    if (!a.has(0)) {
        // No arguments: AutoFilter on or off, as the ribbon's button.
        if (filter.active) {
            s.setAutoFilter(Calc::AutoFilter());
        } else {
            filter = Calc::AutoFilter();
            filter.range = m_range.cellCount() == 1 ? static_cast<RangeObject *>(currentRegion().objectRef().get())->range() : m_range;
            filter.active = true;
            s.setAutoFilter(filter);
        }
        return Value::boolean(true);
    }
    if (!filter.active) {
        filter.range = m_range.cellCount() == 1 ? static_cast<RangeObject *>(currentRegion().objectRef().get())->range() : m_range;
        filter.active = true;
    }
    const qint64 field = vm.scalar(a.at(0)).toLong();
    const qint32 column = filter.range.topLeft.col + qint32(field) - 1;
    if (field < 1 || column > filter.range.bottomRight.col) raise(1004, QStringLiteral("AutoFilter method of Range class failed"));
    if (a.has(3) || (a.has(2) && vm.scalar(a.at(2)).toLong() != 7 && vm.scalar(a.at(2)).toLong() != 2)) {
        raise(1004, QStringLiteral("Only lists of values filter here; criteria with operators are not available in QindaCalc macros"));
    }
    if (!a.has(1)) {
        filter.allowed.remove(column);
    } else {
        QStringList values;
        const Value criteria = a.at(1);
        const auto add = [&](const Value &v) {
            QString text = vm.scalar(v).toString();
            if (text.startsWith(QLatin1Char('='))) text = text.mid(1);
            if (text.contains(QLatin1Char('<')) || text.contains(QLatin1Char('>')) || text.contains(QLatin1Char('*'))) {
                raise(1004, QStringLiteral("Only lists of values filter here; \"%1\" is a condition").arg(text));
            }
            values.append(text);
        };
        if (criteria.isArray()) {
            for (const Value &item : criteria.arrayRef()->items) add(item);
        } else {
            add(criteria);
        }
        filter.allowed.insert(column, values);
    }
    s.setAutoFilter(filter);
    return Value::boolean(true);
}

Value RangeObject::find(const Args &args, bool next, bool previous)
{
    refresh();
    Vba::Interpreter &vm = *m_st->vm;
    SessionState::Search &search = m_st->search;
    Calc::CellAddr after = m_range.topLeft;
    bool backwards = previous;
    if (!next) {
        const ArgList a(args, {QStringLiteral("WHAT"), QStringLiteral("AFTER"), QStringLiteral("LOOKIN"), QStringLiteral("LOOKAT"),
                               QStringLiteral("SEARCHORDER"), QStringLiteral("SEARCHDIRECTION"), QStringLiteral("MATCHCASE"),
                               QStringLiteral("MATCHBYTE"), QStringLiteral("SEARCHFORMAT")});
        search.what = vm.scalar(a.at(0)).toString();
        search.formulas = a.has(2) && vm.scalar(a.at(2)).toLong() == -4123;
        search.whole = a.has(3) && vm.scalar(a.at(3)).toLong() == 1;
        search.byColumns = a.has(4) && vm.scalar(a.at(4)).toLong() == 2;
        backwards = a.has(5) && vm.scalar(a.at(5)).toLong() == 2;
        search.matchCase = a.has(6) && vm.scalar(a.at(6)).toBool();
        search.sheetIdentity = sheet().identity();
        search.within = m_areas;
        search.revision = m_st->wb->rangeRevision();
        // Without After the search starts after the range's last cell, so
        // its first cell is found first.
        after = a.has(1) ? m_st->rangeArg(a.at(1), sheetPtr()).second.topLeft : m_range.bottomRight;
    } else {
        if (search.sheetIdentity.isNull()) return Value::object(nullptr);
        const ArgList a(args, {QStringLiteral("AFTER")});
        after = a.has(0) ? m_st->rangeArg(a.at(0), sheetPtr()).second.topLeft : m_range.topLeft;
    }
    const auto location = Calc::resolveRangeLocation(search.revision,m_st->wb->rangeRevision(),{search.sheetIdentity,search.within});
    if (!location || location->areas.isEmpty()) return Value::object(nullptr);
    const auto *searchSheet = m_st->sheetByIdentity(location->sheet);
    const qint32 index = m_st->indexOf(searchSheet);
    if (index < 0) return Value::object(nullptr);
    const Calc::Sheet &s = m_st->wb->sheetAt(index);
    // The matching cells, in search order, then the first one after `after`.
    QList<Calc::CellAddr> hits;
    const Qt::CaseSensitivity cs = search.matchCase ? Qt::CaseSensitive : Qt::CaseInsensitive;
    for (const auto &area : unionAreas(location->areas)) for (const auto &[addr, value] : m_st->wb->nonBlankCellsIn(index, area)) {
        QString text = Vba::Value(toVba(value)).toString();
        if (search.formulas) {
            if (const Calc::Cell *cell = s.cellAt(addr); cell && cell->hasFormula()) text = QLatin1Char('=') + cell->formula;
        }
        const bool match = search.whole ? text.compare(search.what, cs) == 0 : text.contains(search.what, cs);
        if (match) hits.append(addr);
    }
    if (hits.isEmpty()) return Value::object(nullptr);
    const auto key = [&search](const Calc::CellAddr &c) {
        return search.byColumns ? (qint64(c.col) << 32) | c.row : (qint64(c.row) << 32) | c.col;
    };
    std::sort(hits.begin(), hits.end(), [&key](const Calc::CellAddr &x, const Calc::CellAddr &y) { return key(x) < key(y); });
    const qint64 from = key(after);
    Calc::CellAddr found = backwards ? hits.last() : hits.first(); // wrap around
    if (backwards) {
        for (qsizetype i = hits.size() - 1; i >= 0; --i) {
            if (key(hits.at(i)) < from) { found = hits.at(i); break; }
        }
    } else {
        for (const Calc::CellAddr &hit : std::as_const(hits)) {
            if (key(hit) > from) { found = hit; break; }
        }
    }
    return Value::object(m_st->range(searchSheet, {found, found}));
}

} // namespace QindaOffice::CalcVba
