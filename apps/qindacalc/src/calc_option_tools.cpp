// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_view_tools.h"
#include "calc_options.h"
#include "calc_host.h"
#include "calc_spelling.h"
#include <QDir>
namespace QindaOffice::Apps::QindaCalc {
bool CalcViewTools::quickAnalysis() const { return CalcOptions::instance().quickAnalysis(); }
QVariantMap CalcViewTools::optionsState() const
{
    auto options = CalcOptions::instance().snapshot();
    if (options.value(QStringLiteral("proofLanguage")).toString().isEmpty())
        options[QStringLiteral("proofLanguage")] = m_host->spelling()->state().value(QStringLiteral("language"));
    return options;
}
QString CalcViewTools::applyOptions(const QVariantMap &values)
{
    const auto language = values.value(QStringLiteral("proofLanguage")).toString();
    bool installed = language.isEmpty();
    for (const auto &item : m_host->spelling()->languages()) installed |= item.toMap().value(QStringLiteral("id")).toString() == language;
    if (!installed) return tr("Choose an installed spelling dictionary.");
    const auto error = CalcOptions::instance().apply(values);
    if (error.isEmpty()) m_host->refreshGrid();
    return error;
}
QString CalcViewTools::localFolder(const QUrl &url) const { return url.isLocalFile() ? QDir::cleanPath(url.toLocalFile()) : QString(); }
void CalcViewTools::showFormulaBar() { CalcOptions::instance().setFormulaBar(true); }
bool CalcViewTools::applyFormulaEntry(const QString &text, bool reverse)
{
    auto *doc = m_host->spreadsheetDocument(); bool accepted = true; QObject guard;
    connect(doc, &SpreadsheetDocument::editRefused, &guard, [&] { accepted = false; });
    connect(doc, &SpreadsheetDocument::inputRejected, &guard, [&] { accepted = false; });
    connect(doc, &SpreadsheetDocument::inputQuestioned, &guard, [&] { accepted = false; });
    m_host->commitFormulaBar(text);
    if (accepted && m_host->grid()) m_host->grid()->enterStep(reverse);
    return accepted;
}
}
