// SPDX-License-Identifier: GPL-3.0-or-later
#include "format_brush.h"
#include "format_paint_p.h"
#include "range_math.h"
#include "theme_colors.h"
#include <QCoreApplication>

namespace QindaOffice::CalcTransfer
{
using namespace CalcEng;
namespace
{
constexpr qint64 kMaxExplicit = 4'000'000;
const CellRange wholeSheet{{0, 0}, {Sheet::kMaxRows - 1, Sheet::kMaxCols - 1}};
QString message(const char *text) { return QCoreApplication::translate("FormatPainter", text); }
bool bounded(const CellRange &area)
{
    return area.isValid() && area.bottomRight.row < Sheet::kMaxRows && area.bottomRight.col < Sheet::kMaxCols;
}
} // namespace

bool PreparedFormatPaint::changesRowSizes() const { return m_data->wholeRows || !m_data->heights.isEmpty(); }
bool PreparedFormatPaint::changesColumnSizes() const { return m_data->wholeColumns || !m_data->widths.isEmpty(); }

std::optional<PreparedFormatPaint> prepareFormatPaint(const Workbook &book, qint32 index, const FormatBrush &brush,
                                                      const QList<CellRange> &selection, LineKind kind, QString *error)
{
    if (error)
        error->clear();
    const auto refuse = [error](const QString &why) -> std::optional<PreparedFormatPaint>
    {
        if (error)
            *error = why;
        return {};
    };
    if (index < 0 || index >= book.sheetCount() || !bounded(brush.source) || selection.isEmpty())
        return refuse(message("There is no formatting source or destination."));
    const auto &sheet = book.sheetAt(index);
    if (sheet.isChartSheet())
        return refuse(message("A chart sheet has no cells to format."));
    auto data = std::make_shared<PreparedFormatPaint::Data>();
    data->sheet = index;
    data->identity = sheet.identity();
    data->parents = brush.parents;
    const qint32 h = brush.source.bottomRight.row - brush.source.topLeft.row + 1;
    const qint32 w = brush.source.bottomRight.col - brush.source.topLeft.col + 1;
    const bool lineSizes = kind != LineKind::Cells && kind == brush.kind;
    for (auto area : selection)
    {
        if (!bounded(area))
            return refuse(message("The painted selection is outside the worksheet."));
        if (kind == LineKind::Rows)
        {
            area.topLeft.col = 0;
            area.bottomRight.col = Sheet::kMaxCols - 1;
        }
        if (kind == LineKind::Columns)
        {
            area.topLeft.row = 0;
            area.bottomRight.row = Sheet::kMaxRows - 1;
        }
        area.bottomRight.row = qMax(area.bottomRight.row, area.topLeft.row + h - 1);
        area.bottomRight.col = qMax(area.bottomRight.col, area.topLeft.col + w - 1);
        if (!bounded(area))
            return refuse(message("The copied formatting would run past the end of the worksheet."));
        for (const auto &prior : data->areas)
            if (rangesOverlap(prior, area))
                return refuse(message("Choose non-overlapping destinations for Format Painter."));
        data->areas.append(area);
    }
    const auto ownByLine = [&]
    {
        QHash<qint32, QList<CellAddr>> result;
        for (auto it = brush.cells.cbegin(); it != brush.cells.cend(); ++it)
        {
            const CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            result[kind == LineKind::Rows ? at.row : at.col].append(at);
        }
        return result;
    }();
    for (const auto &area : data->areas)
    {
        if (brush.source.cellCount() == 1)
        {
            const auto style = brush.styleAt(brush.source.topLeft);
            if (area == wholeSheet)
            {
                data->wholeStyles = true;
                for (qint32 col = 0; col < Sheet::kMaxCols; ++col)
                    data->columns.insert(col, style);
                continue;
            }
            if (area.topLeft.col == 0 && area.bottomRight.col == Sheet::kMaxCols - 1)
            {
                for (qint32 row = area.topLeft.row; row <= area.bottomRight.row; ++row)
                    data->rows.insert(row, style);
                continue;
            }
            if (area.topLeft.row == 0 && area.bottomRight.row == Sheet::kMaxRows - 1)
            {
                const qint64 crossings =
                    qint64(area.bottomRight.col - area.topLeft.col + 1) * sheet.rowStyleIds().size();
                if (data->cells.size() + crossings > kMaxExplicit)
                    return refuse(message("The painted formatting would create too many explicit cell formats."));
                for (qint32 col = area.topLeft.col; col <= area.bottomRight.col; ++col)
                {
                    data->columns.insert(col, style);
                    for (auto it = sheet.rowStyleIds().cbegin(); it != sheet.rowStyleIds().cend(); ++it)
                        data->cells.insert(CellAddr{it.key(), col}.key(), style);
                }
                continue;
            }
        }
        if (area == wholeSheet && brush.source == wholeSheet)
        {
            data->wholeStyles = true;
            data->cells = brush.cells;
            data->rows = brush.rows;
            data->columns = brush.columns;
            if (lineSizes && kind == LineKind::Rows)
            {
                data->wholeRows = true;
                for (auto it = brush.heights.cbegin(); it != brush.heights.cend(); ++it)
                    data->heights.insert(it.key(), it.value());
            }
            if (lineSizes && kind == LineKind::Columns)
            {
                data->wholeColumns = true;
                data->defaultWidth = brush.defaultWidth;
                for (auto it = brush.widths.cbegin(); it != brush.widths.cend(); ++it)
                    data->widths.insert(it.key(), it.value());
            }
            continue;
        }
        const bool rows = kind == LineKind::Rows && w == Sheet::kMaxCols;
        const bool columns = kind == LineKind::Columns && h == Sheet::kMaxRows;
        if (rows || columns)
        {
            const qint32 first = rows ? area.topLeft.row : area.topLeft.col;
            const qint32 last = rows ? area.bottomRight.row : area.bottomRight.col;
            QHash<qint32, QSet<qint32>> crossingCache;
            qint64 count = data->cells.size();
            for (qint32 line = first; line <= last; ++line)
            {
                const qint32 original =
                    (rows ? brush.source.topLeft.row : brush.source.topLeft.col) + (line - first) % (rows ? h : w);
                if (!crossingCache.contains(original))
                {
                    QSet<qint32> crossings;
                    if (rows && !brush.rows.contains(original))
                        for (auto it = brush.columns.cbegin(); it != brush.columns.cend(); ++it)
                            crossings.insert(it.key());
                    if (columns)
                    {
                        for (auto it = brush.rows.cbegin(); it != brush.rows.cend(); ++it)
                            crossings.insert(it.key());
                        // Target row defaults mask the new column default. Materialize
                        // those crossings too so the copied complete format wins.
                        for (auto it = sheet.rowStyleIds().cbegin(); it != sheet.rowStyleIds().cend(); ++it)
                            crossings.insert(it.key());
                    }
                    for (const auto &at : ownByLine.value(original))
                        crossings.insert(rows ? at.col : at.row);
                    crossingCache.insert(original, crossings);
                }
                count += crossingCache.value(original).size();
                if (count > kMaxExplicit)
                    return refuse(message("The painted formatting would create too many explicit cell formats."));
            }
            for (qint32 line = first; line <= last; ++line)
            {
                const qint32 original =
                    (rows ? brush.source.topLeft.row : brush.source.topLeft.col) + (line - first) % (rows ? h : w);
                if (rows)
                    data->rows.insert(line, brush.rows.value(original, brush.plain));
                else
                    data->columns.insert(line, brush.columns.value(original, brush.plain));
                const auto &crossings = crossingCache[original];
                for (const auto cross : crossings)
                {
                    const CellAddr from = rows ? CellAddr{original, cross} : CellAddr{cross, original};
                    const CellAddr to = rows ? CellAddr{line, cross} : CellAddr{cross, line};
                    data->cells.insert(to.key(), brush.styleAt(from));
                }
                if (lineSizes && rows)
                    data->heights.insert(line, brush.heights.contains(original)
                                                   ? std::optional<qreal>(brush.heights.value(original))
                                                   : std::nullopt);
                if (lineSizes && columns)
                    data->widths.insert(line, brush.widths.contains(original)
                                                  ? std::optional<qreal>(brush.widths.value(original))
                                              : brush.defaultWidth == sheet.standardColumnWidth()
                                                  ? std::nullopt
                                                  : std::optional<qreal>(brush.defaultWidth));
            }
        }
        else
        {
            if (data->cells.size() + area.cellCount() > kMaxExplicit)
                return refuse(message("The painted formatting would create too many explicit cell formats."));
            for (qint32 row = area.topLeft.row; row <= area.bottomRight.row; ++row)
                for (qint32 col = area.topLeft.col; col <= area.bottomRight.col; ++col)
                    data->cells.insert(CellAddr{row, col}.key(),
                                       brush.styleAt({brush.source.topLeft.row + (row - area.topLeft.row) % h,
                                                      brush.source.topLeft.col + (col - area.topLeft.col) % w}));
        }
    }
    const auto metadataError = preparePaintMetadata(sheet, brush, *data);
    if (!metadataError.isEmpty())
        return refuse(metadataError);
    if (sheet.protection().isProtected() && paintChangesProtection(book, index, *data))
        return refuse(message("Format Painter cannot change Locked or Hidden settings on a protected sheet."));
    return PreparedFormatPaint(data);
}

void applyFormatPaint(Workbook &book, const PreparedFormatPaint &prepared)
{
    const auto &data = *prepared.m_data;
    auto &sheet = book.sheetAt(data.sheet);
    Q_ASSERT(sheet.identity() == data.identity);
    QHash<qint32, qint32> parents;
    const auto palette = themePalette(book.source.themeXml);
    const auto styleId = [&](CellStyle style)
    {
        if (style.parentStyle > 0)
        {
            const qint32 original = style.parentStyle;
            if (!parents.contains(original))
            {
                const auto saved = data.parents.constFind(original);
                qint32 mapped = 0;
                if (saved != data.parents.cend())
                {
                    ensureNormalStyle(book);
                    mapped = saved->name.isEmpty() ? qint32(book.formats.namedStyles.indexOf(*saved))
                                                   : namedStyleIndex(book, saved->name);
                    if (mapped < 0)
                    {
                        // Keep built-in/anonymous XF metadata. addNamedStyle()
                        // deliberately resets those fields for a new user style.
                        auto copied = *saved;
                        resolveThemeColors(&copied.format, palette);
                        mapped = book.formats.namedStyles.size();
                        book.formats.namedStyles.append(copied);
                    }
                }
                parents.insert(original, mapped);
            }
            style.parentStyle = parents.value(original);
        }
        resolveThemeColors(&style, palette);
        return book.addStyle(style);
    };
    auto cells = sheet.styleIds();
    for (auto it = cells.begin(); it != cells.end();)
    {
        const CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
        bool remove = false;
        for (const auto &area : data.areas)
            remove |= area.contains(at);
        if (remove)
            it = cells.erase(it);
        else
            ++it;
    }
    for (auto it = data.cells.cbegin(); it != data.cells.cend(); ++it)
        cells.insert(it.key(), styleId(it.value()));
    if (data.wholeStyles)
    {
        sheet.setRowStyleIds({});
        sheet.setColumnStyleIds({});
    }
    for (auto it = data.rows.cbegin(); it != data.rows.cend(); ++it)
        sheet.setRowStyleId(it.key(), styleId(it.value()));
    for (auto it = data.columns.cbegin(); it != data.columns.cend(); ++it)
        sheet.setColumnStyleId(it.key(), styleId(it.value()));
    auto heights = data.wholeRows ? QHash<qint32, qreal>{} : sheet.rowHeights();
    auto widths = data.wholeColumns ? QHash<qint32, qreal>{} : sheet.columnWidths();
    for (auto it = data.heights.cbegin(); it != data.heights.cend(); ++it)
    {
        if (it.value())
            heights.insert(it.key(), *it.value());
        else
            heights.remove(it.key());
    }
    for (auto it = data.widths.cbegin(); it != data.widths.cend(); ++it)
    {
        if (it.value())
            widths.insert(it.key(), *it.value());
        else
            widths.remove(it.key());
    }
    if (data.defaultWidth)
        sheet.setDefaultColumnWidth(*data.defaultWidth);
    sheet.replaceContents(sheet.cells(), cells, widths, heights, data.merges);
    sheet.setCondFormats(data.rules);
}
} // namespace QindaOffice::CalcTransfer
