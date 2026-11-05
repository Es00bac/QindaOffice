// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "json_settings.h"
#include "calc_autocorrect.h"
#include <QObject>
#include <QStringList>
namespace QindaOffice::Apps::QindaCalc {
// App preferences shared by ordinary document windows. Native workbook view
// choices remain on Sheet/WorkbookSource. apply() validates the complete draft
// and publishes it only after one atomic settings-file write succeeds.
class CalcOptions final : public QObject {
    Q_OBJECT
public:
    static CalcOptions &instance();
    explicit CalcOptions(const QString &path);
    QVariantMap snapshot() const;
    QString apply(const QVariantMap &changes);
    bool formulaBar() const;
    QStringList statistics() const;
    void setFormulaBar(bool shown);
    void setStatistics(const QStringList &names);
    bool enterMoves() const;
    QString enterDirection() const;
    bool inCellEditing() const;
    bool fillHandle() const;
    bool cellDragDrop() const;
    bool wheelZoom() const;
    bool quickAnalysis() const;
    QString personalTemplateFolder() const;
    QString correctedInput(const QString &input) const;
    AutoCorrectSettings autoCorrect() const;
signals:
    void changed();
    void saveFailed(const QString &error);
private:
    void put(const QString &key, const QVariant &value);
    Core::JsonSettings m_settings;
};
}
