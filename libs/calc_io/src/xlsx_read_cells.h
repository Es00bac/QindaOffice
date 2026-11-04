// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Typed literal cells, read straight from the package (M61, D-069).
//
// AGENT-NOTE: QXlsx's cell model cannot be trusted for values. It keeps
// every <v> without a t attribute — which is how Excel writes EVERY number —
// as a QString, so 5 loaded as the text "5" (ISTEXT TRUE, skipped by SUM);
// error cells come back as text; of an inline string's runs only the last
// one survives; shared strings gain their phonetic guide's text; and an
// ISO-8601 t="d" cell reads as 0. Formulas, styles and geometry still come
// from QXlsx: only literal values are taken from here.

#include "cell_style.h"
#include "value.h"
#include "xlsx_styles_read.h"

#include <QByteArray>
#include <QHash>
#include <QSet>
#include <QStringList>

namespace QindaOffice::Calc::IO {

struct TypedCell {
    Value value;
    // A t="d" cell already carries an absolute date (converted to a 1900
    // serial here); the 1904 date-system shift must not apply to it.
    bool isoDate = false;
    // M99 (D-115): a text cell's runs and phonetic guides, when it has any.
    RichTextPtr rich = nullptr;
};

// A shared string: its text (every rich run joined, phonetic guides left
// out, _xHHHH_ escapes decoded) and, when the item has runs in their own
// fonts or phonetic guides, those (M99, D-115).
struct SharedString {
    QString text;
    RichTextPtr rich = nullptr;
};

// The shared string table. `fonts` is the styles part's font table, which a
// <phoneticPr fontId> indexes.
[[nodiscard]] QList<SharedString> readSharedStrings(const QByteArray &sstXml, const ColorContext &colors,
                                                    const QVector<RunFont> &fonts);

// The literal (non-formula) cells of one worksheet part, keyed by
// CellAddr::key(). Cells without a value — styled blanks — are absent.
[[nodiscard]] QHash<quint64, TypedCell> readTypedCells(const QByteArray &sheetXml,
                                                      const QList<SharedString> &sharedStrings,
                                                      const ColorContext &colors, const QVector<RunFont> &fonts);

// The same walk, also reporting what the read needs from the cells: every
// cell's format (the s attribute, M99), and array formulas (<f t="array"
// ref> with the cell's cm, which names a dynamic array when it points at
// metadata.xml's XLDAPR block, M66 D-075).
struct CellScan {
    QHash<quint64, TypedCell> literals;
    QHash<quint64, int> cellXfs; // cell key → its xf index (cells with s > 0 only)
    struct ArrayFormula {
        CellAddr anchor;
        CellRange ref;
        int cm = 0;
    };
    QList<ArrayFormula> arrays;
    // M69: the sheet's sizes as the part states them — the rows whose <row>
    // carries ht (points, by 0-based row), the <col> spans with a width
    // (characters, 1-based columns as in the file) and the width every
    // other column has (QXlsx's rule: sheetFormatPr's defaultColWidth, else
    // its baseColWidth, else 8; 8.43 with no sheetFormatPr).
    QHash<qint32, double> rowHeights;
    struct ColumnSpan {
        int first = 0;
        int last = 0;
        double width = 0;
    };
    QList<ColumnSpan> columnWidths;
    double defaultColumnWidth = 8.43;
    // M107 (D-124): the default formats of whole lines — the rows whose <row>
    // says s with customFormat (0-based row → xf), the <col> spans with a
    // style (1-based columns, as in the file) — and whether sheetFormatPr
    // stated defaultColWidth.
    QHash<qint32, int> rowStyles;
    struct ColumnStyle {
        int first = 0;
        int last = 0;
        int xf = 0;
    };
    QList<ColumnStyle> columnStyles;
    bool defaultColumnWidthGiven = false;
};
[[nodiscard]] CellScan scanSheetCells(const QByteArray &sheetXml, const QList<SharedString> &sharedStrings,
                                      const ColorContext &colors, const QVector<RunFont> &fonts);

// The width of a 1-based column by the scan's rules, in characters.
[[nodiscard]] double scannedColumnWidth(const CellScan &scan, int column);

} // namespace QindaOffice::Calc::IO
