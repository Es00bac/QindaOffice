// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_options.h"
#include "paths.h"
namespace QindaOffice::Apps::QindaCalc {
CalcOptions &CalcOptions::instance()
{
    static CalcOptions options(Core::configDirFor(QStringLiteral("qindacalc")) + QStringLiteral("/options.json"));
    return options;
}
CalcOptions::CalcOptions(const QString &path) : m_settings(path) {}
bool CalcOptions::formulaBar() const { return m_settings.value(QStringLiteral("view.formulaBar"), true).toBool(); }
QStringList CalcOptions::statistics() const
{
    return m_settings.value(QStringLiteral("status.statistics"), QStringList{QStringLiteral("average"),
        QStringLiteral("count"), QStringLiteral("sum")}).toStringList();
}
void CalcOptions::setFormulaBar(bool shown) { put(QStringLiteral("view.formulaBar"), shown); }
void CalcOptions::setStatistics(const QStringList &names)
{
    QStringList valid;
    for (const QString &key : {QStringLiteral("average"), QStringLiteral("count"), QStringLiteral("numbers"),
                              QStringLiteral("minimum"), QStringLiteral("maximum"), QStringLiteral("sum")})
        if (names.contains(key)) valid.append(key);
    put(QStringLiteral("status.statistics"), valid);
}
void CalcOptions::put(const QString &key, const QVariant &value)
{
    if (m_settings.value(key) == value) return;
    m_settings.setValue(key, value);
    QString error;
    if (!m_settings.save(&error)) emit saveFailed(error);
    emit changed();
}
}
