// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include <QHash>
#include <QUrl>
#include "sheet.h"
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
namespace QindaOffice::Apps::QindaCalc {
class CalcHost;
class CalcViewTools final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    Q_PROPERTY(bool formulaBar READ formulaBar NOTIFY changed)
    Q_PROPERTY(bool quickAnalysis READ quickAnalysis NOTIFY changed)
    Q_PROPERTY(bool ruler READ ruler NOTIFY changed)
    Q_PROPERTY(bool horizontalScroll READ horizontalScroll NOTIFY changed)
    Q_PROPERTY(bool verticalScroll READ verticalScroll NOTIFY changed)
    Q_PROPERTY(bool sheetTabs READ sheetTabs NOTIFY changed)
public:
    explicit CalcViewTools(CalcHost *host);
    void createActions();
    void insertMenus();
    void sync();
    bool formulaBar() const;
    bool quickAnalysis() const;
    Q_INVOKABLE QVariantMap optionsState() const;
    Q_INVOKABLE QString applyOptions(const QVariantMap &values);
    Q_INVOKABLE QString localFolder(const QUrl &url) const;
    Q_INVOKABLE void showFormulaBar();
    Q_INVOKABLE bool applyFormulaEntry(const QString &text, bool reverse = false);
    bool ruler() const;
    bool horizontalScroll() const;
    bool verticalScroll() const;
    bool sheetTabs() const;
    void syncWindowView(bool reset = false);
    void gridZoomChanged();
    void setMode(Calc::SheetViewMode mode);
    Q_INVOKABLE void setPageMargin(const QString &edge, qreal inches);
    Q_INVOKABLE QVariantMap selectionStatistics() const;
    QString statisticsText() const;
signals:
    void changed();
    void optionsRequested();
private:
    CalcHost *m_host;
    bool m_syncing = false;
    bool m_syncingWindow = false;
    QHash<QUuid, Calc::Sheet::Display> m_windows;
};
}
