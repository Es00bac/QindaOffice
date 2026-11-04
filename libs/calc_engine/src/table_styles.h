// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Table styles (M107, D-124): the formats a table gets from the style its
// tableStyleInfo names. A style is a set of ELEMENTS (whole table, header
// row, total row, first / last column, row and column stripes, the corner
// cells), each a dxf-like format: font bold, italic and colour, a fill, and
// borders per side with the lines inside it (vertical and horizontal). The
// 60 built-in styles (Light 1–21, Medium 1–28, Dark 1–11) are written from
// the preset families (table_style_catalog.cpp) and follow the workbook's
// theme; custom styles live in the workbook (`tableStyles` of styles.xml)
// and are read, edited and written like any other model state.
//
// resolveTableCell answers what ONE cell of a table looks like under a style
// as Excel layers the elements: the whole table at the bottom, then the
// column and row stripes, the first and last column, the header and total
// rows and last the header and total corner cells; a property a later
// element states wins. Painting puts the result under the cell's own format
// and the conditional formats.
//
// Qt Core only.

#include "cell_style.h"
#include "sheet_rules.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <QVector>

#include <optional>
#include <utility>

namespace QindaOffice::Calc {

// ST_TableStyleType, in the schema's order. The last fifteen are the
// PivotTable ones, kept so a custom style that has them reads back.
enum class TableElement : quint8 {
    WholeTable,
    HeaderRow,
    TotalRow,
    FirstColumn,
    LastColumn,
    FirstRowStripe,
    SecondRowStripe,
    FirstColumnStripe,
    SecondColumnStripe,
    FirstHeaderCell,
    LastHeaderCell,
    FirstTotalCell,
    LastTotalCell,
    FirstSubtotalColumn,
    SecondSubtotalColumn,
    ThirdSubtotalColumn,
    FirstSubtotalRow,
    SecondSubtotalRow,
    ThirdSubtotalRow,
    BlankRow,
    FirstColumnSubheading,
    SecondColumnSubheading,
    ThirdColumnSubheading,
    FirstRowSubheading,
    SecondRowSubheading,
    ThirdRowSubheading,
    PageFieldLabels,
    PageFieldValues,
};
inline constexpr int kTableElementCount = 28;
inline constexpr int kTableElementsOfTables = 13; // the ones a table uses (WholeTable … LastTotalCell)

// The file's spelling ("wholeTable", "firstRowStripe", …).
[[nodiscard]] QLatin1StringView tableElementName(TableElement element);
[[nodiscard]] std::optional<TableElement> tableElementFromName(QStringView name);
// What the New Table Style dialog calls it ("Whole Table", "First Row Stripe", …).
[[nodiscard]] QString tableElementLabel(TableElement element);

// One element's format — a <dxf> as a table style uses it.
struct ElementFormat {
    std::optional<bool> bold;
    std::optional<bool> italic;
    std::optional<bool> strikeout;
    std::optional<Underline> underline;
    std::optional<StyleColor> fontColor;
    std::optional<StyleColor> fill; // the colour behind the cells (the dxf's pattern fill colour)
    std::optional<BorderEdge> left;
    std::optional<BorderEdge> right;
    std::optional<BorderEdge> top;
    std::optional<BorderEdge> bottom;
    std::optional<BorderEdge> vertical;   // the lines between the cells of the element
    std::optional<BorderEdge> horizontal;
    int stripeSize = 1; // stripe elements: how many rows (columns) make a stripe, 1 … 9
    // calc_io's: the dxf the element was read from (kept while it is
    // unchanged) and the parts of it the model does not hold (a number
    // format, an alignment), as written.
    int dxfId = -1;
    QString extra;

    [[nodiscard]] bool isEmpty() const;
    // The properties `top` states laid over this format's (a stated one wins).
    void overlay(const ElementFormat &top);
    bool operator==(const ElementFormat &) const = default;
};

struct TableStyleDef {
    QString name;
    bool forTable = true;
    bool forPivot = false;
    QList<std::pair<TableElement, ElementFormat>> elements;

    [[nodiscard]] const ElementFormat *element(TableElement which) const;
    // Sets (or, for an empty format, removes) an element.
    void setElement(TableElement which, const ElementFormat &format);
    bool operator==(const TableStyleDef &) const = default;
};

// The workbook's table styles: its own (`tableStyles` of styles.xml) and
// the defaults new tables and PivotTables take (<tableStyles
// defaultTableStyle defaultPivotStyle>).
struct TableStyleBook {
    QList<TableStyleDef> custom;
    QString defaultTable = QStringLiteral("TableStyleMedium2");
    QString defaultPivot = QStringLiteral("PivotStyleLight16");
    bool operator==(const TableStyleBook &) const = default;
};

// ---- the 60 built-in styles (table_style_catalog.cpp) ----------------------

// Their names in Excel's gallery order: TableStyleLight1 … 21, TableStyleMedium1
// … 28, TableStyleDark1 … 11.
[[nodiscard]] const QStringList &builtinTableStyleNames();
// "Table Style Medium 2".
[[nodiscard]] QString tableStyleDisplayName(const QString &name);
// "Light", "Medium", "Dark" — the gallery's section of a built-in style.
[[nodiscard]] QString tableStyleFamily(const QString &name);
// A built-in's definition, its theme colours resolved against `palette`
// (themePalette order); nullopt when `name` is not a built-in.
[[nodiscard]] std::optional<TableStyleDef> builtinTableStyle(const QString &name, const QVector<Rgb> &palette);

// ---- resolution ------------------------------------------------------------

// What one cell of `table` looks like under `style`: the elements layered as
// described above; the borders are the cell's own four sides (a side an
// element's outer edge or inner line names). `row` and `col` are sheet
// coordinates inside table.range.
[[nodiscard]] ElementFormat resolveTableCell(const TableStyleDef &style, const TableSpec &table, qint32 row, qint32 col);

} // namespace QindaOffice::Calc
