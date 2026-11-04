// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_edit_ranges.h"
#include "calc_edit_ranges_refs.h"
#include "calc_host.h"
namespace QindaOffice::Apps::QindaCalc {
using namespace QindaOffice::Calc;
QString CalcEditRanges::save(const QVariantMap &draft)
{
    if (const auto why = definitionRefusal(); !why.isEmpty()) return why;
    if (m_permissionsOpen) return tr("Finish editing user permissions first.");
    if (m_mode != QLatin1String("new") && m_mode != QLatin1String("edit")) return tr("Choose New or Modify first.");
    const int s = sheetIndex(), i = selectedIndex();
    const bool adding = m_mode == QLatin1String("new");
    if (!adding && i < 0) return tr("The range changed. Refresh the list.");
    const QString title = draft.value(QStringLiteral("title")).toString().trimmed();
    if (const auto why = protectedRangeNameProblem(title); !why.isEmpty()) return why;
    auto *doc = m_host->spreadsheetDocument();
    const auto &definitions = doc->workbook()->sheetAt(s).protectedRanges();
    for (int n = 0; n < definitions.size(); ++n) if ((adding || n != i) && definitions.at(n).name.compare(title, Qt::CaseInsensitive) == 0)
        return tr("A range called “%1” already exists on this sheet.").arg(title);
    QString why;
    const auto areas = editRangeReferences(*doc->workbook(), s, draft.value(QStringLiteral("refs")).toString(), &why);
    if (areas.isEmpty()) return why;
    ProtectedRange range = adding ? ProtectedRange{} : definitions.at(i);
    range.securityDescriptor = m_rangeDescriptor;
    range.name = title; range.areas = areas; range.referencesKnown = true; range.unreadReference.clear();
    const auto mode = draft.value(QStringLiteral("passwordMode"), adding ? QStringLiteral("none") : QStringLiteral("keep")).toString();
    if (mode == QLatin1String("set")) {
        const auto password = draft.value(QStringLiteral("password")).toString();
        if (password.isEmpty()) return tr("Enter a password, or choose No password.");
        if (password != draft.value(QStringLiteral("confirm")).toString()) return tr("The passwords do not match.");
        if (!setProtectedRangePassword(&range, password)) return tr("Enter a password of 1–255 characters.");
    } else if (mode == QLatin1String("none")) setProtectedRangePassword(&range, {});
    else if (mode != QLatin1String("keep") || adding) return tr("Choose a password option.");
    if (!doc->editWorkbook(adding ? tr("Add editable range") : tr("Modify editable range"), [&](Workbook &book, qint32 *) {
        auto ranges = book.sheetAt(s).protectedRanges();
        if (adding) ranges.append(range); else ranges[i] = range;
        book.sheetAt(s).setProtectedRanges(std::move(ranges));
        return QString();
    }, false, &why)) return why;
    m_selected = protectedRangeAccessKey(range); m_mode = QStringLiteral("list"); refresh();
    return {};
}
QString CalcEditRanges::remove()
{
    if (const auto why = definitionRefusal(); !why.isEmpty()) return why;
    const int s = sheetIndex(), i = selectedIndex();
    if (i < 0) return tr("Select a range to delete.");
    QString why;
    if (!m_host->spreadsheetDocument()->editWorkbook(tr("Delete editable range"), [&](Workbook &book, qint32 *) {
        auto ranges = book.sheetAt(s).protectedRanges(); ranges.removeAt(i); book.sheetAt(s).setProtectedRanges(std::move(ranges)); return QString();
    }, false, &why)) return why;
    m_selected.clear(); refresh(); return {};
}
} // namespace QindaOffice::Apps::QindaCalc
