// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Data ▸ Get & Transform Data ▸ From Text/CSV and Data ▸ Queries &
// Connections ▸ Refresh All, Connections in QindaCalc (M108, D-125): the
// preview dialog's model (File Origin and delimiter detection, the
// settings, the typed preview), Load to a new sheet or an existing place as
// a table, the Connections dialog (each text query with its Properties,
// Refresh and Remove), and Refresh / Refresh All that read the files again.
// calc_engine does the work (text_query.h); calc_io keeps the queries as the
// legacy connection and queryTable parts Excel writes.
//
// AGENT-CONTRACT (consent): no file is read except by the owner's action —
// choosing the file in the dialog, or Refresh / Refresh All / a connection's
// Refresh. A workbook opened with queries that refresh on open or every N
// minutes reads NOTHING until the notice bar is answered Enable (the same
// rule as the links to other workbooks, calc_links.h); a property the owner
// sets in this session counts as that answer. Every load and refresh is one
// undo step and rides the recovery journal with the workbook.

#include "text_query.h"

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace QindaOffice::Quick {
class ActionModel;
class MenuTree;
}

namespace QindaOffice::Apps::QindaCalc {

class CalcHost;

namespace CalcEng = QindaOffice::Calc;

class CalcQueries final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    // The notice bar: the workbook was opened with queries that refresh by
    // themselves and the owner has not answered yet.
    Q_PROPERTY(bool refreshPrompt READ refreshPrompt NOTIFY refreshPromptChanged)
    Q_PROPERTY(int count READ count NOTIFY queriesChanged)
public:
    explicit CalcQueries(CalcHost *host);

    void createActions(Quick::ActionModel *model);
    void insertMenus(Quick::MenuTree *tree);
    void sync(Quick::ActionModel *model, bool worksheet);
    // The workbook was opened or restored: ask about refreshing by itself.
    void documentOpened();

    [[nodiscard]] bool refreshPrompt() const { return m_prompt; }
    [[nodiscard]] int count() const;

    // ---- From Text/CSV (calc_queries_import.cpp) ----
    // The owner chose `file`: it is read now. {ok, error, path, fileName,
    // size, codePage, origins: [{codePage, name}], format: {…}, preview: {…}}
    // with the detected File Origin and delimiter, or {ok: false, error}.
    Q_INVOKABLE QVariantMap openFile(const QUrl &file);
    // The same file under the dialog's settings: {error, columns: [{name,
    // kind}], rows: [[text]], total, shown}.
    Q_INVOKABLE QVariantMap previewWith(const QVariantMap &format) const;
    // Load / Load To: {format…, where: 0 new sheet | 1 existing place,
    // location, name} → "" or what is wrong. One undo step "Load Text".
    Q_INVOKABLE QString load(const QVariantMap &answer);
    // The file Load is about to use is the one the preview shows.
    Q_INVOKABLE void closeFile();

    // ---- Queries & Connections (calc_queries_refresh.cpp) ----
    // [{id, name, description, file, table, sheet, rows, status, kind ("ok" |
    //   "error" | "pending"), refreshOnOpen, minutes}] — one per text query.
    Q_INVOKABLE QVariantList connections() const;
    // Refresh: "" when read again, else what went wrong (the file missing,
    // the table boxed in by data below it …). One undo step.
    Q_INVOKABLE QString refresh(int id);
    // Refresh All: the same for every query in ONE undo step; "" or what
    // went wrong (partial failures are reported, the rest still refreshes).
    Q_INVOKABLE QString refreshAll();
    // Properties: {id, name, description, file, refreshOnOpen, minutes,
    // codePage, delimiter text}; saveProperties applies name, description,
    // refresh on open and refresh every N minutes ("" or what is wrong).
    Q_INVOKABLE QVariantMap properties(int id) const;
    Q_INVOKABLE QString saveProperties(int id, const QVariantMap &values);
    // Remove: the connection goes, the table and its data stay.
    Q_INVOKABLE void remove(int id);
    // The notice bar's answer.
    Q_INVOKABLE void answerPrompt(bool enable);
    // Refresh every N minutes: the queries whose interval has run out at `now`
    // refresh in one undo step — only once the owner allowed refreshing by
    // itself (answerPrompt(true), or a refresh setting made in the session).
    // The minute timer calls this; a test passes a later `now`.
    void refreshDue(const QDateTime &now);

signals:
    void textImportRequested();
    void connectionsRequested();
    void refreshPromptChanged();
    void queriesChanged();

private:
    [[nodiscard]] QString filePathOf(const CalcEng::TextQuery &query) const;
    void setPrompt(bool on);
    // Reads each query's file and refreshes its table inside one undo step
    // named `undoText`; "" when all went, else what went wrong (failures
    // are listed, the queries that could refresh still did).
    [[nodiscard]] QString refreshQueries(const QList<qint32> &ids, const QString &undoText);
    [[nodiscard]] QString refreshOne(CalcEng::Workbook &book, qint32 id);
    [[nodiscard]] CalcEng::TextFormat formatFrom(const QVariantMap &values) const;
    [[nodiscard]] static QVariantMap formatToMap(const CalcEng::TextFormat &format);

    CalcHost *m_host;
    bool m_prompt = false;
    bool m_automatic = false;       // the owner allowed refreshing by itself this session
    QTimer m_timer;
    QHash<qint32, QString> m_status;           // session: last refresh outcome per query id
    QHash<qint32, QDateTime> m_refreshed;      // session: when each was last refreshed
    // The file the preview dialog shows: read once, when the owner chose it.
    QString m_openPath;
    QByteArray m_openBytes;
};

} // namespace QindaOffice::Apps::QindaCalc
