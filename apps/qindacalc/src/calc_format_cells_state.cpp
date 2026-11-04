// SPDX-License-Identifier: GPL-3.0-or-later
// Format Cells: what the selection looks like (calc_format_cells.h, M107,
// D-124) — each field's value, and the keys whose value differs across the
// selection (Excel's mixed state).

#include "calc_format_cells.h"

#include "calc_format_internal.h"
#include "calc_host.h"
#include "number_format.h"
#include "theme_colors.h"

#include "sheet.h"

#include <QFontDatabase>

#include <functional>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace FormatCells;

namespace {

// The most cells the dialog reads (a selection beyond it is read by its top rows).
constexpr qint64 kMaxCells = 60000;

struct EdgeAccumulator {
    bool any = false;
    bool mixed = false;
    BorderEdge value;
    void add(const BorderEdge &edge)
    {
        if (!any) {
            any = true;
            value = edge;
        } else if (!(edge == value) && !(edge.style == BorderStyle::None && value.style == BorderStyle::None)) {
            mixed = true;
        }
    }
};

struct Field {
    const char *key;
    std::function<QVariant(const CellStyle &)> get;
};

// The Fill tab's reading of a format: the background colour, the pattern and its colour. A solid
// (or no) fill is its colour; a pattern is drawn in `bg` over the paper `patternBg`.
bool isPatterned(const CellStyle &s)
{
    return !s.gradient && s.pattern != FillPattern::Solid && s.pattern != FillPattern::None;
}

QVariantMap gradientMap(const std::optional<GradientFill> &gradient, const QVector<Rgb> &)
{
    if (!gradient.has_value()) {
        return {};
    }
    QVariantList stops;
    for (const GradientStop &stop : gradient->stops) {
        stops.append(QVariantMap{{QStringLiteral("position"), stop.position}, {QStringLiteral("color"), colorMap(stop.color)}});
    }
    return QVariantMap{{QStringLiteral("path"), gradient->path}, {QStringLiteral("degree"), gradient->degree},
                       {QStringLiteral("left"), gradient->left}, {QStringLiteral("right"), gradient->right},
                       {QStringLiteral("top"), gradient->top},   {QStringLiteral("bottom"), gradient->bottom},
                       {QStringLiteral("stops"), stops}};
}

} // namespace

QVariantMap CalcFormatCells::state() const
{
    const Workbook &book = *m_host->m_document->workbook();
    const Sheet &sheet = m_host->sheet();
    const QVector<Rgb> palette = paletteOf(book);
    // A cell style's own format is one cell by itself (the New / Modify Cell Style dialog's Format…).
    CellRange range = m_styleMode ? CellRange{{0, 0}, {0, 0}} : m_host->selection();
    if (!range.isValid()) {
        range = {m_host->cursor(), m_host->cursor()};
    }
    const qint64 width = qint64(range.bottomRight.col) - range.topLeft.col + 1;
    if (width * (qint64(range.bottomRight.row) - range.topLeft.row + 1) > kMaxCells) {
        range.bottomRight.row = qint32(range.topLeft.row + qMax<qint64>(1, kMaxCells / width) - 1);
    }

    // The distinct formats of the selection, and the border lines by position.
    QHash<qint32, const CellStyle *> distinct;
    EdgeAccumulator left, right, top, bottom, insideV, insideH, diagUp, diagDown;
    const CellStyle plain;
    for (qint32 row = range.topLeft.row; row <= range.bottomRight.row; ++row) {
        for (qint32 col = range.topLeft.col; col <= range.bottomRight.col; ++col) {
            const qint32 id = m_styleMode ? 0 : sheet.styleIdAt({row, col});
            if (!distinct.contains(id)) {
                const CellStyle *found = m_styleMode ? &m_styleFormat : (id != 0 ? book.style(id) : nullptr);
                distinct.insert(id, found != nullptr ? found : &plain);
            }
            const CellBorders &b = distinct.value(id)->borders;
            if (col == range.topLeft.col) left.add(b.left);
            if (col == range.bottomRight.col) right.add(b.right);
            if (row == range.topLeft.row) top.add(b.top);
            if (row == range.bottomRight.row) bottom.add(b.bottom);
            if (col < range.bottomRight.col) insideV.add(b.right);
            if (col > range.topLeft.col) insideV.add(b.left);
            if (row < range.bottomRight.row) insideH.add(b.bottom);
            if (row > range.topLeft.row) insideH.add(b.top);
            diagUp.add(b.diagonalUp ? b.diagonal : BorderEdge());
            diagDown.add(b.diagonalDown ? b.diagonal : BorderEdge());
        }
    }

    const Field fields[] = {
        {"numberFormat", [](const CellStyle &s) { return QVariant(s.numberFormat); }},
        {"halign", [](const CellStyle &s) { return QVariant(s.alignment); }},
        {"valign", [](const CellStyle &s) { return QVariant(s.vAlign); }},
        {"indent", [](const CellStyle &s) { return QVariant(s.indent); }},
        {"rotation", [](const CellStyle &s) { return QVariant(s.rotation); }},
        {"wrap", [](const CellStyle &s) { return QVariant(s.wrap); }},
        {"shrink", [](const CellStyle &s) { return QVariant(s.shrinkToFit); }},
        {"direction", [](const CellStyle &s) { return QVariant(s.readingOrder); }},
        {"fontFamily", [](const CellStyle &s) { return QVariant(s.fontFamily); }},
        {"fontSize", [](const CellStyle &s) { return QVariant(double(s.fontSize)); }},
        {"bold", [](const CellStyle &s) { return QVariant(s.bold); }},
        {"italic", [](const CellStyle &s) { return QVariant(s.italic); }},
        {"underline", [](const CellStyle &s) { return QVariant(int(s.underline.kind())); }},
        {"strike", [](const CellStyle &s) { return QVariant(s.strikeout); }},
        {"script", [](const CellStyle &s) { return QVariant(int(s.script)); }},
        {"fontColor", [](const CellStyle &s) { return QVariant(colorMap(s.fg)); }},
        {"fill", [](const CellStyle &s) { return QVariant(colorMap(isPatterned(s) ? s.patternBg : s.bg)); }},
        {"pattern", [](const CellStyle &s) { return QVariant(int(s.pattern == FillPattern::None ? FillPattern::Solid : s.pattern)); }},
        {"patternColor", [](const CellStyle &s) { return QVariant(isPatterned(s) ? colorMap(s.bg) : QVariantMap()); }},
        {"gradient", [&palette](const CellStyle &s) { return QVariant(gradientMap(s.gradient, palette)); }},
        {"locked", [](const CellStyle &s) { return QVariant(s.locked); }},
        {"hidden", [](const CellStyle &s) { return QVariant(s.hiddenFormula); }},
    };
    QVariantMap out;
    QStringList mixed;
    for (const Field &field : fields) {
        QVariant first;
        bool seen = false;
        bool differs = false;
        for (const CellStyle *style : std::as_const(distinct)) {
            const QVariant value = field.get(*style);
            if (!seen) {
                first = value;
                seen = true;
            } else if (value != first) {
                differs = true;
            }
        }
        out.insert(QString::fromLatin1(field.key), first);
        if (differs) {
            mixed.append(QString::fromLatin1(field.key));
        }
    }

    // Borders by position, a line per edge (style -1: the lines differ across the selection).
    QVariantMap borders;
    const auto put = [&](const char *key, const EdgeAccumulator &acc) {
        QVariantMap edge = edgeMap(acc.value);
        borders.insert(QString::fromLatin1(key), edge);
        if (acc.mixed) {
            mixed.append(QStringLiteral("border.") + QString::fromLatin1(key));
        }
    };
    put("left", left);
    put("right", right);
    put("top", top);
    put("bottom", bottom);
    put("insideV", insideV);
    put("insideH", insideH);
    put("diagUp", diagUp);
    put("diagDown", diagDown);
    out.insert(QStringLiteral("borders"), borders);
    out.insert(QStringLiteral("insideVAvailable"), range.bottomRight.col > range.topLeft.col);
    out.insert(QStringLiteral("insideHAvailable"), range.bottomRight.row > range.topLeft.row);

    // Merge cells: one merge that is the selection, none, or a mixture.
    int touching = 0;
    bool exact = false;
    for (const CellRange &merge : sheet.merges()) {
        if (m_styleMode) {
            break;
        }
        if (merge.topLeft.row <= range.bottomRight.row && merge.bottomRight.row >= range.topLeft.row
            && merge.topLeft.col <= range.bottomRight.col && merge.bottomRight.col >= range.topLeft.col) {
            ++touching;
            exact = merge.topLeft == range.topLeft && merge.bottomRight == range.bottomRight;
        }
    }
    out.insert(QStringLiteral("merge"), touching == 1 && exact);
    out.insert(QStringLiteral("canMerge"), range.cellCount() > 1);
    if (touching > 0 && !(touching == 1 && exact)) {
        mixed.append(QStringLiteral("merge"));
    }
    out.insert(QStringLiteral("mixed"), mixed);
    out.insert(QStringLiteral("selection"), m_styleMode ? tr("Cell style") : m_host->selectionRangeText());
    if (m_styleMode) {
        out.insert(QStringLiteral("sample"), QVariantMap{{QStringLiteral("kind"), QStringLiteral("number")}, {QStringLiteral("number"), 1234.5}});
        out.insert(QStringLiteral("merge"), false);
        out.insert(QStringLiteral("canMerge"), false);
        out.insert(QStringLiteral("protected"), false);
        return out;
    }

    // The active cell's value, for the Number tab's Sample.
    const CellAddr at = m_host->cursor();
    const Cell *cell = sheet.cellAt(at);
    QVariantMap sample{{QStringLiteral("kind"), QStringLiteral("empty")}};
    if (cell != nullptr && !isBlank(cell->value)) {
        if (const auto *number = std::get_if<double>(&cell->value)) {
            sample = QVariantMap{{QStringLiteral("kind"), QStringLiteral("number")}, {QStringLiteral("number"), *number}};
        } else {
            sample = QVariantMap{{QStringLiteral("kind"), QStringLiteral("text")}, {QStringLiteral("text"), toText(cell->value)}};
        }
    }
    out.insert(QStringLiteral("sample"), sample);
    out.insert(QStringLiteral("protected"), sheet.protection().isProtected());
    return out;
}

} // namespace QindaOffice::Apps::QindaCalc
