// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_workbook_tools.h"
#include "calc_host.h"
#include "standard_actions.h"
#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QMimeDatabase>
namespace QindaOffice::Apps::QindaCalc {
namespace ActionId = Quick::ActionId;
CalcWorkbookTools::CalcWorkbookTools(CalcHost *host) : QObject(host), m_host(host)
{
    connect(host->spreadsheetDocument(), &SpreadsheetDocument::contentChanged, this, [this] { sync(); emit changed(); });
    connect(host, &CalcHost::sheetsChanged, this, [this] { sync(); emit changed(); });
}
void CalcWorkbookTools::report(const QString &error)
{
    if (!error.isEmpty()) m_host->showStatusMessage(error, 8000);
}
void CalcWorkbookTools::createActions()
{
    const auto add = [this](const char *id, const QString &label, const char *icon, auto callback) {
        auto *action = m_host->actions()->add(QString::fromLatin1(id), label, {}, QString::fromLatin1(icon));
        connect(action, &Quick::ActionEntry::triggered, this, callback);
    };
    add(ActionId::kCalcProperties, tr("Workbook Properties…"), "file-text", [this] { emit propertiesRequested(); });
    add(ActionId::kCalcThemes, tr("Document Theme…"), "palette", [this] { emit themeRequested(0); });
    add(ActionId::kCalcThemeColors, tr("Theme Colors…"), "palette", [this] { emit themeRequested(0); });
    add(ActionId::kCalcThemeFonts, tr("Theme Fonts…"), "type", [this] { emit themeRequested(1); });
    add(ActionId::kCalcThemeEffects, tr("Browse for Theme Effects…"), "sparkles", [this] { emit themeEffectsImportRequested(); });
    add(ActionId::kCalcThemeOfficeEffects, tr("Office Theme Effects"), "rotate-ccw", [this] { report(useOfficeEffects()); });
    add(ActionId::kCalcThemeOfficeDefault, tr("Office Theme"), "rotate-ccw", [this] { report(useOfficeTheme()); });
    add(ActionId::kCalcBrowseThemes, tr("Browse for Themes…"), "folder-open", [this] { emit themeImportRequested(); });
    add(ActionId::kCalcSaveTheme, tr("Save Current Theme…"), "save", [this] { emit themeExportRequested(); });
    add(ActionId::kCalcBackground, tr("Sheet Background…"), "image", [this] {
        auto *doc = m_host->spreadsheetDocument();
        if (const auto problem = backgroundProblem(doc->activeSheet()); !problem.isEmpty()) { report(problem); return; }
        m_backgroundSheet = doc->workbook()->sheetAt(doc->activeSheet()).identity();
        emit backgroundRequested();
    });
    add(ActionId::kCalcDeleteBackground, tr("Delete Background"), "trash-2", [this] { report(removeBackground()); });
}
void CalcWorkbookTools::insertMenus()
{
    using Quick::MenuNode;
    m_host->menuTree()->insertInto(QStringLiteral("fileMenu"), QString::fromLatin1(ActionId::kFilePrint),
                                  MenuNode::action(QString::fromLatin1(ActionId::kCalcProperties)));
    const QString before = QString::fromLatin1(ActionId::kCalcPageSetup);
    m_host->menuTree()->insertInto(QStringLiteral("calcPageLayoutMenu"), before,
        MenuNode::submenu(QStringLiteral("calcThemesMenu"), tr("Themes"), {
            MenuNode::action(QString::fromLatin1(ActionId::kCalcThemes)),
            MenuNode::action(QString::fromLatin1(ActionId::kCalcThemeColors)),
            MenuNode::action(QString::fromLatin1(ActionId::kCalcThemeFonts)),
            MenuNode::action(QString::fromLatin1(ActionId::kCalcThemeEffects)),
            MenuNode::action(QString::fromLatin1(ActionId::kCalcThemeOfficeEffects)),
            MenuNode::separator(), MenuNode::action(QString::fromLatin1(ActionId::kCalcThemeOfficeDefault)),
            MenuNode::action(QString::fromLatin1(ActionId::kCalcBrowseThemes)),
            MenuNode::action(QString::fromLatin1(ActionId::kCalcSaveTheme))}));
    for (const char *id : {ActionId::kCalcBackground, ActionId::kCalcDeleteBackground})
        m_host->menuTree()->insertInto(QStringLiteral("calcPageLayoutMenu"), before, MenuNode::action(QString::fromLatin1(id)));
}
void CalcWorkbookTools::sync()
{
    auto *doc = m_host->spreadsheetDocument();
    const bool enabled = backgroundProblem(doc->activeSheet()).isEmpty();
    const auto &background = doc->workbook()->sheetAt(doc->activeSheet()).background();
    m_host->actions()->setEnabled(QString::fromLatin1(ActionId::kCalcBackground), enabled);
    m_host->actions()->setEnabled(QString::fromLatin1(ActionId::kCalcDeleteBackground),
        enabled && (!background.data.isEmpty() || !background.initialized));
}
QVariantMap CalcWorkbookTools::properties() const
{
    const auto *doc = m_host->spreadsheetDocument();
    const auto &source = doc->workbook()->source;
    const QFileInfo info(doc->canonicalPath());
    return {{QStringLiteral("title"), source.title}, {QStringLiteral("subject"), source.subject},
            {QStringLiteral("creator"), source.creator}, {QStringLiteral("keywords"), source.keywords},
            {QStringLiteral("description"), source.description}, {QStringLiteral("category"), source.category},
            {QStringLiteral("created"), source.created.toLocalTime().toString(Qt::ISODate)},
            {QStringLiteral("path"), doc->canonicalPath()},
            {QStringLiteral("modified"), info.exists() ? info.lastModified().toLocalTime().toString(Qt::ISODate) : QString()}};
}
QString CalcWorkbookTools::applyProperties(const QVariantMap &values)
{
    auto *doc = m_host->spreadsheetDocument();
    auto next = doc->workbook()->source;
    for (const QString &key : {QStringLiteral("title"), QStringLiteral("subject"), QStringLiteral("creator"),
                               QStringLiteral("keywords"), QStringLiteral("description"), QStringLiteral("category")}) {
        if (values.value(key).toString().size() > 32767) return tr("A property can contain at most 32,767 characters.");
    }
    next.title = values.value(QStringLiteral("title"), next.title).toString();
    next.subject = values.value(QStringLiteral("subject"), next.subject).toString();
    next.creator = values.value(QStringLiteral("creator"), next.creator).toString();
    next.keywords = values.value(QStringLiteral("keywords"), next.keywords).toString();
    next.description = values.value(QStringLiteral("description"), next.description).toString();
    next.category = values.value(QStringLiteral("category"), next.category).toString();
    if (next == doc->workbook()->source) return {};
    const auto before = doc->snapshotNow(); doc->workbook()->source = next;
    doc->commitSnapshotStep(*before, tr("Workbook Properties"));
    return {};
}
QString CalcWorkbookTools::backgroundProblem(int sheet) const
{
    const auto *doc = m_host->spreadsheetDocument();
    if (sheet < 0 || sheet >= doc->workbook()->sheetCount()) return tr("The background's worksheet no longer exists.");
    if (doc->isGrouped()) return tr("Select one worksheet before changing its background.");
    const auto &target = doc->workbook()->sheetAt(sheet);
    if (target.isChartSheet()) return tr("A chart sheet has no worksheet background.");
    if (target.protection().objects) return tr("Unprotect the sheet's objects before changing its background.");
    return {};
}
QString CalcWorkbookTools::chooseBackground(const QUrl &file)
{
    auto *doc = m_host->spreadsheetDocument();
    int index = -1;
    for (int s = 0; s < doc->workbook()->sheetCount(); ++s)
        if (doc->workbook()->sheetAt(s).identity() == m_backgroundSheet) { index = s; break; }
    if (const auto problem = backgroundProblem(index); !problem.isEmpty()) return problem;
    if (!file.isLocalFile()) return tr("Choose a local image file.");
    QFile image(file.toLocalFile());
    if (!image.open(QIODevice::ReadOnly)) return image.errorString();
    if (image.size() > 64 * 1024 * 1024) return tr("The background image exceeds 64 MiB.");
    Calc::SheetBackground background; background.data = image.readAll();
    QBuffer input(&background.data); input.open(QIODevice::ReadOnly);
    QImageReader reader(&input); reader.setAutoTransform(true);
    background.extension = QString::fromLatin1(reader.format()).toLower();
    const auto decoded = reader.read();
    if (decoded.isNull()) return tr("The background could not be read: %1").arg(reader.errorString());
    background.mediaType = QMimeDatabase().mimeTypeForData(background.data).name();
    const auto before = doc->snapshotNow();
    doc->workbook()->sheetAt(index).setBackground(std::move(background));
    doc->commitSnapshotStep(*before, tr("Sheet Background"));
    return {};
}
QString CalcWorkbookTools::removeBackground()
{
    auto *doc = m_host->spreadsheetDocument();
    const int index = doc->activeSheet();
    if (const auto problem = backgroundProblem(index); !problem.isEmpty()) return problem;
    auto &sheet = doc->workbook()->sheetAt(index);
    if (sheet.background().initialized && sheet.background().data.isEmpty()) return {};
    const auto before = doc->snapshotNow(); sheet.setBackground({});
    doc->commitSnapshotStep(*before, tr("Delete Background"));
    return {};
}
}
