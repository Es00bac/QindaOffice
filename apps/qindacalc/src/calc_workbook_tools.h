// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "cell_style.h"
#include <QObject>
#include <QUuid>
#include <QUrl>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
namespace QindaOffice::Apps::QindaCalc {
class CalcHost;
// Workbook-wide commands. Each mutation validates before one document undo
// step; dialogs hold copies until Apply, never live references into a workbook.
class CalcWorkbookTools final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    Q_PROPERTY(QString themeName READ themeName NOTIFY changed)
public:
    explicit CalcWorkbookTools(CalcHost *host);
    void createActions();
    void insertMenus();
    void sync();
    Q_INVOKABLE QVariantMap properties() const;
    Q_INVOKABLE QString applyProperties(const QVariantMap &values);
    QString themeName() const;
    Q_INVOKABLE QVariantMap themeState() const;
    Q_INVOKABLE QString applyTheme(const QVariantMap &changes);
    Q_INVOKABLE QString useOfficeTheme();
    Q_INVOKABLE QString useOfficeEffects();
    Q_INVOKABLE QString importThemeEffects(const QUrl &file);
    Q_INVOKABLE QString importTheme(const QUrl &file);
    Q_INVOKABLE QString exportTheme(const QUrl &file) const;
    Q_INVOKABLE QString chooseBackground(const QUrl &file);
    Q_INVOKABLE QString removeBackground();
signals:
    void changed();
    void propertiesRequested();
    void themeRequested(int tab);
    void themeImportRequested();
    void themeExportRequested();
    void themeEffectsImportRequested();
    void backgroundRequested();
private:
    Calc::CellStyle implicitDefaults() const;
    QString backgroundProblem(int sheet) const;
    void report(const QString &error);
    CalcHost *m_host;
    QUuid m_backgroundSheet;
};
}
