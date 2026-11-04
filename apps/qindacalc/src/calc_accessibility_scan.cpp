// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_accessibility_scan.h"
#include "calc_table_look.h"
#include "calc_accessibility_eval.h"
#include "range_math.h"
#include "number_format.h"
#include "xlsx_style.h"
#include "pivot_style.h"
#include <QCoreApplication>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>
namespace QindaOffice::Apps::QindaCalc {
namespace {
using namespace QindaOffice::Calc;
QString tr(const char *text) { return QCoreApplication::translate("CalcAccessibility", text); }
bool suspicious(const QString &text)
{
    static const QRegularExpression file(QStringLiteral("\\.(png|jpe?g|gif|bmp|tiff?|svg|webp|emf|wmf)\\b"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression placeholder(QStringLiteral("^(Picture|Image|Chart|Group|Shape|Object|Connector|TextBox|Rectangle)[ _-]*[0-9]+$"), QRegularExpression::CaseInsensitiveOption);
    return file.match(text).hasMatch() || placeholder.match(text.trimmed()).hasMatch();
}
bool redOnly(const CellStyle *style, const Cell &cell)
{
    const auto *value = std::get_if<double>(&cell.value);
    if (!value || !std::isfinite(*value) || !style) return false;
    const NumberFormat format(style->numberFormat);
    if (!format.isValid() || format.isDateTime()) return false;
    const double sample = *value == 0 ? 1 : std::abs(*value);
    const auto negative = format.formatNumber(-sample), positive = format.formatNumber(sample);
    return !negative.text.trimmed().isEmpty() && negative.text.trimmed() == positive.text.trimmed()
        && negative.colour == std::optional<Rgb>(Rgb{255, 0, 0}) && positive.colour != negative.colour;
}
}
QString accessibilityRuleLabel(AccessibilityRule rule)
{
    switch (rule) {
    case AccessibilityRule::MissingAlt: return tr("Missing alt text");
    case AccessibilityRule::SuspiciousAlt: return tr("Review placeholder alt text");
    case AccessibilityRule::UnknownAlt: return tr("Verify recovered alt text");
    case AccessibilityRule::TableHeaders: return tr("Missing table headers");
    case AccessibilityRule::MergedCells: return tr("Merged cells complicate navigation");
    case AccessibilityRule::OverlappingTables: return tr("Overlapping tables");
    case AccessibilityRule::SheetName: return tr("Use a descriptive sheet name");
    case AccessibilityRule::BlankSheet: return tr("Review blank sheet");
    case AccessibilityRule::NegativeColor: return tr("Negative numbers use color alone");
    case AccessibilityRule::TextContrast: return tr("Low text contrast");
    }
    return {};
}
AccessibilityScan scanAccessibility(const Workbook &book, const QFont &baseFont, int maxFindings, qint64 firstFinding)
{
    AccessibilityScan out;
    out.firstFinding = qMax(qint64(0), firstFinding);
    const auto inventory = IO::workbookInventory(book);
    AccessibilityEval host(book);
    CondFormatCache conditionalCache;
    out.coverage = inventory.warnings;
    const auto palette = book.source.themeXml.isEmpty() ? IO::ThemePalette::officeDefault() : IO::themePaletteFromXml(book.source.themeXml);
    const auto color = [&](int i) { const auto c = palette.slot(i); return Rgb{quint8(qRed(c)), quint8(qGreen(c)), quint8(qBlue(c))}; };
    const QVector<Rgb> pivotTheme = palette.colors.size() < 10 ? pivotDefaultTheme()
        : QVector<Rgb>{color(1), color(0), color(3), color(2), color(4), color(5), color(6), color(7), color(8), color(9)};
    const auto add = [&](AccessibilityIssue issue) {
        const auto ordinal = out.errors + out.warnings;
        if (issue.error) ++out.errors; else ++out.warnings;
        if (ordinal >= out.firstFinding && out.issues.size() < qMax(0, maxFindings)) out.issues.append(std::move(issue));
        else out.truncated = true;
    };
    for (int s = 0; s < book.sheetCount(); ++s) {
        const auto &sheet = book.sheetAt(s);
        const auto &items = inventory.sheets.at(s);
        for (const auto &warning : items.warnings) out.coverage.append(book.sheetName(s) + QStringLiteral(": ") + warning);
        const auto id = [&](const QString &suffix) { return QString::number(s) + QLatin1Char(':') + suffix; };
        static const QRegularExpression defaultName(QStringLiteral("^(Sheet|Chart)[0-9]+$"), QRegularExpression::CaseInsensitiveOption);
        if (book.sheetName(s).trimmed().isEmpty() || defaultName.match(book.sheetName(s)).hasMatch())
            add({AccessibilityRule::SheetName, id(QStringLiteral("name")), false, s, {}, {}, -1,
                tr("A descriptive sheet name helps people find their way through the workbook.")});
        if (items.cells.value == 0 && items.objects.value == 0 && items.objects.complete && items.comments.value == 0 && items.notes.value == 0
            && items.comments.complete && items.notes.complete && items.tables.value == 0 && items.pivots.value == 0)
            add({AccessibilityRule::BlankSheet, id(QStringLiteral("blank")), false, s, {}, {}, -1,
                tr("This sheet has no data, drawings, tables or annotations. Consider deleting it if it is unnecessary.")});
        for (const auto &object : items.drawingObjects) {
            out.objects.append({s, object});
            // The group's description is the accessible summary of its
            // members. Do not demand duplicate descriptions for each member.
            if (!object.parentKey.isEmpty() || object.decorative) continue;
            const auto label = object.name.isEmpty() ? tr("Drawing object") : object.name;
            const auto range = object.cell.isValid() ? CellRange{object.cell, object.cell} : CellRange{};
            if (!object.metadataKnown)
                add({AccessibilityRule::UnknownAlt, id(QStringLiteral("unknown:") + object.key), false, s, range, object.key, -1,
                    tr("The recovered description for %1 could not be identified reliably. Review and supply its alt text.").arg(label)});
            else if (object.title.trimmed().isEmpty() && object.description.trimmed().isEmpty())
                add({AccessibilityRule::MissingAlt, id(QStringLiteral("alt:") + object.key), true, s, range, object.key, -1,
                    tr("Describe the meaning or purpose of %1, or mark it decorative if it conveys no information.").arg(label)});
            else if (suspicious(object.title) || suspicious(object.description))
                add({AccessibilityRule::SuspiciousAlt, id(QStringLiteral("placeholder:") + object.key), true, s, range, object.key, -1,
                    tr("The description of %1 contains a file name or default object label. Explain its purpose instead.").arg(label)});
        }
        if (sheet.isChartSheet()) continue;
        const auto &tables = sheet.tables();
        for (int t = 0; t < tables.size(); ++t) {
            const auto &table = tables.at(t);
            bool headers = table.headerRow;
            if (headers) for (qint32 col = table.range.topLeft.col; col <= table.range.bottomRight.col; ++col)
                if (toText(book.cellValue(s, table.range.topLeft.row, col)).trimmed().isEmpty()) { headers = false; break; }
            if (!headers) add({AccessibilityRule::TableHeaders, id(QStringLiteral("headers:%1").arg(t)), true, s, table.range, {}, t,
                tr("Table %1 needs a header row so a screen reader can identify each column.").arg(table.name)});
            for (int other = 0; other < t; ++other) if (rangesOverlap(table.range, tables.at(other).range))
                add({AccessibilityRule::OverlappingTables, id(QStringLiteral("overlap:%1:%2").arg(other).arg(t)), false, s, table.range, {}, t,
                    tr("Tables %1 and %2 overlap. Resize or move them into separate rectangles.").arg(tables.at(other).name, table.name)});
        }
        for (const auto &merge : sheet.merges()) if (merge.isValid())
            add({AccessibilityRule::MergedCells, id(QStringLiteral("merge:") + addrText(merge.topLeft)), false, s, merge, {}, -1,
                tr("Merged cells interrupt row and column navigation. Consider unmerging this block.")});
        const TableLook look(book, sheet);
        auto cells = sheet.cells().keys();
        std::sort(cells.begin(), cells.end(), [](auto a, auto b) { return CellAddr{qint32(a & 0xffffffffu), qint32(a >> 32)}.row < CellAddr{qint32(b & 0xffffffffu), qint32(b >> 32)}.row
            || (qint32(a & 0xffffffffu) == qint32(b & 0xffffffffu) && qint32(a >> 32) < qint32(b >> 32)); });
        for (const auto key : cells) {
            const CellAddr at{qint32(key & 0xffffffffu), qint32(key >> 32)};
            const auto *cell = sheet.cellAt(at);
            if (!cell || isBlank(cell->value)) continue;
            ++out.checkedCells;
            const auto *style = book.style(sheet.styleIdAt(at));
            if (redOnly(style, *cell)) add({AccessibilityRule::NegativeColor, id(QStringLiteral("negative:") + addrText(at)), true, s, {at, at}, {}, -1,
                tr("This number format displays negative and positive values identically, using red as the only distinction. Add a minus sign or parentheses.")});
            const auto conditional = sheet.condFormats().isEmpty() ? CondFormat{} : condFormatForHost(sheet.condFormats(), s, at, host, conditionalCache);
            const auto contrast = accessibilityCellContrast(book, s, at, baseFont, look, pivotTheme, conditional);
            if (contrast.shown && contrast.ratio < contrast.required)
                add({AccessibilityRule::TextContrast, id(QStringLiteral("contrast:") + addrText(at)), false, s, {at, at}, {}, -1,
                    tr("Text contrast is %1:1; this text needs at least %2:1. Check text and fill colors, including rich text and conditional formatting.")
                        .arg(contrast.ratio, 0, 'f', 2).arg(contrast.required, 0, 'f', 1), contrast.ratio, contrast.required});
        }
    }
    if (host.unsupportedFunction) out.coverage.append(tr("Some conditional-format functions cannot be evaluated during read-only inspection. Review those rules manually; no macros were run."));
    out.coverage.removeDuplicates();
    return out;
}
} // namespace QindaOffice::Apps::QindaCalc
