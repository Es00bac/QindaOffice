// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Format Cells (M107, D-124) and the rest of the cell-format tooling it owns: the cell styles
// (calc_cell_styles.h), the table styles (calc_table_styles.h), the Format Painter
// (calc_format_painter.h) and the Format menu's remaining commands (AutoFit Row Height, Default
// Width, Move or Copy Sheet — calc_host_m107.cpp). CalcHost holds only this one object
// (`formatCells`); the others are reached through it (`formatCells.cellStyles`, …).
//
// Format Cells: Excel's six-tab dialog — Number, Alignment,
// Font, Border, Fill, Protection — over the whole selection, and the
// commands of the Home tab's Number and Font groups that reach the same
// values (Accounting Number Format, Percent Style, Comma Style, Increase and
// Decrease Decimal, Increase and Decrease Font Size). Ctrl+1, Home ▸ Format ▸
// Format Cells, the Font / Alignment / Number group launchers and the cell
// context menu all ask for the dialog (openRequested).
//
// The dialog edits a draft in QML; this class says what the selection looks
// like (state(): each field's value, and the keys whose value differs across
// the selection — Excel's mixed state) and applies the fields the user
// touched (apply()) as ONE undo step: formats, borders (the shared edges
// beyond the selection too) and merging together. A selection of whole rows or
// columns formats their default formats (calc_engine's style_edit.h). The
// number tab is the engine's catalog (number_format_catalog.h): categories,
// the code each choice writes, the live Sample, validation of a typed code.
//
// Colours cross the QML boundary as {kind: "rgb" | "theme" | "indexed" |
// "auto", color: "#rrggbb", slot, tint, index}; a theme colour keeps its
// slot and tint and follows the workbook's theme.

#include "calc_cell_styles.h"
#include "calc_table_styles.h"
#include "cell_style.h"
#include "number_format_catalog.h"
#include "style_edit.h"

#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace QindaOffice::Quick {
class ActionModel;
class MenuTree;
}

namespace QindaOffice::Apps::QindaCalc {

namespace CalcEng = QindaOffice::Calc;

class CalcFormatPainter;
class CalcHost;
class SpreadsheetItem;

class CalcFormatCells final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcCellStyles *cellStyles READ cellStyles CONSTANT)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcTableStyles *tableStyles READ tableStyles CONSTANT)
    // The number-format combo's text for a format Excel's list does not name ("Date", "Custom", …).
    Q_PROPERTY(QString numberFormatLabel READ numberFormatLabel NOTIFY numberFormatLabelChanged)
public:
    explicit CalcFormatCells(CalcHost *host);

    [[nodiscard]] CalcCellStyles *cellStyles() const { return m_cellStyles; }
    [[nodiscard]] CalcTableStyles *tableStyles() const { return m_tableStyles; }
    [[nodiscard]] QString numberFormatLabel() const;

    // The host's one call each (calc_host_m107.cpp): every M107 action (this class's, the styles',
    // the painter's and the Format menu's), their menu entries, the enabled state after the cursor
    // moved, and the grid the Format Painter listens to.
    void createAll(Quick::ActionModel *model);
    void insertAllMenus(Quick::MenuTree *tree);
    void sync(Quick::ActionModel *model);
    void attachGrid(SpreadsheetItem *grid);
    // Whether the selection is cells, whole rows or whole columns (what a format command edits).
    [[nodiscard]] CalcEng::LineKind lineKind() const;

    // Move or Copy Sheet: {sheets: [names in tab order], active, name}; the answer moves or copies the
    // active sheet before the tab `beforeIndex` (the tab count: to the end), one undo step ("" or why not).
    Q_INVOKABLE QVariantMap moveCopyState() const;
    Q_INVOKABLE QString moveOrCopySheet(int beforeIndex, bool copy, const QString &name);
    // Default Width: the sheet's width for columns nobody sized, in characters ("" or why not).
    Q_INVOKABLE QString applyDefaultWidth(double characters);
    Q_INVOKABLE double defaultWidthCharacters() const;

    void createActions(Quick::ActionModel *model);
    void insertMenus(Quick::MenuTree *tree);

    // What the selection looks like: {values…, mixed: [keys], selection: "A1:B3", sample: {…}}.
    Q_INVOKABLE QVariantMap state() const;
    // Applies the touched fields to the selection, one undo step. "" or what is wrong
    // (a number format Excel would refuse, a protected sheet).
    Q_INVOKABLE QString apply(const QVariantMap &changes);

    // ---- the Number tab ----
    Q_INVOKABLE QVariantList categories() const;                    // [{id, label}]
    Q_INVOKABLE QVariantMap numberChoice(const QString &code) const; // the dialog's reading of a code
    Q_INVOKABLE QString numberCode(const QVariantMap &choice) const;
    Q_INVOKABLE QString numberProblem(const QString &code) const;
    // The selection's active cell shown through `code`: {text, red}. An empty cell shows the code's sample number.
    Q_INVOKABLE QVariantMap numberSample(const QString &code) const;
    Q_INVOKABLE QVariantList numberTypes(const QVariantMap &choice) const;     // [{code, sample}]
    Q_INVOKABLE QVariantList negativeStyles(const QVariantMap &choice) const;  // [{sample, red}]
    Q_INVOKABLE QStringList currencySymbols() const;
    Q_INVOKABLE QStringList dateLocales() const;
    // Every code the workbook's cells use, then Excel's built-ins (without repeats).
    Q_INVOKABLE QStringList customCodes() const;
    // True for a code a cell of this workbook uses that is not one of Excel's built-ins.
    Q_INVOKABLE bool codeIsDeletable(const QString &code) const;
    // Delete (Custom): the cells that use the code show General; one undo step.
    Q_INVOKABLE void deleteCustomCode(const QString &code);

    // ---- colours ----
    // Excel's palette for the workbook theme: Theme Colors (ten columns × six rows) then
    // Standard Colors: [{name, color, kind, slot, tint}].
    Q_INVOKABLE QVariantList paletteColors() const;
    Q_INVOKABLE QVariantMap color(const QString &hex) const;   // a literal colour as the dialog passes it
    // The Fill tab's pattern names, the border line styles and the underline kinds.
    Q_INVOKABLE QStringList patternNames() const;
    Q_INVOKABLE QStringList lineStyleNames() const;
    Q_INVOKABLE QStringList fontNames() const;

    // Format Cells over a cell style's own format instead of the selection (the Format… of New /
    // Modify Cell Style): state() and apply() then read and write that format, which the style
    // dialog takes back from CalcCellStyles::draftFormat(). endStyleEdit() leaves the mode.
    Q_INVOKABLE void beginStyleEdit();
    Q_INVOKABLE void endStyleEdit();

    // The Home tab's Number and Font groups.
    void accountingFormat(int symbol);
    void percentStyle();
    void commaStyle();
    void changeDecimals(int step);
    void changeFontSize(int step);

signals:
    void defaultWidthRequested();  // Format ▸ Default Width…
    void moveCopyRequested();      // Format ▸ Move or Copy Sheet…
    void numberFormatLabelChanged();
    // Excel's dialog, on `tab` ("number", "alignment", "font", "border", "fill", "protection").
    void openRequested(const QString &tab);

private:
    CalcHost *m_host;
    CalcCellStyles *m_cellStyles = nullptr;
    CalcTableStyles *m_tableStyles = nullptr;
    CalcFormatPainter *m_painter = nullptr;
    bool m_styleMode = false;
    CalcEng::CellStyle m_styleFormat;
};

} // namespace QindaOffice::Apps::QindaCalc
