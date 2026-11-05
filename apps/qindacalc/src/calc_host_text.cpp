// SPDX-License-Identifier: GPL-3.0-or-later
// CalcHost's text side: find and replace over the active sheet (inputs
// and display text, row-major, wrapping), the New from Template submenu,
// the print paginator and charts. Split from calc_host.cpp for the line
// budget.

#include "calc_host.h"

#include "calc_print.h"

#include "spreadsheet_item.h"
#include "standard_actions.h"
#include "template_loader.h"

#include "chart_spec.h"
#include "sheet.h"

#include <QPainter>
#include <QFileInfo>
#include <QPrinter>
#include <QUndoStack>
#include <QCryptographicHash>
#include <QSet>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
using Quick::MenuNode;
namespace ActionId = Quick::ActionId;

namespace {
// Turns a template display name into a stable, valid id suffix.
QString sanitizedId(const QString &name)
{
    QString out;
    out.reserve(name.size());
    for (const QChar c : name) {
        out.append(c.isLetterOrNumber() ? c : QLatin1Char('_'));
    }
    return out;
}
} // namespace

void CalcHost::refreshTemplateActions()
{
    const auto templates = CalcTemplates::catalogue();
    const auto previous = m_templateActionIds;
    for (const auto &id : previous) actions()->setEnabled(id, false);
    m_templateActionIds.clear();
    MenuNode submenu = MenuNode::submenu(QStringLiteral("fileTemplateMenu"), tr("New from &Template"));
    QSet<QString> ids;
    for (const auto &entry : templates) {
        QString id;
        for (auto it = m_templateActionPaths.cbegin(); it != m_templateActionPaths.cend(); ++it)
            if (it.value() == entry.path) { id = it.key(); break; }
        if (id.isEmpty()) {
            id = QStringLiteral("calcTemplate_%1").arg(sanitizedId(entry.name));
            if (ids.contains(id) || m_templateActionPaths.contains(id)) id += QLatin1Char('_') + QString::fromLatin1(
                QCryptographicHash::hash(entry.path.toUtf8(), QCryptographicHash::Sha256).toHex().left(16));
        }
        if (ids.contains(id)) continue;
        ids.insert(id); m_templateActionIds.append(id);
        if (!actions()->entry(id)) {
            connect(actions()->add(id, entry.name), &ActionEntry::triggered, this, [this, path = entry.path] { loadTemplate(path); });
            m_templateActionPaths.insert(id, entry.path);
        }
        actions()->setEnabled(id, true); submenu.children.append(MenuNode::action(id));
    }
    if (!submenu.children.isEmpty()) {
        if (!menuTree()->replaceSubmenu(submenu.id, submenu))
            menuTree()->insertInto(QStringLiteral("fileMenu"), QString::fromLatin1(ActionId::kFileCloseWindow), submenu);
    } else if (menuTree()->find(submenu.id) && actions()->entry(QString::fromLatin1(ActionId::kCalcNewFromTemplate))) {
        submenu.children = {MenuNode::action(QString::fromLatin1(ActionId::kCalcNewFromTemplate)), MenuNode::action(QString::fromLatin1(ActionId::kCalcBrowseTemplate))};
        menuTree()->replaceSubmenu(submenu.id, submenu);
    }
    if (previous != m_templateActionIds) emit templatesChanged();
}

void CalcHost::createTextActions()
{
    for (const char *id : {ActionId::kEditFind, ActionId::kEditFindNext, ActionId::kEditFindPrevious,
                           ActionId::kEditReplace}) {
        action(QString::fromLatin1(id))->setEnabled(true);
    }
    connect(action(QString::fromLatin1(ActionId::kEditFind)), &ActionEntry::triggered, this,
            [this] { emit findRequested(false); });
    connect(action(QString::fromLatin1(ActionId::kEditReplace)), &ActionEntry::triggered, this,
            [this] { emit findRequested(true); });
    // Find Next/Previous re-open the bar; the bar itself answers them once
    // it is up (CalcWindow.qml wires the entries to its find bar).

    refreshTemplateActions();
    // Pictures. Unlike charts this needs no optional dependency — Qt's own
    // image plugins decode, and the engine only ever holds the bytes.
    connect(actions()->add(QString::fromLatin1(ActionId::kInsertImage), tr("&Image…"), {},
                           QStringLiteral("image")),
            &ActionEntry::triggered, this, [this] { emit imageDialogRequested(); });

    // Charts: Insert ▸ Chart opens the dialog (CalcCharts, M105).
    ActionEntry *chart = actions()->add(QString::fromLatin1(ActionId::kInsertChart), tr("&Chart…"), {},
                                        QStringLiteral("chart-column"));
    connect(chart, &ActionEntry::triggered, this, [this] {
        emit chartDialogRequested(m_charts != nullptr ? m_charts->insertState().value(QStringLiteral("range")).toString() : QString());
    });
}

void CalcHost::insertImageChosen(const QUrl &file)
{
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    const CellAddr at = cursor();
    if (spreadsheetDocument()->addImageFromFile(path, at.row, at.col) && m_grid)
        m_grid->selectPicture(m_document->workbook()->images.last().id);
}

// ---- templates ----------------------------------------------------------------------

void CalcHost::loadTemplate(const QString &path)
{
    emit newTemplateWindowRequested(path);
}

void CalcHost::loadTemplateResolved(const QString &path, const QString &choice)
{
    // Keep the old QML callable stable; its historical consent dialog no
    // longer appears because New from Template never replaces this document.
    if (choice != QLatin1String("cancel")) loadTemplate(path);
}

bool CalcHost::opensAsTemplate(const QString &path) const
{
    return path.endsWith(QLatin1String(".xltx"), Qt::CaseInsensitive)
        || path.endsWith(QLatin1String(".xltm"), Qt::CaseInsensitive);
}

bool CalcHost::loadTemplatePath(const QString &path, QString *error)
{
    if (!isPristineUntitled()) {
        if (error) *error = tr("Create a new window before loading a template.");
        return false;
    }
    if (!m_document->load(path, error)) return false;
    CalcTemplates::anchorSources(*m_document->workbook(), m_document->canonicalPath());
    m_document->adoptPath(QString());
    m_document->undoStack()->resetClean(); // Undo must not make an unsaved template copy pristine.
    m_document->setDirty(true);
    // Loading scheduled recovery while the source path was still attached.
    // Replace that pending metadata with this untitled copy's identity.
    m_document->notifyContentChanged();
    documentReplaced();
    return true;
}

// ---- find and replace ---------------------------------------------------------------
// Since M106 (D-123) Find and Replace is CalcEditing's (calc_editing_find.cpp) over calc_engine's
// find.h: Excel's dialog with its options replaced the shell's find bar and its plain search.

// ---- print --------------------------------------------------------------------------

Quick::PrintRenderCallback CalcHost::printRenderCallback() const
{
    // M78 (D-087): Excel's pages — Page Setup, print area and titles,
    // breaks, headers and footers (calc_print.cpp). Snapshot what to print
    // now; the render runs synchronously inside the print job.
    SheetPrintContext context;
    context.baseFont = m_grid != nullptr ? m_grid->cellFont() : QFont();
    if (context.baseFont.pointSizeF() <= 0) {
        context.baseFont.setPointSizeF(11);
    }
    const QFileInfo file(m_document->canonicalPath());
    context.fileName = m_document->canonicalPath().isEmpty() ? tr("Book1") : file.fileName();
    context.filePath = m_document->canonicalPath().isEmpty() ? QString() : file.absolutePath() + QLatin1Char('/');
    return sheetPrintRender(m_document, m_document->activeSheet(), context);
}

bool CalcHost::printPrefersLandscape() const
{
    return sheet().pageSetup().orientation == 1;
}

std::optional<QPageLayout> CalcHost::printPageLayout() const
{
    return sheetPageLayout(m_document, m_document->activeSheet());
}

} // namespace QindaOffice::Apps::QindaCalc
