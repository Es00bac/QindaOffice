// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Data ▸ Queries & Connections ▸ Edit Links in QindaCalc (M103, D-119): the
// workbook's links to other workbooks (calc_engine's external_links.h) as
// Excel's dialog lists them — source file, type, update mode, status — with
// Update Values (re-read the source file through calc_io from the path
// relative to this workbook or absolute, refresh the cache, recalculate),
// Change Source (a file chosen in the portal file dialog), Open Source (a new
// QindaCalc window through the application's ordinary open path) and Break
// Link (the formulas that use the source become their values), and the
// notice bar a workbook with links shows when it opens, asking Update /
// Don't Update.
//
// AGENT-CONTRACT (consent): opening a workbook reads NO other file. The
// cached values are what the cells show until the user answers the notice
// bar or chooses Update Values; nothing else in the application updates a
// link (typing a reference to a file makes the link, and Update Values reads
// it). Every change is one undo step (SpreadsheetDocument::updateExternalLinks
// …) and rides the recovery journal with the workbook.

#include "external_links.h"

#include <QObject>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace QindaOffice::Quick {
class ActionModel;
class MenuTree;
}

namespace QindaOffice::Apps::QindaCalc {

class CalcHost;

class CalcLinks final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    // The notice bar: the workbook was opened with links to other workbooks
    // and the user has not answered yet.
    Q_PROPERTY(bool updatePrompt READ updatePrompt NOTIFY updatePromptChanged)
    Q_PROPERTY(int count READ count NOTIFY linksChanged)
public:
    explicit CalcLinks(CalcHost *host);

    void createActions(Quick::ActionModel *model);
    void insertMenus(Quick::MenuTree *tree);
    void sync(Quick::ActionModel *model);
    // The workbook was opened or restored: ask about its links.
    void documentOpened();

    [[nodiscard]] bool updatePrompt() const { return m_prompt; }
    [[nodiscard]] int count() const;

    // The file link `link` names, as a path on this machine: a relative
    // target is taken from `documentPath`'s directory. Empty when it names
    // nothing a file can be read from (an unsaved workbook's relative
    // target, a web address).
    [[nodiscard]] static QString sourcePath(const QindaOffice::Calc::ExternalLink &link, const QString &documentPath);
    // The Status column's words for a link.
    [[nodiscard]] static QString statusText(const QindaOffice::Calc::ExternalLink &link);

    // [{index, source, type, update, status, kind ("ok" | "error" |
    //   "pending" | "unsupported"), updatable, sheets}] — one row per link.
    Q_INVOKABLE QVariantList sources() const;
    // Update Values for the links at `indexes` (their positions in sources()):
    // "" when all were refreshed, else what went wrong.
    Q_INVOKABLE QString updateValues(const QVariantList &indexes);
    // Change Source: the chosen file (a file URL) becomes the link's source
    // and the link is updated from it. "" or what went wrong.
    Q_INVOKABLE QString changeSource(int index, const QUrl &file);
    // The folder the Change Source dialog opens in.
    Q_INVOKABLE QUrl sourceFolder(int index) const;
    // Open Source: the source in a new QindaCalc window. "" or why not.
    Q_INVOKABLE QString openSource(int index);
    // Break Link (the dialog has asked): "" or what went wrong.
    Q_INVOKABLE QString breakLink(int index);
    // The notice bar's answer.
    Q_INVOKABLE void answerPrompt(bool update);

signals:
    void editLinksRequested();
    void linksChanged();
    void updatePromptChanged();

private:
    [[nodiscard]] QString documentPath() const;
    void setPrompt(bool on);
    CalcHost *m_host;
    bool m_prompt = false;
};

} // namespace QindaOffice::Apps::QindaCalc
