// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "value.h"
#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <memory>
namespace QindaOffice::Apps::QindaCalc {
class CalcHost;
class SpreadsheetDocument;
class CalcQuickAnalysis final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    Q_PROPERTY(QVariantMap selection READ selection NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
public:
    explicit CalcQuickAnalysis(CalcHost *host);
    ~CalcQuickAnalysis() override;
    void createActions();
    void insertMenus();
    void sync();
    bool available() const;
    QVariantMap selection() const;
    Q_INVOKABLE QVariantList groups() const;
    // Every choice is the id of a persistent ActionEntry. A successful
    // choice performs one existing document command and remains undoable.
    Q_INVOKABLE QString apply(const QString &id);
    Q_INVOKABLE QString preview(const QString &id);
    Q_INVOKABLE void clearPreview();
signals:
    void changed();
    void requested();
    void applied();
    void failed(const QString &problem);
    void dismissed();
private:
    QString applyTo(SpreadsheetDocument *document, const QindaOffice::Calc::CellRange &selected, const QString &id);
    QString totals(SpreadsheetDocument *document, const QindaOffice::Calc::CellRange &selected, const QString &operation, bool rows);
    QString sparkline(SpreadsheetDocument *document, const QindaOffice::Calc::CellRange &selected, int type);
    QString selectionProblem() const;
    CalcHost *m_host;
    std::unique_ptr<SpreadsheetDocument> m_preview;
};
}
