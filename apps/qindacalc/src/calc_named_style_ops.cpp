// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_edit_plan.h"
#include "calc_format_plan.h"
#include "theme_colors.h"
#include <memory>

namespace QindaOffice::Apps::QindaCalc
{
using namespace CalcEng;
namespace
{
WorkbookEditPlan namedStylePlan(const QList<qint32> &sheets, const QList<CellRange> &areas, LineKind kind,
                                const NamedStyle &style, bool create)
{
    WorkbookEditPlan plan;
    if (areas.isEmpty())
        return plan;
    const auto index = std::make_shared<qint32>(-1);
    const auto applied = std::make_shared<NamedStyle>(style);
    // Do not even add an unused built-in to the format table until every
    // grouped destination passes. New-style creation and application share Undo.
    plan.writes.append(
        [index, applied, style, create](Workbook &book)
        {
            *index = create ? addNamedStyle(book, style) : ensureNamedStyle(book, style.name);
            // Creation normalizes Normal/custom definitions; apply the stored definition.
            *applied = book.formats.namedStyles.at(*index);
            return true;
        });
    CellFormatEdit edit;
    edit.touchesProtection = hasGroup(style.includes, StyleGroup::Protection);
    edit.style = [index, applied](const Sheet &, CellStyle *cell, qint32, qint32)
    { *cell = appliedNamedStyle(*cell, *applied, *index); };
    for (const auto sheet : sheets)
        appendFormatEdit(plan, sheet, areas, kind, edit);
    return plan;
}
} // namespace

QString SpreadsheetDocument::applyNamedStyleAreas(const QList<CellRange> &areas, LineKind kind, const QString &name)
{
    std::optional<NamedStyle> style;
    const auto stored = namedStyleIndex(m_workbook, name);
    if (stored >= 0)
        style = m_workbook.formats.namedStyles.at(stored);
    else
        for (const auto &builtin : builtinNamedStyles(themePalette(m_workbook.source.themeXml)))
        {
            if (builtin.style.name.compare(name, Qt::CaseInsensitive) == 0)
            {
                style = builtin.style;
                break;
            }
        }
    if (!style)
        return tr("There is no style called “%1”.").arg(name);
    QString error;
    commitEditPlan(namedStylePlan(editingSheets(), areas, kind, *style, false), tr("Cell style: %1").arg(name), &error);
    return error;
}

QString SpreadsheetDocument::createNamedStyleAreas(const QList<CellRange> &areas, LineKind kind,
                                                   const NamedStyle &style)
{
    if (const auto error = namedStyleNameProblem(m_workbook, style.name); !error.isEmpty())
        return error;
    QString error;
    commitEditPlan(namedStylePlan(editingSheets(), areas, kind, style, true), tr("New cell style"), &error);
    return error;
}
} // namespace QindaOffice::Apps::QindaCalc
