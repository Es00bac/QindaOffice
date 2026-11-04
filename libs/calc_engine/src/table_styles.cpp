// SPDX-License-Identifier: GPL-3.0-or-later
// Table style elements and their layering over a table's cells
// (table_styles.h, M107, D-124).

#include "table_styles.h"

#include <QCoreApplication>

#include <array>

namespace QindaOffice::Calc {

namespace {

constexpr std::array<QLatin1StringView, kTableElementCount> kNames{
    QLatin1StringView("wholeTable"),          QLatin1StringView("headerRow"),
    QLatin1StringView("totalRow"),            QLatin1StringView("firstColumn"),
    QLatin1StringView("lastColumn"),          QLatin1StringView("firstRowStripe"),
    QLatin1StringView("secondRowStripe"),     QLatin1StringView("firstColumnStripe"),
    QLatin1StringView("secondColumnStripe"),  QLatin1StringView("firstHeaderCell"),
    QLatin1StringView("lastHeaderCell"),      QLatin1StringView("firstTotalCell"),
    QLatin1StringView("lastTotalCell"),       QLatin1StringView("firstSubtotalColumn"),
    QLatin1StringView("secondSubtotalColumn"), QLatin1StringView("thirdSubtotalColumn"),
    QLatin1StringView("firstSubtotalRow"),    QLatin1StringView("secondSubtotalRow"),
    QLatin1StringView("thirdSubtotalRow"),    QLatin1StringView("blankRow"),
    QLatin1StringView("firstColumnSubheading"), QLatin1StringView("secondColumnSubheading"),
    QLatin1StringView("thirdColumnSubheading"), QLatin1StringView("firstRowSubheading"),
    QLatin1StringView("secondRowSubheading"), QLatin1StringView("thirdRowSubheading"),
    QLatin1StringView("pageFieldLabels"),     QLatin1StringView("pageFieldValues"),
};

struct Region {
    qint32 r0 = 0;
    qint32 c0 = 0;
    qint32 r1 = 0;
    qint32 c1 = 0;
    [[nodiscard]] bool contains(qint32 row, qint32 col) const { return row >= r0 && row <= r1 && col >= c0 && col <= c1; }
};

// The element's format as one cell of `region` sees it: the outer edges at
// the region's border, the inner lines between its cells.
ElementFormat forCell(const ElementFormat &f, const Region &region, qint32 row, qint32 col)
{
    ElementFormat cell = f;
    cell.left = col == region.c0 ? f.left : f.vertical;
    cell.right = col == region.c1 ? f.right : f.vertical;
    cell.top = row == region.r0 ? f.top : f.horizontal;
    cell.bottom = row == region.r1 ? f.bottom : f.horizontal;
    cell.vertical.reset();
    cell.horizontal.reset();
    return cell;
}

} // namespace

QLatin1StringView tableElementName(TableElement element)
{
    return kNames.at(size_t(element));
}

std::optional<TableElement> tableElementFromName(QStringView name)
{
    for (size_t i = 0; i < kNames.size(); ++i) {
        if (name == kNames.at(i)) {
            return TableElement(i);
        }
    }
    return std::nullopt;
}

QString tableElementLabel(TableElement element)
{
    const auto tr = [](const char *text) { return QCoreApplication::translate("TableStyles", text); };
    switch (element) {
    case TableElement::WholeTable: return tr("Whole Table");
    case TableElement::HeaderRow: return tr("Header Row");
    case TableElement::TotalRow: return tr("Total Row");
    case TableElement::FirstColumn: return tr("First Column");
    case TableElement::LastColumn: return tr("Last Column");
    case TableElement::FirstRowStripe: return tr("First Row Stripe");
    case TableElement::SecondRowStripe: return tr("Second Row Stripe");
    case TableElement::FirstColumnStripe: return tr("First Column Stripe");
    case TableElement::SecondColumnStripe: return tr("Second Column Stripe");
    case TableElement::FirstHeaderCell: return tr("First Header Cell");
    case TableElement::LastHeaderCell: return tr("Last Header Cell");
    case TableElement::FirstTotalCell: return tr("First Total Cell");
    case TableElement::LastTotalCell: return tr("Last Total Cell");
    default: return QString::fromLatin1(tableElementName(element));
    }
}

bool ElementFormat::isEmpty() const
{
    // A stripe size and a dxfId alone format nothing.
    return !bold && !italic && !strikeout && !underline && !fontColor && !fill && !left && !right && !top && !bottom && !vertical
        && !horizontal && extra.isEmpty();
}

void ElementFormat::overlay(const ElementFormat &top)
{
    const auto lay = [](auto *mine, const auto &theirs) {
        if (theirs.has_value()) {
            *mine = theirs;
        }
    };
    lay(&bold, top.bold);
    lay(&italic, top.italic);
    lay(&strikeout, top.strikeout);
    lay(&underline, top.underline);
    lay(&fontColor, top.fontColor);
    lay(&fill, top.fill);
    lay(&left, top.left);
    lay(&right, top.right);
    lay(&this->top, top.top);
    lay(&bottom, top.bottom);
    lay(&vertical, top.vertical);
    lay(&horizontal, top.horizontal);
}

const ElementFormat *TableStyleDef::element(TableElement which) const
{
    for (const auto &entry : elements) {
        if (entry.first == which) {
            return &entry.second;
        }
    }
    return nullptr;
}

void TableStyleDef::setElement(TableElement which, const ElementFormat &format)
{
    for (qsizetype i = 0; i < elements.size(); ++i) {
        if (elements.at(i).first == which) {
            if (format.isEmpty()) {
                elements.removeAt(i);
            } else {
                elements[i].second = format;
            }
            return;
        }
    }
    if (!format.isEmpty()) {
        elements.append({which, format});
    }
}

ElementFormat resolveTableCell(const TableStyleDef &style, const TableSpec &table, qint32 row, qint32 col)
{
    ElementFormat out;
    const CellRange &range = table.range;
    if (!range.contains({row, col})) {
        return out;
    }
    const qint32 firstRow = range.topLeft.row;
    const qint32 lastRow = range.bottomRight.row;
    const qint32 firstCol = range.topLeft.col;
    const qint32 lastCol = range.bottomRight.col;
    const qint32 dataFirst = firstRow + (table.headerRow ? 1 : 0);
    const qint32 dataLast = lastRow - (table.totalsRow ? 1 : 0);
    const bool inHeader = table.headerRow && row == firstRow;
    const bool inTotal = table.totalsRow && row == lastRow;
    const bool inData = !inHeader && !inTotal;

    const auto layer = [&](TableElement which, const Region &region) {
        const ElementFormat *format = style.element(which);
        if (format != nullptr && region.contains(row, col)) {
            out.overlay(forCell(*format, region, row, col));
        }
    };
    layer(TableElement::WholeTable, {firstRow, firstCol, lastRow, lastCol});
    // Stripes: the data rows (columns) in runs of `size`, first and second alternating.
    if (table.colStripes && inData) {
        const ElementFormat *a = style.element(TableElement::FirstColumnStripe);
        const ElementFormat *b = style.element(TableElement::SecondColumnStripe);
        const qint32 run = qMax(1, a != nullptr ? a->stripeSize : (b != nullptr ? b->stripeSize : 1));
        const qint32 stripe = (col - firstCol) / run;
        const qint32 c0 = firstCol + stripe * run;
        layer(stripe % 2 == 0 ? TableElement::FirstColumnStripe : TableElement::SecondColumnStripe,
              {dataFirst, c0, dataLast, qMin(lastCol, c0 + run - 1)});
    }
    if (table.rowStripes && inData) {
        const ElementFormat *a = style.element(TableElement::FirstRowStripe);
        const ElementFormat *b = style.element(TableElement::SecondRowStripe);
        const qint32 run = qMax(1, a != nullptr ? a->stripeSize : (b != nullptr ? b->stripeSize : 1));
        const qint32 stripe = (row - dataFirst) / run;
        const qint32 r0 = dataFirst + stripe * run;
        layer(stripe % 2 == 0 ? TableElement::FirstRowStripe : TableElement::SecondRowStripe,
              {r0, firstCol, qMin(dataLast, r0 + run - 1), lastCol});
    }
    if (table.firstColumn) {
        layer(TableElement::FirstColumn, {firstRow, firstCol, lastRow, firstCol});
    }
    if (table.lastColumn) {
        layer(TableElement::LastColumn, {firstRow, lastCol, lastRow, lastCol});
    }
    if (inHeader) {
        layer(TableElement::HeaderRow, {firstRow, firstCol, firstRow, lastCol});
        layer(TableElement::FirstHeaderCell, {firstRow, firstCol, firstRow, firstCol});
        layer(TableElement::LastHeaderCell, {firstRow, lastCol, firstRow, lastCol});
    }
    if (inTotal) {
        layer(TableElement::TotalRow, {lastRow, firstCol, lastRow, lastCol});
        layer(TableElement::FirstTotalCell, {lastRow, firstCol, lastRow, firstCol});
        layer(TableElement::LastTotalCell, {lastRow, lastCol, lastRow, lastCol});
    }
    return out;
}

} // namespace QindaOffice::Calc
