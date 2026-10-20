// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The model behind DriveDialog.qml: which Google account, which place or
// folder, the page of files shown, the notice when something needs the user
// (sign in, consent, offline) and the running download. One per
// DocumentHost; it holds no document and no Drive credentials — the
// DriveHub's sessions do.
//
// AGENT-CONTRACT (D-114): opening a file downloads or exports it into the
// DriveCache, writes its binding sidecar and emits fileReady(path); the host
// hands that path to the application's normal open flow
// (openPathsRequested), so everything after the download is the same code a
// local file takes. Save mode never uploads: it emits saveChosen() and the
// host runs its own save-then-upload flow (document_host_drive.cpp).

#include "drive_hub.h"

#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <functional>

namespace QindaOffice::Quick {

class DriveBrowser : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("A DriveBrowser belongs to a DocumentHost.")
    Q_PROPERTY(QString mode READ mode NOTIFY modeChanged)
    Q_PROPERTY(QVariantList accounts READ accounts NOTIFY accountsChanged)
    Q_PROPERTY(int accountIndex READ accountIndex NOTIFY accountsChanged)
    Q_PROPERTY(QString place READ place NOTIFY locationChanged)
    Q_PROPERTY(QVariantList breadcrumb READ breadcrumb NOTIFY locationChanged)
    Q_PROPERTY(QString searchText READ searchText NOTIFY locationChanged)
    Q_PROPERTY(QVariantList items READ items NOTIFY itemsChanged)
    Q_PROPERTY(bool hasMore READ hasMore NOTIFY itemsChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool transferring READ transferring NOTIFY transferChanged)
    // 0..1, or -1 while the size is unknown.
    Q_PROPERTY(double progress READ progress NOTIFY transferChanged)
    Q_PROPERTY(QString transferText READ transferText NOTIFY transferChanged)
    // {kind, text, action, actionLabel}; kind "" = no notice. Kinds: noAccounts,
    // signIn, consent, noClient, offline, error.
    Q_PROPERTY(QVariantMap notice READ notice NOTIFY noticeChanged)
    Q_PROPERTY(QStringList filters READ filters NOTIFY filtersChanged)
    Q_PROPERTY(int filterIndex READ filterIndex NOTIFY filtersChanged)
    Q_PROPERTY(QString suggestedName READ suggestedName NOTIFY modeChanged)
    Q_PROPERTY(bool canSaveHere READ canSaveHere NOTIFY locationChanged)
    Q_PROPERTY(QString emptyText READ emptyText NOTIFY itemsChanged)

public:
    using HubProvider = std::function<Cloud::DriveHub *()>;
    // True when the window (or another one) holds that path open, so a
    // download must not replace it.
    using PathInUse = std::function<bool(const QString &)>;

    explicit DriveBrowser(HubProvider hub, QObject *parent = nullptr);

    void setPathInUse(PathInUse inUse) { m_inUse = std::move(inUse); }

    [[nodiscard]] QString mode() const { return m_mode; }
    [[nodiscard]] QVariantList accounts() const { return m_accountRows; }
    [[nodiscard]] int accountIndex() const { return m_accountIndex; }
    [[nodiscard]] QString place() const { return m_place; }
    [[nodiscard]] QVariantList breadcrumb() const;
    [[nodiscard]] QString searchText() const { return m_search; }
    [[nodiscard]] QVariantList items() const { return m_items; }
    [[nodiscard]] bool hasMore() const { return !m_nextToken.isEmpty(); }
    [[nodiscard]] bool busy() const { return m_busy; }
    [[nodiscard]] bool transferring() const { return m_transferring; }
    [[nodiscard]] double progress() const { return m_progress; }
    [[nodiscard]] QString transferText() const { return m_transferText; }
    [[nodiscard]] QVariantMap notice() const { return m_notice; }
    [[nodiscard]] QStringList filters() const { return m_filters; }
    [[nodiscard]] int filterIndex() const { return m_filterIndex; }
    [[nodiscard]] QString suggestedName() const { return m_suggestedName; }
    [[nodiscard]] bool canSaveHere() const;
    [[nodiscard]] QString emptyText() const;

    // `mode`: "open" | "save". `filters` are the application's QFileDialog
    // style name filters ("Documents (*.docx *.odt);;All files (*)").
    Q_INVOKABLE void begin(const QString &mode, const QStringList &filters, const QString &suggestedName = {});
    Q_INVOKABLE void selectAccount(int index);
    Q_INVOKABLE void selectPlace(const QString &place);   // mydrive | shared | recent | starred
    Q_INVOKABLE void enterFolder(const QString &id, const QString &name);
    Q_INVOKABLE void goToCrumb(int index);                // 0 = the place's root
    Q_INVOKABLE void search(const QString &text);
    Q_INVOKABLE void setFilterIndex(int index);
    Q_INVOKABLE void loadMore();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void activate(int row);
    Q_INVOKABLE void confirmSave(const QString &name);
    // The notice's button: sign in (or sign in again), or retry.
    Q_INVOKABLE void runNoticeAction();
    Q_INVOKABLE void cancelTransfer();
    // The dialog closed: stop listing and abandon any transfer.
    Q_INVOKABLE void end();

    // Exposed for tests: the dialog's filter test.
    [[nodiscard]] static bool matchesFilter(const Cloud::DriveFile &file, const QString &filter);
    [[nodiscard]] static QStringList suffixesOf(const QString &filter);

signals:
    void modeChanged();
    void accountsChanged();
    void locationChanged();
    void itemsChanged();
    void busyChanged();
    void transferChanged();
    void noticeChanged();
    void filtersChanged();
    // A file was downloaded/exported into the cache and bound.
    void fileReady(const QString &path);
    void saveChosen(const QString &accountId, const QString &parentId, const QString &name);
    void statusMessage(const QString &text);

private:
    struct Crumb {
        QString id;
        QString name;
    };
    [[nodiscard]] Cloud::DriveHub *hub() const { return m_hub ? m_hub() : nullptr; }
    [[nodiscard]] QString accountId() const;
    void openAccountList();
    void resetListing();
    void fetchPage(bool autoFill);
    void rebuildItems();
    void setBusy(bool busy);
    void setNotice(const QString &kind, const QString &text, const QString &action = {}, const QString &label = {});
    void clearNotice();
    void noticeFromStatus(const Cloud::DriveStatus &status);
    void startOpen(const Cloud::DriveFile &file);
    void setTransfer(bool on, const QString &text = {}, double progress = -1);
    [[nodiscard]] QVariantMap rowFor(const Cloud::DriveFile &file, bool enabled) const;
    [[nodiscard]] QString kindText(const Cloud::DriveFile &file) const;

    HubProvider m_hub;
    PathInUse m_inUse;
    QString m_mode = QStringLiteral("open");
    QVariantList m_accountRows;
    int m_accountIndex = -1;
    QString m_place = QStringLiteral("mydrive");
    QList<Crumb> m_crumbs;
    QString m_search;
    QList<Cloud::DriveFile> m_raw;
    QVariantList m_items;
    QList<Cloud::DriveFile> m_shown;   // the rows of m_items, same order
    QString m_nextToken;
    QStringList m_filters;
    int m_filterIndex = 0;
    QString m_suggestedName;
    QVariantMap m_notice;
    QString m_noticeAction;
    bool m_busy = false;
    bool m_transferring = false;
    double m_progress = -1;
    QString m_transferText;
    int m_generation = 0;
    int m_autoPages = 0;
    QPointer<Cloud::DriveJob> m_listJob;
    QPointer<Cloud::DriveJob> m_transferJob;
    QString m_lastAccountId;
};

} // namespace QindaOffice::Quick
