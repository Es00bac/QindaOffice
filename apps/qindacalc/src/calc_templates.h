// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QObject>
#include "template_loader.h"
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
namespace QindaOffice::Calc { class Workbook; }
namespace QindaOffice::Apps::QindaCalc {
class CalcHost;
// Template commands never replace their requesting document. Loading is
// delegated to OfficeApplication, which owns the ordinary new window.
class CalcTemplates final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
public:
    explicit CalcTemplates(CalcHost *host);
    static QList<Quick::TemplateEntry> catalogue();
    void createActions();
    void insertMenus();
    // Preserve native local data sources when a loaded template becomes untitled;
    // this only rewrites addresses and never reads or refreshes their files.
    static void anchorSources(Calc::Workbook &book, const QString &sourcePath);
    Q_INVOKABLE QVariantList entries() const;
    // Local validation errors are returned here; OfficeApplication reports
    // load/window failures to this command's requesting host.
    Q_INVOKABLE QString open(const QUrl &file);
    Q_INVOKABLE QString save(const QUrl &file) const;
    Q_INVOKABLE QUrl directory() const;
    Q_INVOKABLE bool hasMacros() const;
signals:
    void galleryRequested();
    void browseRequested();
    void saveRequested();
private:
    CalcHost *m_host;
};
}
