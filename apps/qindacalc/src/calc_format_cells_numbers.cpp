// SPDX-License-Identifier: GPL-3.0-or-later
// Format Cells: the Number tab's catalog, the colour palette, and the Home
// tab's Number and Font group commands (calc_format_cells.h, M107, D-124).

#include "calc_format_cells.h"

#include "calc_cell_styles.h"
#include "calc_format_internal.h"
#include "calc_host.h"
#include "calc_editing.h"
#include "calc_format_plan.h"
#include "number_format.h"
#include "number_format_catalog.h"
#include "style_edit.h"
#include "theme_colors.h"

#include "sheet.h"

#include <QFontDatabase>
#include <QRegularExpression>
#include <QSet>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace FormatCells;

namespace {

NumberChoice choiceFromMap(const QVariantMap &map)
{
    NumberChoice choice;
    choice.category = NumberCategory(qBound(0, map.value(QStringLiteral("category")).toInt(), 11));
    choice.decimals = qBound(0, map.value(QStringLiteral("decimals"), 2).toInt(), 30);
    choice.thousands = map.value(QStringLiteral("thousands")).toBool();
    choice.negative = qBound(0, map.value(QStringLiteral("negative")).toInt(), 3);
    choice.symbol = qBound(0, map.value(QStringLiteral("symbol")).toInt(), int(currencySymbols().size()) - 1);
    choice.type = qMax(0, map.value(QStringLiteral("type")).toInt());
    choice.locale = qBound(0, map.value(QStringLiteral("locale")).toInt(), int(dateLocales().size()) - 1);
    choice.custom = map.value(QStringLiteral("custom")).toString();
    return choice;
}

QVariantMap mapFromChoice(const NumberChoice &c)
{
    return QVariantMap{{QStringLiteral("category"), int(c.category)}, {QStringLiteral("decimals"), c.decimals},
                       {QStringLiteral("thousands"), c.thousands}, {QStringLiteral("negative"), c.negative},
                       {QStringLiteral("symbol"), c.symbol},       {QStringLiteral("type"), c.type},
                       {QStringLiteral("locale"), c.locale},       {QStringLiteral("custom"), c.custom}};
}

// The number a type list formats: the active cell's, else a sample that suits the category.
double sampleNumber(NumberCategory category, const Cell *cell)
{
    if (cell != nullptr && isNumber(cell->value)) {
        return std::get<double>(cell->value);
    }
    switch (category) {
    case NumberCategory::Date: return kSampleSerial;
    case NumberCategory::Time: return 1.562789;
    case NumberCategory::Special: return 5105551234.0;
    case NumberCategory::Fraction: return 0.4;
    default: return 1234.5;
    }
}

constexpr double kThemeTints[10][6] = {
    {0, -0.05, -0.15, -0.25, -0.35, -0.5}, // Light 1 (white)
    {0, 0.5, 0.35, 0.25, 0.15, 0.05},      // Dark 1 (black)
    {0, -0.1, -0.25, -0.5, -0.75, -0.9},   // Light 2
    {0, 0.9, 0.75, 0.6, -0.25, -0.5},      // Dark 2
    {0, 0.8, 0.6, 0.4, -0.25, -0.5}, {0, 0.8, 0.6, 0.4, -0.25, -0.5}, {0, 0.8, 0.6, 0.4, -0.25, -0.5},
    {0, 0.8, 0.6, 0.4, -0.25, -0.5}, {0, 0.8, 0.6, 0.4, -0.25, -0.5}, {0, 0.8, 0.6, 0.4, -0.25, -0.5},
};

} // namespace

void CalcFormatCells::beginStyleEdit()
{
    m_styleMode = true;
    m_styleFormat = m_cellStyles->draftFormat();
}

void CalcFormatCells::endStyleEdit()
{
    m_styleMode = false;
}

QVariantList CalcFormatCells::categories() const
{
    QVariantList list;
    for (const NumberCategory category : allCategories()) {
        list.append(QVariantMap{{QStringLiteral("id"), int(category)}, {QStringLiteral("label"), categoryName(category)}});
    }
    return list;
}

QVariantMap CalcFormatCells::numberChoice(const QString &code) const
{
    return mapFromChoice(choiceFor(code));
}

QString CalcFormatCells::numberCode(const QVariantMap &choice) const
{
    return codeFor(choiceFromMap(choice));
}

QString CalcFormatCells::numberProblem(const QString &code) const
{
    return NumberFormat(code).problem();
}

QVariantMap CalcFormatCells::numberSample(const QString &code) const
{
    const Cell *cell = m_host->sheet().cellAt(m_host->cursor());
    const NumberFormat format(code);
    Value value = cell != nullptr ? cell->value : Value();
    if (isBlank(value)) {
        value = Value(format.isDateTime() ? kSampleSerial : 1234.5);
    }
    const FormattedText text = format.format(value);
    return QVariantMap{{QStringLiteral("text"), text.text}, {QStringLiteral("red"), text.colour.has_value()}};
}

QVariantList CalcFormatCells::numberTypes(const QVariantMap &choice) const
{
    const NumberChoice c = choiceFromMap(choice);
    const Cell *cell = m_host->sheet().cellAt(m_host->cursor());
    QVariantList list;
    for (const NumberType &type : CalcEng::numberTypes(c.category, c, sampleNumber(c.category, cell))) {
        list.append(QVariantMap{{QStringLiteral("code"), type.code}, {QStringLiteral("sample"), type.sample}});
    }
    return list;
}

QVariantList CalcFormatCells::negativeStyles(const QVariantMap &choice) const
{
    QVariantList list;
    for (const NegativeStyle &style : CalcEng::negativeStyles(choiceFromMap(choice))) {
        list.append(QVariantMap{{QStringLiteral("sample"), style.sample}, {QStringLiteral("red"), style.red}});
    }
    return list;
}

QStringList CalcFormatCells::currencySymbols() const
{
    QStringList labels;
    for (const CurrencySymbol &symbol : CalcEng::currencySymbols()) {
        labels.append(symbol.label);
    }
    return labels;
}

QStringList CalcFormatCells::dateLocales() const
{
    QStringList labels;
    for (const DateLocale &locale : CalcEng::dateLocales()) {
        labels.append(locale.label);
    }
    return labels;
}

QStringList CalcFormatCells::customCodes() const
{
    const Workbook &book = *m_host->m_document->workbook();
    QStringList codes = builtinCustomCodes();
    QSet<QString> seen(codes.cbegin(), codes.cend());
    const auto note = [&](const QString &code) {
        if (!code.isEmpty() && !seen.contains(code) && code.compare(QLatin1String("General"), Qt::CaseInsensitive) != 0) {
            seen.insert(code);
            codes.append(code);
        }
    };
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        const Sheet &sheet = book.sheetAt(s);
        QSet<qint32> ids;
        for (auto it = sheet.styleIds().constBegin(); it != sheet.styleIds().constEnd(); ++it) {
            ids.insert(it.value());
        }
        for (auto it = sheet.rowStyleIds().constBegin(); it != sheet.rowStyleIds().constEnd(); ++it) {
            ids.insert(it.value());
        }
        for (auto it = sheet.columnStyleIds().constBegin(); it != sheet.columnStyleIds().constEnd(); ++it) {
            ids.insert(it.value());
        }
        for (const qint32 id : std::as_const(ids)) {
            if (const CellStyle *style = book.style(id)) {
                note(style->numberFormat);
            }
        }
    }
    for (const NamedStyle &style : book.formats.namedStyles) {
        note(style.format.numberFormat);
    }
    return codes;
}

bool CalcFormatCells::codeIsDeletable(const QString &code) const
{
    return !builtinCustomCodes().contains(code) && customCodes().contains(code);
}

void CalcFormatCells::deleteCustomCode(const QString &code)
{
    SpreadsheetDocument *doc = m_host->m_document;
    if (!codeIsDeletable(code)) {
        return;
    }
    Workbook &book = *doc->workbook();
    const auto before = doc->snapshotNow();
    QVector<CellStyle> table;
    for (qint32 id = 1; id < book.styleCount(); ++id) {
        CellStyle style = *book.style(id);
        if (style.numberFormat == code) {
            style.numberFormat = QStringLiteral("General"); // the cells that used it show General
        }
        table.append(style);
    }
    book.replaceStyles(table);
    for (NamedStyle &style : book.formats.namedStyles) {
        if (style.format.numberFormat == code) {
            style.format.numberFormat = QStringLiteral("General");
        }
    }
    doc->commitSnapshotStep(*before, tr("Delete number format"));
    m_host->refreshGrid();
    emit m_host->cursorChanged();
}

QVariantList CalcFormatCells::paletteColors() const
{
    const QVector<Rgb> palette = paletteOf(*m_host->m_document->workbook());
    static const char *const names[] = {QT_TR_NOOP("Background 1"), QT_TR_NOOP("Text 1"),   QT_TR_NOOP("Background 2"),
                                        QT_TR_NOOP("Text 2"),       QT_TR_NOOP("Accent 1"), QT_TR_NOOP("Accent 2"),
                                        QT_TR_NOOP("Accent 3"),     QT_TR_NOOP("Accent 4"), QT_TR_NOOP("Accent 5"),
                                        QT_TR_NOOP("Accent 6")};
    QVariantList list;
    for (int row = 0; row < 6; ++row) {
        for (int column = 0; column < 10; ++column) {
            const double tint = kThemeTints[column][row];
            const StyleColor c = StyleColor::theme(column, tint, themeColor(palette, column, tint, Rgb{0, 0, 0}));
            QString name = tr(names[column]);
            if (tint > 0) {
                name += tr(", Lighter %1%").arg(qRound(tint * 100));
            } else if (tint < 0) {
                name += tr(", Darker %1%").arg(qRound(-tint * 100));
            }
            QVariantMap entry = colorMap(c);
            entry.insert(QStringLiteral("name"), name);
            list.append(entry);
        }
    }
    static const struct {
        const char *name;
        quint32 rgb;
    } standard[] = {{QT_TR_NOOP("Dark Red"), 0xC00000}, {QT_TR_NOOP("Red"), 0xFF0000},         {QT_TR_NOOP("Orange"), 0xFFC000},
                    {QT_TR_NOOP("Yellow"), 0xFFFF00},   {QT_TR_NOOP("Light Green"), 0x92D050}, {QT_TR_NOOP("Green"), 0x00B050},
                    {QT_TR_NOOP("Light Blue"), 0x00B0F0}, {QT_TR_NOOP("Blue"), 0x0070C0},      {QT_TR_NOOP("Dark Blue"), 0x002060},
                    {QT_TR_NOOP("Purple"), 0x7030A0}};
    for (const auto &entry : standard) {
        const Rgb rgb{quint8((entry.rgb >> 16) & 0xff), quint8((entry.rgb >> 8) & 0xff), quint8(entry.rgb & 0xff)};
        QVariantMap map = colorMap(StyleColor(rgb));
        map.insert(QStringLiteral("name"), tr(entry.name));
        list.append(map);
    }
    return list;
}

QVariantMap CalcFormatCells::color(const QString &hex) const
{
    const QColor parsed(hex);
    if (!parsed.isValid()) {
        return {};
    }
    return colorMap(StyleColor(Rgb{quint8(parsed.red()), quint8(parsed.green()), quint8(parsed.blue())}));
}

QStringList CalcFormatCells::patternNames() const
{
    static const char *const names[] = {QT_TR_NOOP("Solid"),          QT_TR_NOOP("50% Gray"),         QT_TR_NOOP("75% Gray"),
                                        QT_TR_NOOP("25% Gray"),       QT_TR_NOOP("Horizontal Stripe"), QT_TR_NOOP("Vertical Stripe"),
                                        QT_TR_NOOP("Reverse Diagonal Stripe"), QT_TR_NOOP("Diagonal Stripe"), QT_TR_NOOP("Diagonal Crosshatch"),
                                        QT_TR_NOOP("Thick Diagonal Crosshatch"), QT_TR_NOOP("Thin Horizontal Stripe"),
                                        QT_TR_NOOP("Thin Vertical Stripe"), QT_TR_NOOP("Thin Reverse Diagonal Stripe"),
                                        QT_TR_NOOP("Thin Diagonal Stripe"), QT_TR_NOOP("Thin Horizontal Crosshatch"),
                                        QT_TR_NOOP("Thin Diagonal Crosshatch"), QT_TR_NOOP("12.5% Gray"), QT_TR_NOOP("6.25% Gray")};
    QStringList list;
    for (const char *name : names) {
        list.append(tr(name));
    }
    return list; // index = FillPattern − 1 (Solid first)
}

QStringList CalcFormatCells::lineStyleNames() const
{
    static const char *const names[] = {QT_TR_NOOP("None"),         QT_TR_NOOP("Thin"),           QT_TR_NOOP("Medium"),
                                        QT_TR_NOOP("Dashed"),       QT_TR_NOOP("Dotted"),         QT_TR_NOOP("Thick"),
                                        QT_TR_NOOP("Double"),       QT_TR_NOOP("Hair"),           QT_TR_NOOP("Medium Dashed"),
                                        QT_TR_NOOP("Dash Dot"),     QT_TR_NOOP("Medium Dash Dot"), QT_TR_NOOP("Dash Dot Dot"),
                                        QT_TR_NOOP("Medium Dash Dot Dot"), QT_TR_NOOP("Slanted Dash Dot")};
    QStringList list;
    for (const char *name : names) {
        list.append(tr(name));
    }
    return list;
}

QStringList CalcFormatCells::fontNames() const
{
    return QFontDatabase::families();
}

// ---- the Home tab's Number and Font groups --------------------------------

void CalcFormatCells::accountingFormat(int symbol)
{
    NumberChoice choice;
    choice.category = NumberCategory::Accounting;
    choice.decimals = 2;
    choice.symbol = qBound(0, symbol, int(CalcEng::currencySymbols().size()) - 1);
    StylePatch patch;
    patch.numberFormat = codeFor(choice);
    m_host->applyPatch(patch, tr("Accounting format"));
}

void CalcFormatCells::percentStyle()
{
    StylePatch patch;
    patch.numberFormat = QStringLiteral("0%");
    m_host->applyPatch(patch, tr("Percent style"));
}

void CalcFormatCells::commaStyle()
{
    StylePatch patch;
    patch.numberFormat = NumberFormat::builtinCode(43); // Excel's Comma style
    m_host->applyPatch(patch, tr("Comma style"));
}

void CalcFormatCells::changeDecimals(int step)
{
    // Each cell moves its own number of decimals one place: a General cell starts from the
    // places its number shows, a code Excel's categories write is rewritten, any other code has
    // the places of its first number pattern changed.
    CellFormatEdit edit;
    edit.usesCellValues = true;
    edit.style = [step](const Sheet &sheet, CellStyle *style, qint32 row, qint32 col) {
        const QString code = style->numberFormat;
        if (code.compare(QLatin1String("General"), Qt::CaseInsensitive) == 0 || code.isEmpty()) {
            int places = 0;
            const Cell *cell = row >= 0 && col >= 0 ? sheet.cellAt({row, col}) : nullptr;
            if (cell != nullptr && isNumber(cell->value)) {
                const QString shown = NumberFormat().formatNumber(std::get<double>(cell->value)).text;
                const qsizetype dot = shown.indexOf(QLatin1Char('.'));
                places = dot < 0 || shown.contains(QLatin1Char('e')) ? 0 : int(shown.size() - dot - 1);
            }
            places = qBound(0, places + step, 30);
            style->numberFormat = places == 0 ? QStringLiteral("0") : QStringLiteral("0.") + QString(places, QLatin1Char('0'));
            return;
        }
        NumberChoice choice = choiceFor(code);
        if (choice.category == NumberCategory::Number || choice.category == NumberCategory::Currency
            || choice.category == NumberCategory::Accounting || choice.category == NumberCategory::Percentage
            || choice.category == NumberCategory::Scientific) {
            choice.decimals = qBound(0, choice.decimals + step, 30);
            style->numberFormat = codeFor(choice);
            return;
        }
        static const QRegularExpression fractionDigits(QStringLiteral("\\.(0+)"));
        const QRegularExpressionMatch dot = fractionDigits.match(code);
        QString next = code;
        if (dot.hasMatch()) {
            const int places = qBound(0, int(dot.captured(1).size()) + step, 30);
            next.replace(dot.capturedStart(), dot.capturedLength(), places == 0 ? QString() : QLatin1Char('.') + QString(places, QLatin1Char('0')));
        } else if (step > 0) {
            // Add a place after the last 0 of the first number pattern.
            const qsizetype last = code.lastIndexOf(QLatin1Char('0'));
            if (last >= 0) {
                next.insert(last + 1, QStringLiteral(".0"));
            }
        }
        if (!NumberFormat(next).problem().isEmpty()) {
            return;
        }
        style->numberFormat = next;
    };
    m_host->m_document->editCellFormats(m_host->m_editing->areas(), lineKind(), edit,
                                    step > 0 ? tr("Increase decimal") : tr("Decrease decimal"));
    m_host->refreshGrid();
    m_host->syncFromCursor();
    emit m_host->cursorChanged();
}

void CalcFormatCells::changeFontSize(int step)
{
    // Excel steps through its size list; a cell with no size starts from the Normal font's 11.
    static const double sizes[] = {8, 9, 10, 10.5, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48, 72};
    CellFormatEdit edit;
    edit.style = [step](const Sheet &, CellStyle *style, qint32, qint32) {
        const double current = style->fontSize > 0 ? style->fontSize : 11.0;
        double next = current;
        if (step > 0) {
            next = current + 1;
            for (const double size : sizes) {
                if (size > current) {
                    next = size;
                    break;
                }
            }
            next = qMin(next, 409.0);
        } else {
            next = qMax(1.0, current - 1);
            for (int i = int(std::size(sizes)) - 1; i >= 0; --i) {
                if (sizes[i] < current) {
                    next = sizes[i];
                    break;
                }
            }
        }
        style->fontSize = next;
    };
    m_host->m_document->editCellFormats(m_host->m_editing->areas(), lineKind(), edit,
                                    step > 0 ? tr("Increase font size") : tr("Decrease font size"));
    m_host->refreshGrid();
    m_host->syncFromCursor();
    emit m_host->cursorChanged();
}

} // namespace QindaOffice::Apps::QindaCalc
