// SPDX-License-Identifier: GPL-3.0-or-later
// The Range object (excel_objects.h): its members, values and formulas,
// and navigation — Cells, Item, Offset, Resize, Rows, Columns, End,
// CurrentRegion, EntireRow, EntireColumn, Address.

#include "excel_objects.h"

#include "number_format.h"
#include "range_math.h"
#include "table_edit.h"

#include <QRegularExpression>
#include <QSet>

namespace QindaOffice::CalcVba {
namespace {

bool isDateFormat(const QString &code)
{
    QString bare;
    bool quoted = false;
    for (const QChar c : code) {
        if (c == QLatin1Char('"')) quoted = !quoted;
        else if (!quoted) bare += c.toLower();
    }
    bare.remove(QRegularExpression(QStringLiteral("\\[[^]]*\\]")));
    if (bare.contains(QLatin1String("general"))) return false;
    return bare.contains(QLatin1Char('y')) || bare.contains(QLatin1Char('d')) || bare.contains(QLatin1Char('h'))
        || (bare.contains(QLatin1Char('s')) && !bare.contains(QLatin1Char('#'))) || (bare.contains(QLatin1Char('m')) && !bare.contains(QLatin1Char('0')));
}

const QSet<QString> &members()
{
    static const QSet<QString> names = {
        QStringLiteral("VALUE"), QStringLiteral("VALUE2"), QStringLiteral("FORMULA"), QStringLiteral("FORMULAR1C1"),
        QStringLiteral("FORMULALOCAL"), QStringLiteral("HASFORMULA"), QStringLiteral("TEXT"), QStringLiteral("ADDRESS"),
        QStringLiteral("ROW"), QStringLiteral("COLUMN"), QStringLiteral("ROWS"), QStringLiteral("COLUMNS"), QStringLiteral("COUNT"),
        QStringLiteral("COUNTLARGE"), QStringLiteral("CELLS"), QStringLiteral("ITEM"), QStringLiteral("OFFSET"), QStringLiteral("RESIZE"),
        QStringLiteral("END"), QStringLiteral("CURRENTREGION"), QStringLiteral("ENTIREROW"), QStringLiteral("ENTIRECOLUMN"),
        QStringLiteral("SELECT"), QStringLiteral("ACTIVATE"), QStringLiteral("CLEAR"), QStringLiteral("CLEARCONTENTS"),
        QStringLiteral("CLEARFORMATS"), QStringLiteral("CLEARCOMMENTS"), QStringLiteral("ADDCOMMENT"), QStringLiteral("INSERT"),
        QStringLiteral("DELETE"), QStringLiteral("COPY"), QStringLiteral("CUT"), QStringLiteral("PASTESPECIAL"), QStringLiteral("SORT"),
        QStringLiteral("AUTOFILTER"), QStringLiteral("FIND"), QStringLiteral("FINDNEXT"), QStringLiteral("FINDPREVIOUS"),
        QStringLiteral("MERGE"), QStringLiteral("UNMERGE"), QStringLiteral("MERGECELLS"), QStringLiteral("AUTOFIT"),
        QStringLiteral("CALCULATE"), QStringLiteral("FONT"), QStringLiteral("INTERIOR"), QStringLiteral("NUMBERFORMAT"),
        QStringLiteral("HORIZONTALALIGNMENT"), QStringLiteral("VERTICALALIGNMENT"), QStringLiteral("WRAPTEXT"),
        QStringLiteral("COLUMNWIDTH"), QStringLiteral("ROWHEIGHT"), QStringLiteral("HIDDEN"), QStringLiteral("WIDTH"),
        QStringLiteral("HEIGHT"), QStringLiteral("WORKSHEET"), QStringLiteral("PARENT"), QStringLiteral("APPLICATION"),
        QStringLiteral("NAME"), QStringLiteral("LOCKED"), QStringLiteral("AREAS")};
    return names;
}

} // namespace

RangeObject::RangeObject(std::shared_ptr<SessionState> st, const Calc::Sheet *sheet, const Calc::CellRange &range)
    : RangeObject(std::move(st), sheet, QList<Calc::CellRange>{range}, View::Cells)
{
}

RangeObject::RangeObject(std::shared_ptr<SessionState> st, const Calc::Sheet *sheet, const QList<Calc::CellRange> &areas, View view)
    : m_st(std::move(st))
    , m_sheetIdentity(m_st->sheet(sheet).identity())
    , m_areas(unionAreas(areas))
    , m_view(view)
{
    if (m_areas.isEmpty()) raise(1004, QStringLiteral("A Range must contain cells"));
    m_range = m_areas.first();
    m_originalAreas = m_areas;
    m_originalSheetIdentity = m_sheetIdentity;
    m_originalRevision = m_st->wb->rangeRevision();
    m_resolvedRevision = m_originalRevision;
}

void RangeObject::refresh() const
{
    const auto &current = m_st->wb->rangeRevision();
    if (current != m_resolvedRevision) {
        const auto resolved = Calc::resolveRangeLocation(m_originalRevision, current, {m_originalSheetIdentity,m_originalAreas});
        m_areas = resolved ? unionAreas(resolved->areas) : QList<Calc::CellRange>{};
        if (resolved) m_sheetIdentity = resolved->sheet;
        m_resolvedRevision = current;
        if (!m_areas.isEmpty()) m_range = m_areas.first();
    }
    if (m_areas.isEmpty()) raise(1004, QStringLiteral("The cells this Range referred to no longer form a range on one worksheet"));
    (void)m_st->sheetByIdentity(m_sheetIdentity);
}

Calc::CellRange RangeObject::range() const
{
    refresh();
    if (m_areas.size() != 1) raise(1004, QStringLiteral("This operation requires a single rectangular range"));
    return m_range;
}
qint64 RangeObject::cellCount() const { refresh(); qint64 n = 0; for (const auto &area : m_areas) n += area.cellCount(); return n; }
bool RangeObject::contains(const Calc::CellAddr &cell) const { refresh(); for (const auto &area : m_areas) if (area.contains(cell)) return true; return false; }
Value RangeObject::areaAt(qsizetype index) const { refresh(); return Value::object(m_st->range(sheetPtr(), m_areas.at(index))); }

qint32 RangeObject::sheetIndex() const
{
    const qint32 index = m_st->indexOf(sheetPtr());
    if (index < 0) raise(424, QStringLiteral("The sheet this range belonged to was deleted"));
    return index;
}

bool RangeObject::hasMember(const QString &name) const
{
    return members().contains(name);
}

Value RangeObject::cellValue(qint32 sheet, const Calc::CellAddr &addr, bool value2) const
{
    const Calc::Value v = m_st->wb->cellValue(sheet, addr.row, addr.col);
    Value out = toVba(v);
    if (!value2 && std::holds_alternative<double>(v)) {
        const Calc::CellStyle *style = m_st->wb->style(m_st->wb->sheetAt(sheet).styleIdAt(addr));
        if (style && isDateFormat(style->numberFormat)) {
            const double serial = std::get<double>(v);
            if (serial >= -657434.0 && serial < 2958466.0) out = Value::date(serial);
        } else if (style && (style->numberFormat.contains(QLatin1Char('$')) || style->numberFormat.contains(QChar(0x20AC)))) {
            out = Value::currency(std::get<double>(v));
        }
    }
    return out;
}

Value RangeObject::values(bool value2) const
{
    refresh();
    const qint32 index = sheetIndex();
    if (m_range.cellCount() == 1) return cellValue(index, m_range.topLeft, value2);
    if (m_range.cellCount() > 5'000'000) raise(7);
    const qint32 rows = m_range.bottomRight.row - m_range.topLeft.row + 1;
    const qint32 cols = m_range.bottomRight.col - m_range.topLeft.col + 1;
    auto array = std::make_shared<Vba::Array>();
    array->bounds = {{1, rows}, {1, cols}};
    array->items = QList<Value>(qsizetype(rows) * cols);
    // Sparse: only the cells that hold something are read.
    for (const auto &[addr, value] : m_st->wb->nonBlankCellsIn(index, m_range)) {
        Q_UNUSED(value);
        array->items[qsizetype(addr.row - m_range.topLeft.row) + qsizetype(addr.col - m_range.topLeft.col) * rows] =
            cellValue(index, addr, value2);
    }
    return Value::array(array);
}

void RangeObject::refuseArrayPart() const
{
    refresh();
    const qint32 index = sheetIndex();
    QSet<quint64> checked;
    const auto check = [&](const Calc::CellRange &block) {
        const auto key = quint64(quint32(block.topLeft.col)) << 32 | quint32(block.topLeft.row);
        if (checked.contains(key)) return;
        checked.insert(key);
        bool overlaps = false;
        for (const auto &area : m_areas) overlaps = overlaps || Calc::rangesOverlap(area, block);
        if (overlaps && !Calc::coveredBy(block, m_areas)) raise(1004, QStringLiteral("You can't change part of an array."));
    };
    if (cellCount() <= 100000) {
        // Preserve constant-time single-cell writes in large sparse sheets.
        for (const auto &area : m_areas) for (qint32 r = area.topLeft.row; r <= area.bottomRight.row; ++r)
            for (qint32 c = area.topLeft.col; c <= area.bottomRight.col; ++c)
                if (const auto block = m_st->wb->arrayBlockAt(index, {r,c})) check(*block);
    } else {
        // Large clears still check arrays, including an anchor outside the
        // selection whose block overlaps it. Never skip this guard by size.
        for (auto it = sheet().cells().cbegin(); it != sheet().cells().cend(); ++it)
            if (it.value().isArrayAnchor()) check(it.value().arrayRange);
    }
}

void RangeObject::writeCell(qint32 sheet, const Calc::CellAddr &addr, const Value &v)
{
    Calc::Workbook &wb = *m_st->wb;
    const auto withFormat = [&](const QString &format) {
        const Calc::CellStyle *style = wb.style(wb.sheetAt(sheet).styleIdAt(addr));
        if (style && style->numberFormat != QLatin1String("General")) return;
        Calc::CellStyle patched = style ? *style : Calc::CellStyle();
        patched.numberFormat = format;
        wb.sheetAt(sheet).setStyleIdAt(addr, wb.addStyle(patched));
    };
    switch (v.type()) {
    case Vba::VType::Empty:
    case Vba::VType::Null:
        wb.setCellValue(sheet, addr, Calc::Value());
        return;
    case Vba::VType::String:
        Calc::setTableAwareInput(wb, sheet, addr, v.rawString());
        return;
    case Vba::VType::Date:
        wb.setCellValue(sheet, addr, v.toDouble());
        withFormat(v.toDouble() < 1 ? QStringLiteral("h:mm:ss AM/PM") : QStringLiteral("m/d/yyyy"));
        return;
    case Vba::VType::Currency:
        wb.setCellValue(sheet, addr, v.toDouble());
        withFormat(QStringLiteral("\"$\"#,##0.00"));
        return;
    case Vba::VType::Object:
    case Vba::VType::Array:
    case Vba::VType::Udt:
        raise(13);
    default:
        wb.setCellValue(sheet, addr, toCalc(v));
    }
}

void RangeObject::setValues(const Value &value)
{
    refresh();
    const qint32 index = sheetIndex();
    if (value.isArray() && m_areas.size() > 1)
        raise(1004, QStringLiteral("Assign arrays to each Area separately"));
    if (value.isObject() || value.type() == Vba::VType::Udt) raise(13);
    if (cellCount() > 2'000'000) raise(7);
    for (const auto &area : m_areas) m_st->checkChange(sheetPtr(), area);
    refuseArrayPart();
    m_st->beginChange();
    Calc::Workbook &wb = *m_st->wb;
    {
    // One recalculation for all the cells, before Worksheet_Change runs.
    wb.beginBatch();
    struct End {
        Calc::Workbook &wb;
        ~End() { wb.endBatch(); }
    } end{wb};
    if (value.isArray()) {
        const std::shared_ptr<Vba::Array> &array = value.arrayRef();
        if (array->bounds.size() > 2) raise(13);
        const bool twoD = array->bounds.size() == 2;
        const qint64 rows = !array->allocated() ? 0 : twoD ? array->bounds[0].second - array->bounds[0].first + 1 : 1;
        const qint64 cols = !array->allocated() ? 0 : twoD ? array->bounds[1].second - array->bounds[1].first + 1
                                                            : array->bounds[0].second - array->bounds[0].first + 1;
        for (qint32 r = m_range.topLeft.row; r <= m_range.bottomRight.row; ++r) {
            for (qint32 c = m_range.topLeft.col; c <= m_range.bottomRight.col; ++c) {
                const qint64 i = r - m_range.topLeft.row;
                const qint64 j = c - m_range.topLeft.col;
                // A single row or column repeats; cells beyond the array get #N/A.
                const qint64 ai = rows == 1 ? 0 : i;
                const qint64 aj = cols == 1 && !twoD ? 0 : j;
                if (ai >= rows || aj >= cols || (twoD && cols == 1 && j > 0 && rows > 1)) {
                    writeCell(index, {r, c}, Value::error(2042));
                    continue;
                }
                const Value item = twoD ? array->items.at(array->offset({array->bounds[0].first + ai, array->bounds[1].first + aj}))
                                        : array->items.at(array->offset({array->bounds[0].first + aj}));
                writeCell(index, {r, c}, item.isObject() ? m_st->vm->scalar(item) : item);
            }
        }
    } else {
        for (const auto &area : m_areas) for (qint32 r = area.topLeft.row; r <= area.bottomRight.row; ++r) {
            for (qint32 c = area.topLeft.col; c <= area.bottomRight.col; ++c) writeCell(index, {r, c}, value);
        }
    }
    }
    m_st->afterAreaChange(sheetPtr(), m_areas);
}

Value RangeObject::formulas(bool r1c1) const
{
    refresh();
    const qint32 index = sheetIndex();
    const Calc::Sheet &s = sheet();
    const auto one = [&](const Calc::CellAddr &addr) {
        const Calc::Cell *cell = s.cellAt(addr);
        if (cell && cell->hasFormula()) {
            const QString a1 = QLatin1Char('=') + cell->formula;
            return Value::string(r1c1 ? formulaToR1C1(a1, addr) : a1);
        }
        const Calc::Value v = m_st->wb->cellValue(index, addr.row, addr.col);
        if (std::holds_alternative<std::monostate>(v)) return Value::string({});
        return Value::string(toVba(v).toString());
    };
    if (m_range.cellCount() == 1) return one(m_range.topLeft);
    if (m_range.cellCount() > 5'000'000) raise(7);
    const qint32 rows = m_range.bottomRight.row - m_range.topLeft.row + 1;
    const qint32 cols = m_range.bottomRight.col - m_range.topLeft.col + 1;
    auto array = std::make_shared<Vba::Array>();
    array->bounds = {{1, rows}, {1, cols}};
    for (qint32 c = 0; c < cols; ++c) {
        for (qint32 r = 0; r < rows; ++r) array->items.append(one({m_range.topLeft.row + r, m_range.topLeft.col + c}));
    }
    return Value::array(array);
}

void RangeObject::setFormulas(const Value &value, bool r1c1)
{
    refresh();
    if (!r1c1 || value.isArray()) {
        if (value.isArray() && r1c1) raise(13);
        setValues(value.isArray() ? value : Value::string(value.toString()));
        return;
    }
    // R1C1 is relative to each cell: convert per cell.
    const qint32 index = sheetIndex();
    if (cellCount() > 2'000'000) raise(7);
    for (const auto &area : m_areas) m_st->checkChange(sheetPtr(), area);
    refuseArrayPart();
    m_st->beginChange();
    m_st->wb->beginBatch();
    for (const auto &area : m_areas) for (qint32 r = area.topLeft.row; r <= area.bottomRight.row; ++r) {
        for (qint32 c = area.topLeft.col; c <= area.bottomRight.col; ++c) {
            Calc::setTableAwareInput(*m_st->wb, index, {r, c}, formulaFromR1C1(value.toString(), {r, c}));
        }
    }
    m_st->wb->endBatch();
    m_st->afterAreaChange(sheetPtr(), m_areas);
}

Value RangeObject::cellAt(qint64 row, qint64 col) const
{
    refresh();
    const qint64 r = m_range.topLeft.row + row - 1;
    const qint64 c = m_range.topLeft.col + col - 1;
    if (r < 0 || c < 0 || r > kMaxRow || c > kMaxCol) raise(1004, QStringLiteral("Application-defined or object-defined error"));
    return Value::object(m_st->range(sheetPtr(), {{qint32(r), qint32(c)}, {qint32(r), qint32(c)}}));
}

Value RangeObject::item(const Args &args) const
{
    refresh();
    const qint32 rows = m_range.bottomRight.row - m_range.topLeft.row + 1;
    const qint32 cols = m_range.bottomRight.col - m_range.topLeft.col + 1;
    const ArgList a(args, {QStringLiteral("ROWINDEX"), QStringLiteral("COLUMNINDEX")});
    if (m_view != View::Cells) {
        if (a.has(1)) raise(1004, QStringLiteral("Row and column collections take one index"));
        const auto index = m_st->vm->scalar(a.at(0));
        qint64 i = 0;
        if (m_view == View::Columns && index.type() == Vba::VType::String) {
            const auto column = Calc::colFromName(index.rawString().toUpper());
            if (!column) raise(13);
            i = *column + 1;
        } else i = index.toLong();
        if (m_view == View::Rows) {
            if (m_range.topLeft.row + i - 1 < 0 || m_range.topLeft.row + i - 1 > kMaxRow) raise(1004);
            auto row = std::make_shared<RangeObject>(m_st, sheetPtr(),
                                                     Calc::CellRange{{qint32(m_range.topLeft.row + i - 1), m_range.topLeft.col},
                                                                     {qint32(m_range.topLeft.row + i - 1), m_range.bottomRight.col}});
            return Value::object(row);
        }
        if (m_range.topLeft.col + i - 1 < 0 || m_range.topLeft.col + i - 1 > kMaxCol) raise(1004);
        return Value::object(std::make_shared<RangeObject>(m_st, sheetPtr(),
                                                           Calc::CellRange{{m_range.topLeft.row, qint32(m_range.topLeft.col + i - 1)},
                                                                           {m_range.bottomRight.row, qint32(m_range.topLeft.col + i - 1)}}));
    }
    if (a.has(1)) {
        const Value colArg = m_st->vm->scalar(a.at(1));
        qint64 col = 0;
        if (colArg.type() == Vba::VType::String) { // Cells(1, "B")
            const auto named = Calc::colFromName(colArg.rawString().toUpper());
            if (!named) raise(13);
            col = *named + 1;
        } else {
            col = colArg.toLong();
        }
        return cellAt(m_st->vm->scalar(a.at(0)).toLong(), col);
    }
    const qint64 n = m_st->vm->scalar(a.at(0)).toLong();
    if (n < 1) raise(1004);
    return cellAt((n - 1) / cols + 1, (n - 1) % cols + 1);
    Q_UNUSED(rows);
}

QList<Value> RangeObject::enumerate(Vba::Interpreter &vm)
{
    refresh();
    Q_UNUSED(vm);
    QList<Value> out;
    if (cellCount() > 5'000'000) raise(7);
    if (m_view == View::Rows) {
        for (qint32 r = m_range.topLeft.row; r <= m_range.bottomRight.row; ++r)
            out.append(Value::object(m_st->range(sheetPtr(), {{r, m_range.topLeft.col}, {r, m_range.bottomRight.col}})));
    } else if (m_view == View::Columns) {
        for (qint32 c = m_range.topLeft.col; c <= m_range.bottomRight.col; ++c)
            out.append(Value::object(m_st->range(sheetPtr(), {{m_range.topLeft.row, c}, {m_range.bottomRight.row, c}})));
    } else {
        for (const auto &area : m_areas) for (qint32 r = area.topLeft.row; r <= area.bottomRight.row; ++r) {
            for (qint32 c = area.topLeft.col; c <= area.bottomRight.col; ++c)
                out.append(Value::object(m_st->range(sheetPtr(), {{r, c}, {r, c}})));
        }
    }
    return out;
}

Value RangeObject::defaultGet(Vba::Interpreter &vm, const Args &args)
{
    refresh();
    Q_UNUSED(vm);
    if (!args.isEmpty()) return item(args);
    return values(false);
}

void RangeObject::defaultAssign(Vba::Interpreter &vm, const Args &args, const Value &value)
{
    refresh();
    if (!args.isEmpty()) {
        const Value cell = item(args);
        cell.objectRef()->defaultAssign(vm, {}, value);
        return;
    }
    setValues(value);
}

} // namespace QindaOffice::CalcVba
