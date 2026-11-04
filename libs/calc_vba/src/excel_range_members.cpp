// SPDX-License-Identifier: GPL-3.0-or-later
// The Range object's members (excel_objects.h): what each name does, the
// navigation (Offset, Resize, End, CurrentRegion, EntireRow/Column),
// Address, Text, and the property assignments.

#include "excel_objects.h"

#include "number_format.h"

namespace QindaOffice::CalcVba {
namespace {

bool blank(const Calc::Workbook &wb, qint32 sheet, qint32 row, qint32 col)
{
    return std::holds_alternative<std::monostate>(wb.cellValue(sheet, row, col));
}

} // namespace

Value RangeObject::end(qint64 direction) const
{
    refresh();
    const qint32 index = sheetIndex();
    const Calc::Workbook &wb = *m_st->wb;
    qint32 dr = 0;
    qint32 dc = 0;
    switch (direction) {
    case -4162: dr = -1; break; // xlUp
    case -4121: dr = 1; break;  // xlDown
    case -4159: dc = -1; break; // xlToLeft
    case -4161: dc = 1; break;  // xlToRight
    default: raise(1004, QStringLiteral("End takes xlUp, xlDown, xlToLeft or xlToRight"));
    }
    const auto inside = [](qint32 r, qint32 c) { return r >= 0 && c >= 0 && r <= kMaxRow && c <= kMaxCol; };
    Calc::CellAddr at = m_range.topLeft;
    if (!inside(at.row + dr, at.col + dc)) return Value::object(m_st->range(sheetPtr(), {at, at}));
    const bool hereBlank = blank(wb, index, at.row, at.col);
    const bool nextBlank = blank(wb, index, at.row + dr, at.col + dc);
    if (!hereBlank && !nextBlank) {
        // Along the block to its last filled cell.
        while (inside(at.row + dr, at.col + dc) && !blank(wb, index, at.row + dr, at.col + dc)) {
            at.row += dr;
            at.col += dc;
        }
    } else {
        // Over the gap to the next filled cell, or the sheet's edge: the
        // nearest filled cell in that direction, found among the cells.
        qint32 best = dr > 0 ? kMaxRow : dr < 0 ? 0 : dc > 0 ? kMaxCol : 0;
        const Calc::CellRange line = dr != 0 ? Calc::CellRange{{0, at.col}, {kMaxRow, at.col}}
                                             : Calc::CellRange{{at.row, 0}, {at.row, kMaxCol}};
        for (const auto &[addr, value] : wb.nonBlankCellsIn(index, line)) {
            Q_UNUSED(value);
            const qint32 pos = dr != 0 ? addr.row : addr.col;
            const qint32 from = dr != 0 ? at.row : at.col;
            if ((dr + dc) > 0 && pos > from && pos < best) best = pos;
            if ((dr + dc) < 0 && pos < from && pos > best) best = pos;
        }
        if (dr != 0) at.row = best;
        else at.col = best;
    }
    return Value::object(m_st->range(sheetPtr(), {at, at}));
}

Value RangeObject::currentRegion() const
{
    refresh();
    const qint32 index = sheetIndex();
    const Calc::Workbook &wb = *m_st->wb;
    Calc::CellRange r{m_range.topLeft, m_range.topLeft};
    // Grow while any cell next to the region (diagonals too) is filled.
    for (int guard = 0; guard < 100000; ++guard) {
        const Calc::CellRange ring{{qMax(0, r.topLeft.row - 1), qMax(0, r.topLeft.col - 1)},
                                   {qMin(kMaxRow, r.bottomRight.row + 1), qMin(kMaxCol, r.bottomRight.col + 1)}};
        Calc::CellRange grown = r;
        for (const auto &[addr, value] : wb.nonBlankCellsIn(index, ring)) {
            Q_UNUSED(value);
            grown.topLeft.row = qMin(grown.topLeft.row, addr.row);
            grown.topLeft.col = qMin(grown.topLeft.col, addr.col);
            grown.bottomRight.row = qMax(grown.bottomRight.row, addr.row);
            grown.bottomRight.col = qMax(grown.bottomRight.col, addr.col);
        }
        if (grown == r) break;
        r = grown;
    }
    return Value::object(m_st->range(sheetPtr(), r));
}

Value RangeObject::invoke(Vba::Interpreter &vm, const QString &name, const Args &args)
{
    refresh();
    const auto arg = [&](int i) { return i < args.size() && !args.at(i).missing ? vm.scalar(args.at(i).value) : Value(); };
    const qint32 rows = m_range.bottomRight.row - m_range.topLeft.row + 1;
    const qint32 cols = m_range.bottomRight.col - m_range.topLeft.col + 1;
    if (name == QLatin1String("AREAS")) {
        auto self = std::dynamic_pointer_cast<RangeObject>(weak_from_this().lock());
        if (!self) self = std::make_shared<RangeObject>(m_st, sheetPtr(), m_areas, m_view);
        auto collection = areaCollection(self);
        return args.isEmpty() ? Value::object(collection) : collection->defaultGet(vm, args);
    }
    if (m_areas.size() > 1) {
        static const QSet<QString> rectangular{QStringLiteral("INSERT"), QStringLiteral("DELETE"),
            QStringLiteral("CUT"), QStringLiteral("PASTESPECIAL"), QStringLiteral("SORT"), QStringLiteral("AUTOFILTER"),
            QStringLiteral("MERGE"), QStringLiteral("UNMERGE"), QStringLiteral("MERGECELLS"), QStringLiteral("NAME")};
        if (rectangular.contains(name)) (void)range();
    }
    if (name == QLatin1String("VALUE")) return values(false);
    if (name == QLatin1String("VALUE2")) return values(true);
    if (name == QLatin1String("FORMULA") || name == QLatin1String("FORMULALOCAL")) return formulas(false);
    if (name == QLatin1String("FORMULAR1C1")) return formulas(true);
    if (name == QLatin1String("HASFORMULA")) {
        if (cellCount() == 1) {
            const auto *cell = sheet().cellAt(m_range.topLeft);
            return Value::boolean(cell && cell->hasFormula());
        }
        qint64 formulas = 0;
        for (auto it = sheet().cells().cbegin(); it != sheet().cells().cend(); ++it) {
            const Calc::CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if (it.value().hasFormula() && contains(at)) ++formulas;
        }
        return formulas == 0 ? Value::boolean(false) : formulas == cellCount() ? Value::boolean(true) : Value::null();
    }
    if (name == QLatin1String("TEXT")) {
        const Calc::Value v = m_st->wb->cellValue(sheetIndex(), m_range.topLeft.row, m_range.topLeft.col);
        return Value::string(Calc::formatWithCode(v, styleOf().numberFormat).text);
    }
    if (name == QLatin1String("ADDRESS")) {
        const ArgList a(args, {QStringLiteral("ROWABSOLUTE"), QStringLiteral("COLUMNABSOLUTE"), QStringLiteral("REFERENCESTYLE"),
                               QStringLiteral("EXTERNAL"), QStringLiteral("RELATIVETO")});
        const bool absRow = !a.has(0) || vm.scalar(a.at(0)).toBool();
        const bool absCol = !a.has(1) || vm.scalar(a.at(1)).toBool();
        const bool r1c1 = a.has(2) && vm.scalar(a.at(2)).toLong() == -4150;
        Calc::CellAddr relativeTo{0, 0};
        if (a.has(4)) relativeTo = m_st->rangeArg(a.at(4), sheetPtr()).second.topLeft;
        QStringList parts;
        for (const auto &area : m_areas) parts.append(addressText(area, absRow, absCol, r1c1, relativeTo));
        QString text = parts.join(QLatin1Char(','));
        if (a.has(3) && vm.scalar(a.at(3)).toBool()) {
            const QString book = m_st->ui.fullName ? m_st->ui.fullName().section(QLatin1Char('/'), -1) : QString();
            text = QStringLiteral("[%1]%2!").arg(book.isEmpty() ? QStringLiteral("Book1") : book, Calc::quotedSheetName(sheet().name())) + text;
        }
        return Value::string(text);
    }
    if (name == QLatin1String("ROW")) return Value::longValue(m_range.topLeft.row + 1);
    if (name == QLatin1String("COLUMN")) return Value::longValue(m_range.topLeft.col + 1);
    if (name == QLatin1String("COUNT") || name == QLatin1String("COUNTLARGE")) {
        const qint64 n = m_view == View::Rows ? rows : m_view == View::Columns ? cols : cellCount();
        if (name == QLatin1String("COUNT") && n > 2147483647LL) raise(6);
        return name == QLatin1String("COUNT") && n <= 2147483647LL ? Value::longValue(n) : Value::number(double(n));
    }
    if (name == QLatin1String("ROWS") || name == QLatin1String("COLUMNS")) {
        auto view = std::make_shared<RangeObject>(m_st, sheetPtr(), m_range);
        view->setView(name == QLatin1String("ROWS") ? View::Rows : View::Columns);
        return args.isEmpty() ? Value::object(view) : view->item(args);
    }
    if (name == QLatin1String("CELLS")) {
        if (args.isEmpty()) return Value::object(std::make_shared<RangeObject>(m_st, sheetPtr(), m_areas, View::Cells));
        RangeObject cells(m_st, sheetPtr(), m_range);
        return cells.item(args);
    }
    if (name == QLatin1String("ITEM")) return item(args);
    if (name == QLatin1String("OFFSET")) {
        const ArgList a(args, {QStringLiteral("ROWOFFSET"), QStringLiteral("COLUMNOFFSET")});
        const qint64 dr = a.has(0) ? vm.scalar(a.at(0)).toLong() : 0;
        const qint64 dc = a.has(1) ? vm.scalar(a.at(1)).toLong() : 0;
        QList<Calc::CellRange> moved;
        for (const auto &area : m_areas) {
            if (area.topLeft.row + dr < 0 || area.topLeft.col + dc < 0 || area.bottomRight.row + dr > kMaxRow || area.bottomRight.col + dc > kMaxCol) raise(1004);
            moved.append(Calc::CellRange{{qint32(area.topLeft.row + dr), qint32(area.topLeft.col + dc)},
                {qint32(area.bottomRight.row + dr), qint32(area.bottomRight.col + dc)}});
        }
        return Value::object(m_st->multiRange(sheetPtr(), moved));
    }
    if (name == QLatin1String("RESIZE")) {
        const ArgList a(args, {QStringLiteral("ROWSIZE"), QStringLiteral("COLUMNSIZE")});
        QList<Calc::CellRange> resized;
        for (const auto &area : m_areas) {
            const qint64 h = a.has(0) ? vm.scalar(a.at(0)).toLong() : area.bottomRight.row - area.topLeft.row + 1;
            const qint64 w = a.has(1) ? vm.scalar(a.at(1)).toLong() : area.bottomRight.col - area.topLeft.col + 1;
            if (h < 1 || w < 1 || area.topLeft.row + h - 1 > kMaxRow || area.topLeft.col + w - 1 > kMaxCol) raise(1004);
            resized.append(Calc::CellRange{area.topLeft, {qint32(area.topLeft.row + h - 1), qint32(area.topLeft.col + w - 1)}});
        }
        return Value::object(m_st->multiRange(sheetPtr(), resized));
    }

    if (name == QLatin1String("END")) return end(arg(0).toLong());
    if (name == QLatin1String("CURRENTREGION")) return currentRegion();
    if (name == QLatin1String("ENTIREROW") || name == QLatin1String("ENTIRECOLUMN")) {
        QList<Calc::CellRange> entire;
        for (const auto &area : m_areas) entire.append(name == QLatin1String("ENTIREROW")
            ? Calc::CellRange{{area.topLeft.row, 0}, {area.bottomRight.row, kMaxCol}}
            : Calc::CellRange{{0, area.topLeft.col}, {kMaxRow, area.bottomRight.col}});
        return Value::object(m_st->multiRange(sheetPtr(), entire));
    }
    if (name == QLatin1String("WORKSHEET") || name == QLatin1String("PARENT")) return Value::object(m_st->sheetObject(sheetPtr()));
    if (name == QLatin1String("APPLICATION")) return Value::object(m_st->applicationObject());
    if (name == QLatin1String("FONT") || name == QLatin1String("INTERIOR")) {
        return Value::object(std::make_shared<FormatObject>(std::make_shared<RangeObject>(m_st, sheetPtr(), m_areas, View::Cells),
                                                            name == QLatin1String("FONT")));
    }
    if (name == QLatin1String("SELECT") || name == QLatin1String("ACTIVATE")) {
        select(name == QLatin1String("ACTIVATE"));
        return Value::boolean(true);
    }
    if (name == QLatin1String("CLEAR")) { clear(true, true); return {}; }
    if (name == QLatin1String("CLEARCONTENTS")) { clear(true, false); return {}; }
    if (name == QLatin1String("CLEARFORMATS")) { clear(false, true); return {}; }
    if (name == QLatin1String("INSERT") || name == QLatin1String("DELETE")) {
        const bool insert = name == QLatin1String("INSERT");
        const ArgList a(args, insert ? QStringList{QStringLiteral("SHIFT"), QStringLiteral("COPYORIGIN")}
                                     : QStringList{QStringLiteral("SHIFT")});
        insertOrDelete(insert, a.has(0) ? vm.scalar(a.at(0)) : Value(), a.has(1) ? vm.scalar(a.at(1)) : Value());
        return {};
    }
    if (name == QLatin1String("SORT")) return sort(args);
    if (name == QLatin1String("AUTOFILTER")) return autoFilter(args);
    if (name == QLatin1String("FIND")) return find(args, false, false);
    if (name == QLatin1String("FINDNEXT")) return find(args, true, false);
    if (name == QLatin1String("FINDPREVIOUS")) return find(args, true, true);
    if (name == QLatin1String("AUTOFIT")) {
        autoFit();
        return {};
    }
    if (name == QLatin1String("CALCULATE")) {
        m_st->wb->recalcAll();
        return {};
    }
    if (const std::optional<Value> v = styleProperty(name)) return *v;
    if (const std::optional<Value> g = geometry(name)) return *g;
    if (name == QLatin1String("COPY") || name == QLatin1String("CUT") || name == QLatin1String("PASTESPECIAL")
        || name == QLatin1String("MERGE") || name == QLatin1String("UNMERGE") || name == QLatin1String("CLEARCOMMENTS")
        || name == QLatin1String("ADDCOMMENT") || name == QLatin1String("NAME") || name == QLatin1String("MERGECELLS")) {
        return invokeEdit(vm, name, args);
    }
    noMember(name);
}

void RangeObject::assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet)
{
    refresh();
    if (isSet) Object::assign(vm, name, args, value, isSet);
    if (name == QLatin1String("VALUE") || name == QLatin1String("VALUE2")) return setValues(value);
    if (name == QLatin1String("FORMULA") || name == QLatin1String("FORMULALOCAL")) return setFormulas(value, false);
    if (name == QLatin1String("FORMULAR1C1")) return setFormulas(value, true);
    if (name == QLatin1String("NAME")) {
        (void)range();
        m_st->beforeStructureChange(nullptr);
        Calc::RangeRef ref;
        ref.sheet = Calc::quotedSheetName(sheet().name());
        ref.range = m_range;
        ref.absRow0 = ref.absCol0 = ref.absRow1 = ref.absCol1 = true;
        m_st->wb->defineName(value.toString(), ref);
        return;
    }
    if (name == QLatin1String("MERGECELLS")) {
        invokeEdit(vm, value.toBool() ? QStringLiteral("MERGE") : QStringLiteral("UNMERGE"), {});
        return;
    }
    if (setStyleProperty(name, value) || setGeometry(name, value)) return;
    Object::assign(vm, name, args, value, isSet);
}

} // namespace QindaOffice::CalcVba
