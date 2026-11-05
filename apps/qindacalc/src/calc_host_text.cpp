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

    // New from Template: one entry per shipped template, generated ids
    // (calcTemplate_<name>) that stay stable (plan rule 4).
    const QList<Quick::TemplateEntry> templates = Quick::templatesFor(QStringLiteral("QindaCalc"));
    if (!templates.isEmpty()) {
        MenuNode submenu = MenuNode::submenu(QStringLiteral("fileTemplateMenu"), tr("New from &Template"));
        for (const Quick::TemplateEntry &entry : templates) {
            const QString id = QStringLiteral("calcTemplate_%1").arg(sanitizedId(entry.name));
            connect(actions()->add(id, entry.name), &ActionEntry::triggered, this,
                    [this, path = entry.path] { loadTemplate(path); });
            submenu.children.append(MenuNode::action(id));
        }
        menuTree()->insertInto(QStringLiteral("fileMenu"), QString::fromLatin1(ActionId::kFileCloseWindow),
                               submenu);
    }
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
    // Loading a template replaces the workbook: ask first when the current
    // one has unsaved changes (same contract as closing).
    if (m_document->isDirty()) {
        m_pendingTemplate = path;
        emit templateConsentRequested(path);
        return;
    }
    loadTemplateResolved(path, QStringLiteral("discard"));
}

void CalcHost::loadTemplateResolved(const QString &path, const QString &choice)
{
    m_pendingTemplate.clear();
    if (choice == QLatin1String("cancel")) {
        return;
    }
    if (choice == QLatin1String("save")) {
        // A cancelled or failed save also cancels the template load.
        m_pendingTemplate = path;
        auto *once = new QObject(this);
        connect(this, &Quick::DocumentHost::saveFinished, once, [this, once, path](bool ok) {
            once->deleteLater();
            if (ok && m_pendingTemplate == path) {
                loadTemplateResolved(path, QStringLiteral("discard"));
            } else {
                m_pendingTemplate.clear();
            }
        });
        save();
        return;
    }
    QString error;
    if (!m_document->load(path, &error)) {
        // Fail honestly: a broken template must not look like a no-op click.
        showStatusMessage(tr("Template failed: %1").arg(error), 8000);
        return;
    }
    m_document->adoptPath(QString());
    m_document->setDirty(true);
    documentReplaced();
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
