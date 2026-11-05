// SPDX-License-Identifier: GPL-3.0-or-later
// CalcHost's cell-format commands and the format strip's combos: one
// ActionEntry per command (bold, italic, underline, alignment, colours,
// the #,##0.00 shortcut) and the font family / size / number format the
// strip's Tk.ComboBoxes read and write through the host. Every check mark
// and combo re-reads the cursor cell's style, so they can never drift
// from the document.

#include "calc_host.h"

#include "calc_format_cells.h"
#include "number_format_catalog.h"
#include "spreadsheet_item.h"
#include "standard_actions.h"

#include "sheet.h"

#include <QFontDatabase>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
namespace ActionId = Quick::ActionId;

namespace {

struct NumberFormatEntry {
    const char *label;
    const char *code; // "" opens Format Cells ▸ Number
};

// Excel's list for the Number group's combo (M107, D-124): General, Number, Currency, Accounting, Short Date,
// Long Date, Time, Percentage, Fraction, Scientific, Text, More Number Formats…. The codes are the ones Excel
// applies (built-in ids 7, 44 and 14; the system long date and time).
const NumberFormatEntry kNumberFormats[] = {
    {QT_TR_NOOP("General"), "General"},
    {QT_TR_NOOP("Number"), "0.00"},
    {QT_TR_NOOP("Currency"), "\"$\"#,##0.00_);\\(\"$\"#,##0.00\\)"},
    {QT_TR_NOOP("Accounting"), "_(\"$\"* #,##0.00_);_(\"$\"* \\(#,##0.00\\);_(\"$\"* \"-\"??_);_(@_)"},
    {QT_TR_NOOP("Short Date"), "m/d/yyyy"},
    {QT_TR_NOOP("Long Date"), "[$-F800]dddd\\,\\ mmmm\\ dd\\,\\ yyyy"},
    {QT_TR_NOOP("Time"), "[$-F400]h:mm:ss\\ AM/PM"},
    {QT_TR_NOOP("Percentage"), "0.00%"},
    {QT_TR_NOOP("Fraction"), "# ?/?"},
    {QT_TR_NOOP("Scientific"), "0.00E+00"},
    {QT_TR_NOOP("Text"), "@"},
    {QT_TR_NOOP("More Number Formats…"), ""},
};

const int kFontSizes[] = {6,  7,  8,  9,  10, 11, 12, 14, 16, 18, 20, 22, 24, 26,
                          28, 32, 36, 40, 44, 48, 54, 60, 66, 72, 80, 88, 96};

} // namespace

void CalcHost::createFormatActions()
{
    Quick::ActionModel *model = actions();
    const auto make = [model](const char *id, const QString &text, const char *icon) {
        return model->add(QString::fromLatin1(id), text, {}, QString::fromLatin1(icon));
    };
    const auto checkable = [this](ActionEntry *entry, auto patchFor, const QString &undoText) {
        entry->setCheckable(true);
        connect(entry, &ActionEntry::toggled, this, [this, patchFor, undoText](bool on) {
            if (!m_syncing) {
                applyPatch(patchFor(on), undoText);
            }
        });
    };
    checkable(make(ActionId::kFormatBold, tr("&Bold"), "bold"),
              [](bool on) { StylePatch p; p.bold = on; return p; }, tr("Bold"));
    checkable(make(ActionId::kFormatItalic, tr("&Italic"), "italic"),
              [](bool on) { StylePatch p; p.italic = on; return p; }, tr("Italic"));
    checkable(make(ActionId::kFormatUnderline, tr("&Underline"), "underline"),
              [](bool on) { StylePatch p; p.underline = on; return p; }, tr("Underline"));
    checkable(make(ActionId::kFormatStrikeOut, tr("&Strikethrough"), "strikethrough"),
              [](bool on) { StylePatch p; p.strikeout = on; return p; }, tr("Strikethrough"));
    const struct {
        const char *id;
        const char *text;
        const char *icon;
        int alignment;
    } aligns[] = {{ActionId::kFormatAlignLeft, QT_TR_NOOP("Align &Left"), "align-left", kAlignLeft},
                  {ActionId::kFormatAlignCenter, QT_TR_NOOP("Align &Center"), "align-center", 1},
                  {ActionId::kFormatAlignRight, QT_TR_NOOP("Align &Right"), "align-right", 2}};
    for (const auto &align : aligns) {
        ActionEntry *entry = make(align.id, tr(align.text), align.icon);
        entry->setCheckable(true);
        entry->setRadioGroup(QStringLiteral("calcAlign"));
        connect(entry, &ActionEntry::triggered, this, [this, alignment = align.alignment] {
            if (!m_syncing) {
                StylePatch patch;
                patch.alignment = alignment;
                applyPatch(patch, tr("Alignment"));
            }
        });
    }
    // The colour commands open the strip's swatch popovers; from the menu
    // or the panel they ask the window for a picker (colourPicker seams).
    make(ActionId::kFormatTextColor, tr("Text &Colour…"), "baseline");
    make(ActionId::kCalcFillColor, tr("&Fill Colour…"), "paint-bucket");
    connect(model->add(QStringLiteral("calcThousandsFormatAction"), tr("Number format: #,##0.00")),
            &ActionEntry::triggered, this, [this] {
                StylePatch patch;
                patch.numberFormat = QStringLiteral("#,##0.00");
                const CellAddr at = cursor();
                m_document->restyleRange({at, at}, patch, tr("Number format"));
                refreshGrid();
            });
}

QStringList CalcHost::fontFamilies() const
{
    return QFontDatabase::families();
}

QStringList CalcHost::fontSizes() const
{
    QStringList sizes;
    for (const int size : kFontSizes) {
        sizes.append(QString::number(size));
    }
    return sizes;
}

QVariantList CalcHost::numberFormats() const
{
    QVariantList list;
    for (const NumberFormatEntry &entry : kNumberFormats) {
        list.append(QVariantMap{{QStringLiteral("label"), tr(entry.label)},
                                {QStringLiteral("code"), QString::fromLatin1(entry.code)}});
    }
    return list;
}

QString CalcHost::cellFontFamily() const
{
    if (m_shapes && m_shapes->selected()) return (m_shapes->textEditing() ? m_shapes->textStyle() : m_shapes->state()).value(QStringLiteral("fontFamily")).toString();
    const CellStyle *style = m_document->workbook()->style(sheet().styleIdAt(cursor()));
    if (style != nullptr && !style->fontFamily.isEmpty()) {
        return style->fontFamily;
    }
    return m_grid != nullptr ? m_grid->cellFont().family() : QString();
}

QString CalcHost::cellFontSize() const
{
    if (m_shapes && m_shapes->selected()) return QString::number((m_shapes->textEditing() ? m_shapes->textStyle() : m_shapes->state()).value(QStringLiteral("fontSize")).toDouble());
    // AGENT-GUARD: show the size the cell is actually rendered at, never
    // an empty combo. A cell with no explicit style still has a size — the
    // grid's own font.
    const CellStyle *style = m_document->workbook()->style(sheet().styleIdAt(cursor()));
    const qreal effective = style != nullptr && style->fontSize > 0
        ? style->fontSize
        : (m_grid != nullptr && m_grid->cellFont().pointSizeF() > 0 ? m_grid->cellFont().pointSizeF() : 10.0);
    return QString::number(int(effective));
}

int CalcHost::cellNumberFormatIndex() const
{
    const CellStyle *style = m_document->workbook()->style(sheet().styleIdAt(cursor()));
    const QString code = style != nullptr ? style->numberFormat : QStringLiteral("General");
    // The entry whose code the cell has, else the entry of the category it belongs to.
    int index = 0;
    for (const NumberFormatEntry &entry : kNumberFormats) {
        if (entry.code[0] != '\0' && code == QLatin1String(entry.code)) {
            return index;
        }
        ++index;
    }
    switch (choiceFor(code).category) {
    case NumberCategory::General: return 0;
    case NumberCategory::Number: return 1;
    case NumberCategory::Currency: return 2;
    case NumberCategory::Accounting: return 3;
    case NumberCategory::Percentage: return 7;
    case NumberCategory::Fraction: return 8;
    case NumberCategory::Scientific: return 9;
    case NumberCategory::Text: return 10;
    default: return -1; // Date, Time, Special, Custom: named by CalcFormatCells::numberFormatLabel
    }
}

void CalcHost::applyPatch(const StylePatch &patch, const QString &undoText)
{
    if (m_shapes && m_shapes->applyCellPatch(patch)) return;
    // Every area of the selection (M106), whole rows / columns formatting their defaults (M107).
    m_document->restyleAreas(m_editing->areas(), patch, undoText, m_formatCells->lineKind());
    refreshGrid();
    syncFormatFromCursor();
    emit cursorChanged();
}

void CalcHost::applyFontFamily(const QString &family)
{
    if (family.isEmpty()) {
        return;
    }
    StylePatch patch;
    patch.fontFamily = family;
    applyPatch(patch, tr("Font family"));
}

void CalcHost::applyFontSize(const QString &text)
{
    bool ok = false;
    const qreal size = text.trimmed().toDouble(&ok);
    if (!ok || size <= 0 || size > (m_shapes && m_shapes->selected() ? 4000 : 400)) {
        return;
    }
    StylePatch patch;
    patch.fontSize = size;
    applyPatch(patch, tr("Font size"));
}

void CalcHost::applyNumberFormat(int index)
{
    if (index < 0 || index >= int(std::size(kNumberFormats))) {
        return;
    }
    if (kNumberFormats[index].code[0] == '\0') {
        emit m_formatCells->openRequested(QStringLiteral("number")); // More Number Formats…
        return;
    }
    StylePatch patch;
    patch.numberFormat = QString::fromLatin1(kNumberFormats[index].code);
    applyPatch(patch, tr("Number format"));
}

void CalcHost::applyTextColor(const QColor &color)
{
    if (!color.isValid()) {
        return;
    }
    StylePatch patch;
    patch.fg = std::optional<Rgb>(Rgb{quint8(color.red()), quint8(color.green()), quint8(color.blue())});
    applyPatch(patch, tr("Text colour"));
}

void CalcHost::applyFillColor(const QColor &color)
{
    if (!color.isValid()) {
        return;
    }
    StylePatch patch;
    patch.bg = std::optional<Rgb>(Rgb{quint8(color.red()), quint8(color.green()), quint8(color.blue())});
    applyPatch(patch, tr("Fill colour"));
}

void CalcHost::syncFormatFromCursor()
{
    m_syncing = true;
    const CellStyle *style = m_document->workbook()->style(sheet().styleIdAt(cursor()));
    Quick::ActionModel *model = actions();
    model->setChecked(QString::fromLatin1(ActionId::kFormatBold), style != nullptr && style->bold);
    model->setChecked(QString::fromLatin1(ActionId::kFormatItalic), style != nullptr && style->italic);
    model->setChecked(QString::fromLatin1(ActionId::kFormatUnderline), style != nullptr && style->underline.kind() == Underline::Single);
    model->setChecked(QString::fromLatin1(ActionId::kFormatStrikeOut), style != nullptr && style->strikeout);
    // Align Left is an explicit Left; General (a cell never aligned) shows none.
    const int alignment = style != nullptr ? style->alignment : kAlignGeneral;
    model->setChecked(QString::fromLatin1(ActionId::kFormatAlignLeft), alignment == kAlignLeft);
    model->setChecked(QString::fromLatin1(ActionId::kFormatAlignCenter), alignment == kAlignCenter);
    model->setChecked(QString::fromLatin1(ActionId::kFormatAlignRight), alignment == kAlignRight);
    m_syncing = false;
    syncLookFromCursor(); // M99: the rest of the alignment, orientation, borders
}

} // namespace QindaOffice::Apps::QindaCalc
