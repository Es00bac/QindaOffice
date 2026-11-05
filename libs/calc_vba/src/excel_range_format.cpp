// SPDX-License-Identifier: GPL-3.0-or-later
// Range formatting and geometry (excel_objects.h): NumberFormat, the
// alignments, WrapText, Locked, Font and Interior, ColumnWidth (Excel's
// characters: 7 px each plus 5), RowHeight and Width/Height (points),
// Hidden for whole rows or columns, AutoFit. Styles go through the
// workbook's style table, one new style per distinct old one.

#include "excel_objects.h"

#include "number_format.h"
#include "outline.h"
#include "style_edit.h"

#include <cmath>

namespace QindaOffice::CalcVba {
namespace {

constexpr qreal kPtPerPx = 72.0 / 96.0;

qint64 horizontalOf(int alignment)
{
    switch (alignment) {
    case 1: return -4108; // xlCenter
    case 2: return -4152; // xlRight
    case 3: return 5;     // xlFill
    default: return 1;    // xlGeneral
    }
}

} // namespace

Calc::CellStyle RangeObject::styleOf() const
{
    refresh();
    const Calc::CellStyle *style = m_st->wb->style(sheet().styleIdAt(m_range.topLeft));
    return style ? *style : Calc::CellStyle();
}

void RangeObject::patchStyle(const std::function<void(Calc::CellStyle &)> &patch)
{
    refresh();
    Calc::Sheet &s = sheet();
    const Calc::CellRange whole{{0, 0}, {kMaxRow, kMaxCol}};
    const bool all = m_areas.contains(whole);
    qint64 rowDefaults = s.rowStyleIds().size(), columnDefaults = s.columnStyleIds().size();
    if (!all) for (const auto &area : m_areas) {
        if (area.topLeft.col == 0 && area.bottomRight.col == kMaxCol) rowDefaults += area.bottomRight.row-area.topLeft.row+1;
        if (area.topLeft.row == 0 && area.bottomRight.row == kMaxRow) columnDefaults += area.bottomRight.col-area.topLeft.col+1;
    }
    rowDefaults = qMin<qint64>(rowDefaults, kMaxRow+1);
    columnDefaults = qMin<qint64>(columnDefaults, kMaxCol+1);
    qint64 expanded = 0;
    if (!all) for (const auto &area : m_areas) {
        const qint64 nr = area.bottomRight.row-area.topLeft.row+1, nc = area.bottomRight.col-area.topLeft.col+1;
        if (area.topLeft.col == 0 && area.bottomRight.col == kMaxCol) expanded += nr * columnDefaults;
        else if (area.topLeft.row == 0 && area.bottomRight.row == kMaxRow) expanded += nc * rowDefaults;
        else expanded += nr * nc;
    }
    if (expanded > 4'000'000) raise(7, QStringLiteral("This formatting edit would create too many explicit cell formats"));
    m_st->beforeFormatChange(sheetPtr(), m_range, s.protection().formatCells);
    for (const auto &area : all ? QList<Calc::CellRange>{whole} : m_areas)
        Calc::editUniformStyles(*m_st->wb, sheetIndex(), area, patch);

}

std::optional<Value> RangeObject::styleProperty(const QString &name) const
{
    refresh();
    const Calc::CellStyle style = styleOf();
    if (name == QLatin1String("NUMBERFORMAT")) return Value::string(style.numberFormat);
    if (name == QLatin1String("HORIZONTALALIGNMENT")) return Value::longValue(horizontalOf(style.alignment));
    if (name == QLatin1String("VERTICALALIGNMENT")) return Value::longValue(style.vAlign == 0 ? -4160 : style.vAlign == 2 ? -4107 : -4108);
    if (name == QLatin1String("WRAPTEXT")) return Value::boolean(style.wrap);
    if (name == QLatin1String("LOCKED")) return Value::boolean(style.locked);
    return std::nullopt;
}

bool RangeObject::setStyleProperty(const QString &name, const Value &value)
{
    refresh();
    if (name == QLatin1String("NUMBERFORMAT")) {
        const QString code = value.toString();
        patchStyle([&code](Calc::CellStyle &s) { s.numberFormat = code; });
        return true;
    }
    if (name == QLatin1String("HORIZONTALALIGNMENT")) {
        int alignment = 0;
        switch (value.toLong()) {
        case 1: case -4131: alignment = 0; break; // xlGeneral, xlLeft
        case -4108: alignment = 1; break;         // xlCenter
        case -4152: alignment = 2; break;         // xlRight
        case 5: alignment = 3; break;             // xlFill
        default: raise(1004, QStringLiteral("That horizontal alignment is not available in QindaCalc macros"));
        }
        patchStyle([alignment](Calc::CellStyle &s) { s.alignment = alignment; });
        return true;
    }
    if (name == QLatin1String("VERTICALALIGNMENT")) {
        const qint64 v = value.toLong();
        const int vAlign = v == -4160 ? 0 : v == -4107 ? 2 : v == -4108 ? 1 : -1;
        if (vAlign < 0) raise(1004, QStringLiteral("That vertical alignment is not available in QindaCalc macros"));
        patchStyle([vAlign](Calc::CellStyle &s) { s.vAlign = vAlign; });
        return true;
    }
    if (name == QLatin1String("WRAPTEXT")) {
        const bool wrap = value.toBool();
        patchStyle([wrap](Calc::CellStyle &s) { s.wrap = wrap; });
        return true;
    }
    if (name == QLatin1String("LOCKED")) {
        const bool locked = value.toBool();
        if (m_st->macroProtected(sheetPtr())) raise(1004, QStringLiteral("Unprotect the sheet to change which cells are locked"));
        patchStyle([locked](Calc::CellStyle &s) { s.locked = locked; });
        return true;
    }
    return false;
}

std::optional<Value> RangeObject::geometry(const QString &name) const
{
    refresh();
    const Calc::Sheet &s = sheet();
    if (name == QLatin1String("COLUMNWIDTH")) {
        const qreal px = s.columnWidth(m_range.topLeft.col);
        return Value::number(std::round(qMax<qreal>(0, (px - 5) / 7.0) * 100) / 100);
    }
    if (name == QLatin1String("ROWHEIGHT")) return Value::number(std::round(s.rowHeight(m_range.topLeft.row) * kPtPerPx * 100) / 100);
    if (name == QLatin1String("WIDTH") || name == QLatin1String("HEIGHT")) {
        qreal px = 0;
        if (name == QLatin1String("WIDTH")) {
            for (qint32 c = m_range.topLeft.col; c <= qMin(m_range.bottomRight.col, m_range.topLeft.col + 20000); ++c) px += s.columnWidth(c);
        } else {
            for (qint32 r = m_range.topLeft.row; r <= qMin(m_range.bottomRight.row, m_range.topLeft.row + 200000); ++r) px += s.rowHeight(r);
        }
        return Value::number(px * kPtPerPx);
    }
    if (name == QLatin1String("HIDDEN")) {
        const bool rows = m_range.topLeft.col == 0 && m_range.bottomRight.col == kMaxCol;
        const bool cols = m_range.topLeft.row == 0 && m_range.bottomRight.row == kMaxRow;
        if (!rows && !cols) raise(1004, QStringLiteral("Hidden applies to whole rows or columns"));
        return Value::boolean(rows ? s.isRowHidden(m_range.topLeft.row) : s.isColumnHidden(m_range.topLeft.col));
    }
    return std::nullopt;
}

bool RangeObject::setGeometry(const QString &name, const Value &value)
{
    refresh();
    Calc::Sheet &s = sheet();
    if (name == QLatin1String("COLUMNWIDTH")) {
        const double chars = value.toDouble();
        if (chars < 0 || chars > 255) raise(1004, QStringLiteral("A column width is from 0 to 255 characters"));
        m_st->beforeFormatChange(sheetPtr(), m_range, s.protection().formatColumns);
        for (const auto &area : m_areas) for (qint32 c = area.topLeft.col; c <= area.bottomRight.col; ++c) s.setColumnWidth(c, chars == 0 ? 0 : chars * 7 + 5);
        return true;
    }
    if (name == QLatin1String("ROWHEIGHT")) {
        const double points = value.toDouble();
        if (points < 0 || points > 409) raise(1004, QStringLiteral("A row height is from 0 to 409 points"));
        m_st->beforeFormatChange(sheetPtr(), m_range, s.protection().formatRows);
        for (const auto &area : m_areas) if (area.bottomRight.row - area.topLeft.row > 200000) raise(7);
        for (const auto &area : m_areas) for (qint32 r = area.topLeft.row; r <= area.bottomRight.row; ++r) s.setRowHeight(r, points / kPtPerPx);
        return true;
    }
    if (name == QLatin1String("HIDDEN")) {
        for (const auto &area : m_areas) {
            const bool rows = area.topLeft.col == 0 && area.bottomRight.col == kMaxCol;
            const bool cols = area.topLeft.row == 0 && area.bottomRight.row == kMaxRow;
            if (!rows && !cols) raise(1004, QStringLiteral("Hidden applies to whole rows or columns"));
            m_st->beforeFormatChange(sheetPtr(), area, rows ? s.protection().formatRows : s.protection().formatColumns);
        }
        Calc::SheetOutline outline = s.outline();
        for (const auto &area : m_areas) {
            const bool rows = area.topLeft.col == 0 && area.bottomRight.col == kMaxCol;
            if (rows) Calc::setLinesHidden(outline, Calc::OutlineAxis::Rows, area.topLeft.row, area.bottomRight.row, value.toBool());
            else Calc::setLinesHidden(outline, Calc::OutlineAxis::Columns, area.topLeft.col, area.bottomRight.col, value.toBool());
        }
        s.setOutline(outline);
        return true;
    }
    return false;
}

void RangeObject::autoFit()
{
    refresh();
    Calc::Sheet &s = sheet();
    const qint32 index = sheetIndex();
    const bool columns = m_view == View::Columns || (m_range.topLeft.row == 0 && m_range.bottomRight.row == kMaxRow);
    for (const auto &area : m_areas) {
        const bool areaColumns = m_view == View::Columns || (area.topLeft.row == 0 && area.bottomRight.row == kMaxRow);
        if (areaColumns != columns) raise(1004, QStringLiteral("AutoFit requires rows or columns of one kind"));
        m_st->beforeFormatChange(sheetPtr(), area, columns ? s.protection().formatColumns : s.protection().formatRows);
    }
    const auto width = [this](const QString &text, const Calc::CellStyle &style) {
        if (m_st->ui.textWidth) return m_st->ui.textWidth(text, style);
        const qreal size = style.fontSize > 0 ? style.fontSize : 11;
        return text.size() * 7.0 * size / 11.0;
    };
    QHash<qint32, qreal> widest;
    QHash<qint32, qreal> tallest;
    for (const auto &area : m_areas) for (const auto &[addr, value] : m_st->wb->nonBlankCellsIn(index, area)) {
        const Calc::CellStyle *style = m_st->wb->style(s.styleIdAt(addr));
        const Calc::CellStyle st = style ? *style : Calc::CellStyle();
        const QString text = Calc::formatWithCode(value, st.numberFormat).text;
        widest[addr.col] = qMax(widest.value(addr.col), width(text, st));
        const qreal size = st.fontSize > 0 ? st.fontSize : 11;
        tallest[addr.row] = qMax(tallest.value(addr.row), (text.count(QLatin1Char('\n')) + 1) * size * 1.33 / kPtPerPx * kPtPerPx + 6);
    }
    if (columns) {
        for (auto it = widest.constBegin(); it != widest.constEnd(); ++it) s.setColumnWidth(it.key(), it.value() + 10);
    } else {
        for (auto it = tallest.constBegin(); it != tallest.constEnd(); ++it) s.setRowHeight(it.key(), it.value());
    }
}

// ---- Font and Interior ----

FormatObject::FormatObject(std::shared_ptr<RangeObject> range, bool font)
    : m_range(std::move(range))
    , m_font(font)
{
}

bool FormatObject::hasMember(const QString &name) const
{
    static const QSet<QString> font = {QStringLiteral("BOLD"), QStringLiteral("ITALIC"), QStringLiteral("UNDERLINE"),
                                       QStringLiteral("STRIKETHROUGH"), QStringLiteral("COLOR"), QStringLiteral("COLORINDEX"),
                                       QStringLiteral("SIZE"), QStringLiteral("NAME")};
    static const QSet<QString> interior = {QStringLiteral("COLOR"), QStringLiteral("COLORINDEX"), QStringLiteral("PATTERN")};
    return (m_font ? font : interior).contains(name);
}

Value FormatObject::invoke(Vba::Interpreter &vm, const QString &name, const Args &args)
{
    const Calc::CellStyle s = m_range->styleOf();
    if (m_font) {
        if (name == QLatin1String("BOLD")) return Value::boolean(s.bold);
        if (name == QLatin1String("ITALIC")) return Value::boolean(s.italic);
        if (name == QLatin1String("UNDERLINE")) return Value::longValue(s.underline ? 2 : -4142);
        if (name == QLatin1String("STRIKETHROUGH")) return Value::boolean(s.strikeout);
        if (name == QLatin1String("COLOR")) return Value::number(double(s.fg ? colorLong(*s.fg) : 0));
        if (name == QLatin1String("COLORINDEX")) return Value::longValue(s.fg ? paletteIndex(*s.fg) : -4105);
        if (name == QLatin1String("SIZE")) return Value::number(s.fontSize > 0 ? s.fontSize : 11);
        if (name == QLatin1String("NAME")) return Value::string(s.fontFamily.isEmpty() ? QStringLiteral("Calibri") : s.fontFamily);
    } else {
        if (name == QLatin1String("COLOR")) return Value::number(double(s.bg ? colorLong(*s.bg) : 16777215));
        if (name == QLatin1String("COLORINDEX")) return Value::longValue(s.bg ? paletteIndex(*s.bg) : -4142);
        if (name == QLatin1String("PATTERN")) return Value::longValue(s.bg ? 1 : -4142);
    }
    return Object::invoke(vm, name, args);
}

void FormatObject::assign(Vba::Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet)
{
    if (isSet) Object::assign(vm, name, args, value, isSet);
    const Value v = vm.scalar(value);
    std::function<void(Calc::CellStyle &)> patch;
    if (m_font && name == QLatin1String("BOLD")) patch = [b = v.toBool()](Calc::CellStyle &s) { s.bold = b; };
    else if (m_font && name == QLatin1String("ITALIC")) patch = [b = v.toBool()](Calc::CellStyle &s) { s.italic = b; };
    else if (m_font && name == QLatin1String("UNDERLINE")) {
        const qint64 kind = v.type() == Vba::VType::Boolean ? (v.toBool() ? 2 : -4142) : v.toLong();
        patch = [on = kind != -4142 && kind != 0](Calc::CellStyle &s) { s.underline = on; };
    } else if (m_font && name == QLatin1String("STRIKETHROUGH")) patch = [b = v.toBool()](Calc::CellStyle &s) { s.strikeout = b; };
    else if (m_font && name == QLatin1String("SIZE")) {
        const double size = v.toDouble();
        if (size < 1 || size > 409) raise(1004, QStringLiteral("A font size is from 1 to 409 points"));
        patch = [size](Calc::CellStyle &s) { s.fontSize = size; };
    } else if (m_font && name == QLatin1String("NAME")) patch = [family = v.toString()](Calc::CellStyle &s) { s.fontFamily = family; s.fontTraits.scheme.clear(); };
    else if (name == QLatin1String("COLOR")) {
        const Calc::Rgb rgb = rgbOf(v.toLong());
        if (m_font) patch = [rgb](Calc::CellStyle &s) { s.fg = rgb; };
        else patch = [rgb](Calc::CellStyle &s) { s.bg = rgb; };
    } else if (name == QLatin1String("COLORINDEX")) {
        const qint64 index = v.toLong();
        const bool none = index == -4142 || index == -4105 || index == 0;
        const std::optional<Calc::Rgb> rgb = none ? std::nullopt : std::optional<Calc::Rgb>(paletteColor(int(index)));
        if (m_font) patch = [rgb](Calc::CellStyle &s) { s.fg = rgb; };
        else patch = [rgb](Calc::CellStyle &s) { s.bg = rgb; };
    } else if (!m_font && name == QLatin1String("PATTERN")) {
        if (v.toLong() != -4142 && v.toLong() != 1) raise(1004, QStringLiteral("Only solid fills or none are available in QindaCalc macros"));
        if (v.toLong() == -4142) patch = [](Calc::CellStyle &s) { s.bg.reset(); };
        else patch = [](Calc::CellStyle &s) { if (!s.bg) s.bg = Calc::Rgb{255, 255, 255}; };
    } else {
        Object::assign(vm, name, args, value, isSet);
        return;
    }
    m_range->patchStyle(patch);
}

} // namespace QindaOffice::CalcVba
