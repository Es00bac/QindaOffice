// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QQuickPaintedItem>
#include <QPointer>
#include <QtQml/qqmlregistration.h>
#include "calc_drawing_theme.h"
namespace QindaOffice::Apps::QindaCalc {
class CalcHost;
class ShapePreviewItem : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString geometry READ geometry WRITE setGeometry NOTIFY changed)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcHost *host READ host WRITE setHost NOTIFY changed)
public:
    explicit ShapePreviewItem(QQuickItem *parent = nullptr) : QQuickPaintedItem(parent) { setAntialiasing(true); }
    QString geometry() const { return m_geometry; }
    void setGeometry(const QString &value) { if (m_geometry != value) { m_geometry = value; emit changed(); update(); } }
    CalcHost *host() const;
    void setHost(CalcHost *);
    void paint(QPainter *) override;
signals:
    void changed();
private:
    QString m_geometry = QStringLiteral("rect");
    QPointer<CalcHost> m_host;
    DrawingThemeCache m_theme;
};
}
