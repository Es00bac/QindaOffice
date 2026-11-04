// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "protected_range.h"
#include <QObject>
#include <QVariantMap>
#include <optional>
#include <QtQml/qqmlregistration.h>
class QEventLoop;
namespace QindaOffice::Quick { class ActionModel; class MenuTree; }
namespace QindaOffice::Apps::QindaCalc {
class CalcHost;
// Window-owned GUI-thread view/controller. Manager edits pin a sheet and a
// revision; unlock prompts pin verifier keys. Plaintext lives only in the
// current check and is never persisted. Host/document outlive the controller.
class CalcEditRanges final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcReview.")
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)
    Q_PROPERTY(QVariantMap unlockState READ unlockState NOTIFY unlockChanged)
    Q_PROPERTY(QVariantMap permissionState READ permissionState NOTIFY permissionsChanged)
public:
    explicit CalcEditRanges(CalcHost *host, QObject *parent);
    ~CalcEditRanges() override;
    // Explicit VBA Unprotect: omitted password uses the normal prompt;
    // supplied passwords verify on a detached worker without opening a dialog.
    [[nodiscard]] bool unlockForMacro(qint32 sheet, const QByteArray &key, const std::optional<QString> &password);
    [[nodiscard]] bool unlockPending() const { return m_unlockPending; }
    void cancelPendingUnlock(); // trusted macro Stop; invalidates explicit checks too
    void createActions(Quick::ActionModel *);
    void insertMenus(Quick::MenuTree *);
    [[nodiscard]] QVariantMap state() const;
    [[nodiscard]] QVariantMap unlockState() const;
    [[nodiscard]] QVariantMap permissionState() const;
    Q_INVOKABLE void begin();
    Q_INVOKABLE void finish();
    Q_INVOKABLE void select(int index);
    Q_INVOKABLE void selectUnlock(int index);
    Q_INVOKABLE void selectPermission(int index);
    Q_INVOKABLE QString runCommand(const QString &id, const QVariantMap &draft = {});
signals:
    void changed();
    void dialogRequested();
    void selectionPicked(const QString &references);
    void unlockRequested();
    void unlockChanged();
    void unlockFinished();
    void permissionsRequested();
    void permissionsFinished();
    void permissionsChanged();
    void principalResolved(const QString &name, const QString &sid);
private:
    [[nodiscard]] int sheetIndex() const;
    [[nodiscard]] int selectedIndex() const;
    [[nodiscard]] QString definitionRefusal() const;
    [[nodiscard]] QString selectionText() const;
    [[nodiscard]] QString nextTitle() const;
    void refresh();
    void sync();
    void beginEdit(bool adding);
    void createPermissionActions(Quick::ActionModel *);
    void syncPermissions();
    void beginPermissions();
    void finishPermissions(bool accepted);
    void changePermission(std::optional<bool> deny);
    void resolvePrincipal();
    QString save(const QVariantMap &);
    QString remove();
    bool requestUnlock(qint32 sheet, QindaOffice::Calc::CellAddr, const QList<int> &, bool wait = true);
    void finishUnlock(bool accepted);
    void submitPassword(const QString &);
    CalcHost *m_host;
    QString m_sheet, m_mode = QStringLiteral("list"), m_error, m_initialRefs;
    QByteArray m_selected;
    QVariantMap m_draft;
    quint64 m_revision = 0, m_epoch = 0;
    bool m_open = false;
    qint32 m_unlockSheet = -1;
    QString m_unlockSheetName, m_unlockLocation, m_unlockError;
    QList<QindaOffice::Calc::ProtectedRange> m_unlockRanges;
    int m_unlockIndex = 0;
    quint64 m_unlockRevision = 0;
    bool m_unlockPending = false, m_accepted = false;
    bool m_checkingPassword = false;
    quint64 m_unlockGeneration = 0;
    quint64 m_macroUnlockGeneration = 0;
    QEventLoop *m_wait = nullptr;
    QString m_rangeDescriptor, m_permissionDescriptor, m_permissionError;
    int m_permissionIndex = -1;
    bool m_permissionsOpen = false, m_permissionsReadOnly = false, m_resolvingPrincipal = false;
    quint64 m_permissionGeneration = 0;
};
} // namespace QindaOffice::Apps::QindaCalc
