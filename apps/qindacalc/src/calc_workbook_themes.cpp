// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_workbook_tools.h"
#include "calc_host.h"
#include "document_theme.h"
#include "xlsx_theme.h"
#include "preferences.h"
namespace QindaOffice::Apps::QindaCalc {
Calc::CellStyle CalcWorkbookTools::implicitDefaults() const
{
    Calc::CellStyle style;
    style.fontSize = m_host->grid() ? m_host->grid()->cellFont().pointSizeF() : 11;
    // A chosen default face is explicit; an unset preference follows the
    // document's body-font scheme when a theme is first applied.
    style.fontFamily = Quick::Preferences::instance().documentFontFamily();
    return style;
}
QVariantMap CalcWorkbookTools::themeState() const
{
    const auto &source = m_host->spreadsheetDocument()->workbook()->source;
    return Calc::documentThemeState(source.themeXml.isEmpty() ? Calc::IO::defaultThemeXml() : source.themeXml);
}
QString CalcWorkbookTools::themeName() const { return themeState().value(QStringLiteral("name")).toString(); }
QString CalcWorkbookTools::applyTheme(const QVariantMap &changes)
{
    auto *doc = m_host->spreadsheetDocument(); auto &book = *doc->workbook();
    const auto base = book.source.themeXml.isEmpty() ? Calc::IO::defaultThemeXml() : book.source.themeXml;
    QString error; const auto xml = Calc::editDocumentTheme(base, changes, &error);
    if (xml.isEmpty()) return error;
    const auto before = doc->snapshotNow(); const auto defaults = implicitDefaults();
    if (!Calc::IO::setDocumentTheme(book, xml, Calc::IO::workbookThemeResources(book.source), &error, &defaults)) return error;
    doc->commitSnapshotStep(*before, tr("Document Theme"));
    return {};
}
QString CalcWorkbookTools::useOfficeTheme()
{
    auto *doc = m_host->spreadsheetDocument(); const auto before = doc->snapshotNow(); QString error;
    const auto defaults = implicitDefaults();
    if (!Calc::IO::setDocumentTheme(*doc->workbook(), Calc::IO::defaultThemeXml(), {}, &error, &defaults)) return error;
    doc->commitSnapshotStep(*before, tr("Office Theme"));
    return {};
}
QString CalcWorkbookTools::importTheme(const QUrl &file)
{
    if (!file.isLocalFile()) return tr("Choose a local document theme file.");
    auto *doc = m_host->spreadsheetDocument(); const auto before = doc->snapshotNow(); QString error;
    const auto defaults = implicitDefaults();
    if (!Calc::IO::importDocumentTheme(*doc->workbook(), file.toLocalFile(), &error, &defaults)) return error;
    doc->commitSnapshotStep(*before, tr("Import Document Theme"));
    return {};
}
QString CalcWorkbookTools::useOfficeEffects()
{
    auto *doc = m_host->spreadsheetDocument(); const auto before = doc->snapshotNow(); QString error;
    const auto defaults = implicitDefaults();
    if (!Calc::IO::setDocumentThemeEffects(*doc->workbook(), Calc::IO::defaultThemeXml(), {}, &error, &defaults)) return error;
    doc->commitSnapshotStep(*before, tr("Office Theme Effects"));
    return {};
}
QString CalcWorkbookTools::importThemeEffects(const QUrl &file)
{
    if (!file.isLocalFile()) return tr("Choose a local document theme file.");
    auto *doc = m_host->spreadsheetDocument(); const auto before = doc->snapshotNow(); QString error;
    const auto defaults = implicitDefaults();
    if (!Calc::IO::importDocumentThemeEffects(*doc->workbook(), file.toLocalFile(), &error, &defaults)) return error;
    doc->commitSnapshotStep(*before, tr("Import Theme Effects"));
    return {};
}
QString CalcWorkbookTools::exportTheme(const QUrl &file) const
{
    if (!file.isLocalFile()) return tr("Choose a local destination for the document theme.");
    QString error;
    if (!Calc::IO::exportDocumentTheme(*m_host->spreadsheetDocument()->workbook(), file.toLocalFile(), &error)) return error;
    return {};
}
}
