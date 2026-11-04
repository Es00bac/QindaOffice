// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "calc_accessibility_scan.h"
#include <QObject>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
namespace QindaOffice::Quick { class ActionModel; class MenuTree; }
namespace QindaOffice::Apps::QindaCalc {
class CalcHost;
// GUI-thread controller owned by CalcReview. The borrowed host/document outlive
// it; findings are detached snapshots and every write rechecks their revision.
class CalcAccessibility final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcReview.")
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)
public:
    explicit CalcAccessibility(CalcHost *host, QObject *parent);
    void createActions(Quick::ActionModel *model);
    void insertMenus(Quick::MenuTree *tree);
    [[nodiscard]] QVariantMap state() const;
    Q_INVOKABLE void begin();
    Q_INVOKABLE void finish();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void selectIssue(int index);
    Q_INVOKABLE void selectObject(int index);
    Q_INVOKABLE QString runCommand(const QString &id, const QVariantMap &draft = {});
    Q_INVOKABLE QVariantMap formatPreview(const QString &code) const;
signals:
    void changed();
    void dialogRequested();
private:
    struct Current {
        QString key, mode, location, details, actionText, refusal;
        int sheet = -1;
        const AccessibilityIssue *issue = nullptr;
        const QindaOffice::Calc::IO::InventoryObject *object = nullptr;
    };
    [[nodiscard]] Current current() const;
    [[nodiscard]] QString refusal(const Current &item) const;
    QString apply(const QVariantMap &draft);
    QString goTo();
    void sync();
    void page(int direction);
    CalcHost *m_host;
    AccessibilityScan m_scan;
    int m_issue = -1, m_object = -1;
    bool m_objectMode = false, m_active = false, m_pending = false;
    quint64 m_revision = 0, m_scanned = 0;
    qint64 m_firstFinding = 0;
    QString m_error;
    QVariantMap m_draft;
};
} // namespace QindaOffice::Apps::QindaCalc
