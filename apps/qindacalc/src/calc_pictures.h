// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "image_spec.h"
#include <QObject>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
namespace QindaOffice::Apps::QindaCalc {
class CalcHost;
class CalcPictures final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    Q_PROPERTY(QUuid current READ current NOTIFY changed)
    Q_PROPERTY(bool selected READ selected NOTIFY changed)
    Q_PROPERTY(QVariantList objects READ objects NOTIFY changed)
public:
    explicit CalcPictures(CalcHost *host);
    void createActions();
    void insertMenus();
    void wireGrid();
    void sync();
    QUuid current() const;
    bool selected() const { return !current().isNull(); }
    QVariantList objects() const;
    Q_INVOKABLE void select(const QUuid &id);
    Q_INVOKABLE QVariantMap beginFormat();
    Q_INVOKABLE QString apply(const QUuid &id, const QVariantMap &changes);
    Q_INVOKABLE QVariantMap state() const;
signals:
    void changed();
    void formatRequested();
private:
    void change(const QVariantMap &changes);
    CalcHost *m_host;
    Calc::ImageSpec m_before;
    QRectF m_beforeFrame;
    QUuid m_dialogId, m_sheetId;
};
} // namespace QindaOffice::Apps::QindaCalc
