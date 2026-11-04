// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_review.h"
#include "calc_host.h"
#include "xlsx_inventory.h"
#include "vba_interpreter.h"
#include <QCoreApplication>
#include <QLocale>

namespace QindaOffice::Apps::QindaCalc {
namespace {
using namespace QindaOffice::Calc;
QString tr(const char *text) { return QCoreApplication::translate("CalcReview", text); }
QString display(IO::InventoryCount count)
{
    const auto value = QLocale().toString(count.value);
    return count.complete ? value : count.value > 0 ? tr("At least %1").arg(value) : tr("Unknown");
}
IO::InventoryCount macros(const WorkbookVba &vba)
{
    if (vba.state == WorkbookVba::State::None) return {};
    if (!vba.runnable()) return {0, false};
    QList<Vba::Interpreter::Source> sources;
    for (const auto &module : vba.modules) {
        if (module.kind == VbaModuleSource::Kind::Form) continue; // the Macros dialog excludes forms
        const auto kind = module.kind == VbaModuleSource::Kind::Class ? Vba::ModuleAst::Kind::Class
            : module.kind == VbaModuleSource::Kind::Document ? Vba::ModuleAst::Kind::Document : Vba::ModuleAst::Kind::Standard;
        sources.append({module.name, kind, module.code});
    }
    // AGENT-GUARD: listing is static inspection only. Do not attach a VBA
    // application host or run any procedure, initializer, or event here.
    Vba::Interpreter parser(nullptr);
    QList<Vba::CompileError> errors;
    const bool complete = parser.load(sources, &errors);
    return {parser.macros().size(), complete};
}
}
QVariantMap CalcReview::statisticsState(int wanted) const
{
    const auto *doc = m_host->spreadsheetDocument();
    const auto &book = *doc->workbook();
    if (book.sheetCount() == 0) return {};
    const int selected = qBound(0, wanted < 0 ? doc->activeSheet() : wanted, book.sheetCount() - 1);
    const auto inventory = IO::workbookInventory(book);
    const auto &sheet = inventory.sheets.at(selected);
    QStringList warnings = inventory.warnings;
    QVariantList sheets, rows;
    for (int s = 0; s < book.sheetCount(); ++s) {
        QString label = book.sheetName(s);
        if (book.sheetAt(s).isChartSheet()) label += tr(" (chart sheet)");
        if (book.sheetAt(s).isHidden()) label += tr(" (hidden)");
        sheets.append(QVariantMap{{QStringLiteral("label"), label}, {QStringLiteral("index"), s}});
        for (const auto &warning : inventory.sheets.at(s).warnings) warnings.append(book.sheetName(s) + QStringLiteral(": ") + warning);
    }
    const auto add = [&](const char *key, const QString &label, IO::InventoryCount IO::SheetInventory::*member) {
        IO::InventoryCount sum;
        for (const auto &s : inventory.sheets) sum += s.*member;
        const auto local = sheet.*member;
        rows.append(QVariantMap{{QStringLiteral("key"), QString::fromLatin1(key)}, {QStringLiteral("label"), label},
            {QStringLiteral("sheet"), display(local)}, {QStringLiteral("workbook"), display(sum)},
            {QStringLiteral("sheetValue"), local.value}, {QStringLiteral("sheetComplete"), local.complete},
            {QStringLiteral("workbookValue"), sum.value}, {QStringLiteral("workbookComplete"), sum.complete}});
    };
    rows.append(QVariantMap{{QStringLiteral("key"), QStringLiteral("lastCell")}, {QStringLiteral("label"), tr("Last cell")},
        {QStringLiteral("sheet"), sheet.chartSheet ? QStringLiteral("—") : addrText(sheet.lastCell)}, {QStringLiteral("workbook"), QStringLiteral("—")}});
    add("cells", tr("Cells with data"), &IO::SheetInventory::cells);
    add("tables", tr("Tables"), &IO::SheetInventory::tables);
    add("pivots", tr("PivotTables"), &IO::SheetInventory::pivots);
    add("formulas", tr("Formulas"), &IO::SheetInventory::formulas);
    add("charts", tr("Charts"), &IO::SheetInventory::charts);
    add("images", tr("Images"), &IO::SheetInventory::images);
    add("formControls", tr("Form controls"), &IO::SheetInventory::formControls);
    add("objects", tr("Objects"), &IO::SheetInventory::objects);
    add("comments", tr("Comments"), &IO::SheetInventory::comments);
    add("notes", tr("Notes"), &IO::SheetInventory::notes);
    const auto workbookRow = [&](const char *key, const QString &label, IO::InventoryCount count) {
        rows.append(QVariantMap{{QStringLiteral("key"), QString::fromLatin1(key)}, {QStringLiteral("label"), label},
            {QStringLiteral("sheet"), QStringLiteral("—")}, {QStringLiteral("workbook"), display(count)},
            {QStringLiteral("workbookValue"), count.value}, {QStringLiteral("workbookComplete"), count.complete}});
    };
    workbookRow("sheets", tr("Sheets"), {book.sheetCount(), true});
    workbookRow("connections", tr("Data connections"), inventory.connections);
    const auto macroCount = macros(book.vba);
    workbookRow("macros", tr("Macros"), macroCount);
    if (!macroCount.complete) warnings.append(tr("The VBA project could not be fully parsed. The macro count is incomplete."));
    warnings.removeDuplicates();
    return {{QStringLiteral("sheet"), selected}, {QStringLiteral("sheets"), sheets}, {QStringLiteral("rows"), rows},
        {QStringLiteral("warnings"), warnings}, {QStringLiteral("chartSheet"), sheet.chartSheet}};
}
} // namespace QindaOffice::Apps::QindaCalc
