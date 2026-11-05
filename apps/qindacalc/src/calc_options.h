// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "json_settings.h"
#include <QObject>
#include <QStringList>

namespace QindaOffice::Apps::QindaCalc {
// App preferences, shared by ordinary document windows. Workbook display
// choices live on Sheet instead, so opening a file cannot alter this store.
class CalcOptions final : public QObject {
    Q_OBJECT
public:
    static CalcOptions &instance();
    explicit CalcOptions(const QString &path);
    bool formulaBar() const;
    QStringList statistics() const;
    void setFormulaBar(bool shown);
    void setStatistics(const QStringList &names);
signals:
    void changed();
    void saveFailed(const QString &error);
private:
    void put(const QString &key, const QVariant &value);
    Core::JsonSettings m_settings;
};
}
