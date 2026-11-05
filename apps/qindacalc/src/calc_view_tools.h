// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
namespace QindaOffice::Apps::QindaCalc {
class CalcHost;
class CalcViewTools final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    Q_PROPERTY(bool formulaBar READ formulaBar NOTIFY changed)
public:
    explicit CalcViewTools(CalcHost *host);
    void createActions();
    void insertMenus();
    void sync();
    bool formulaBar() const;
    Q_INVOKABLE QVariantMap selectionStatistics() const;
    QString statisticsText() const;
signals:
    void changed();
private:
    CalcHost *m_host;
    bool m_syncing = false;
};
}
