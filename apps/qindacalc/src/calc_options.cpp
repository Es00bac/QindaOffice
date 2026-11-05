// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_options.h"
#include "paths.h"
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QSettings>
#include <QSet>
#include <QStandardPaths>
#include <cmath>
namespace QindaOffice::Apps::QindaCalc {
namespace {
QVariantList defaultReplacements()
{
    QVariantList out;
    for (const auto &pair : QList<QPair<QString, QString>>{{QStringLiteral("teh"), QStringLiteral("the")},
        {QStringLiteral("adn"), QStringLiteral("and")}, {QStringLiteral("recieve"), QStringLiteral("receive")},
        {QStringLiteral("(c)"), QString(QChar(0x00a9))}, {QStringLiteral("(r)"), QString(QChar(0x00ae))},
        {QStringLiteral("(tm)"), QString(QChar(0x2122))}})
        out.append(QVariantMap{{QStringLiteral("from"), pair.first}, {QStringLiteral("to"), pair.second}});
    return out;
}
QVariantMap defaults()
{
    return {{QStringLiteral("view.formulaBar"), true},
        {QStringLiteral("status.statistics"), QStringList{QStringLiteral("average"), QStringLiteral("count"), QStringLiteral("sum")}},
        {QStringLiteral("enterMoves"), true}, {QStringLiteral("enterDirection"), QStringLiteral("down")},
        {QStringLiteral("inCellEditing"), true}, {QStringLiteral("fillHandle"), true}, {QStringLiteral("cellDragDrop"), true},
        {QStringLiteral("wheelZoom"), false}, {QStringLiteral("fixedDecimal"), false}, {QStringLiteral("decimalPlaces"), 2},
        {QStringLiteral("quickAnalysis"), true}, {QStringLiteral("personalTemplateFolder"), QString()},
        {QStringLiteral("autoReplace"), true}, {QStringLiteral("autoInitialCaps"), false}, {QStringLiteral("autoSentenceCaps"), false},
        {QStringLiteral("autoDays"), false}, {QStringLiteral("autoCapsLock"), false},
        {QStringLiteral("replacements"), defaultReplacements()}, {QStringLiteral("capitalExceptions"), QStringList{}},
        {QStringLiteral("sentenceExceptions"), QStringList{QStringLiteral("Mr."), QStringLiteral("Mrs."), QStringLiteral("Dr.")}},
        {QStringLiteral("proofLanguage"), QString()}, {QStringLiteral("proofUppercase"), true}, {QStringLiteral("proofNumbers"), true},
        {QStringLiteral("proofAddresses"), true}, {QStringLiteral("proofRepeated"), true}, {QStringLiteral("personalWords"), QVariantMap{}}};
}
}
CalcOptions &CalcOptions::instance()
{
    static CalcOptions options(Core::configDirFor(QStringLiteral("qindacalc")) + QStringLiteral("/options.json"));
    return options;
}
CalcOptions::CalcOptions(const QString &path) : m_settings(path) {}
QVariantMap CalcOptions::snapshot() const
{
    auto result = defaults();
    // Read the previous Calc spelling store only for fields not migrated to
    // options.json. All new edits write the one application-owned store.
    QSettings legacy;
    result[QStringLiteral("proofLanguage")] = legacy.value(QStringLiteral("calc/proofing/language"), QString()).toString();
    result[QStringLiteral("proofUppercase")] = legacy.value(QStringLiteral("calc/proofing/ignoreUppercase"), true).toBool();
    result[QStringLiteral("proofNumbers")] = legacy.value(QStringLiteral("calc/proofing/ignoreNumbers"), true).toBool();
    QVariantMap words;
    legacy.beginGroup(QStringLiteral("calc/proofing/words"));
    for (const auto &language : legacy.childKeys()) words.insert(language, legacy.value(language).toStringList());
    result[QStringLiteral("personalWords")] = words;
    for (auto it = result.begin(); it != result.end(); ++it) it.value() = m_settings.value(it.key(), it.value());
    return result;
}
QString CalcOptions::apply(const QVariantMap &changes)
{
    auto next = snapshot(); const auto known = defaults();
    for (auto it = changes.cbegin(); it != changes.cend(); ++it) {
        if (!known.contains(it.key())) return tr("Unknown Calc option: %1").arg(it.key());
        if (known.value(it.key()).metaType().id() == QMetaType::Bool && it.value().metaType().id() != QMetaType::Bool)
            return tr("The option %1 must be on or off.").arg(it.key());
        if ((it.key() == u"replacements" && !it.value().canConvert<QVariantList>())
            || (it.key() == u"personalWords" && !it.value().canConvert<QVariantMap>())) return tr("The option %1 has an invalid list.").arg(it.key());
        next[it.key()] = it.value();
    }
    if (!QStringList{QStringLiteral("down"), QStringLiteral("right"), QStringLiteral("up"), QStringLiteral("left")}.contains(next.value(QStringLiteral("enterDirection")).toString()))
        return tr("Choose a direction for Enter.");
    bool number = false; const int places = next.value(QStringLiteral("decimalPlaces")).toInt(&number);
    if (!number || next.value(QStringLiteral("decimalPlaces")).toDouble() != places || places < -300 || places > 300) return tr("Decimal places must be between -300 and 300.");
    const auto folder = next.value(QStringLiteral("personalTemplateFolder")).toString().trimmed();
    if (!folder.isEmpty() && (!QDir::isAbsolutePath(folder) || (QFileInfo::exists(folder) && !QFileInfo(folder).isDir())))
        return tr("Choose an absolute local folder for personal templates.");
    next[QStringLiteral("personalTemplateFolder")] = folder.isEmpty() ? folder : QDir::cleanPath(folder);
    QVariantList replacements; QSet<QString> keys;
    for (const auto &item : next.value(QStringLiteral("replacements")).toList()) {
        const auto entry = item.toMap(); const auto from = entry.value(QStringLiteral("from")).toString();
        const auto to = entry.value(QStringLiteral("to")).toString();
        if (from.isEmpty() || from.size() > 255 || to.isEmpty() || to.size() > 32767 || from.contains(QLatin1Char('\n')))
            return tr("Each AutoCorrect entry needs a replacement key of 1–255 characters and a result of 1–32,767 characters.");
        if (keys.contains(from.toCaseFolded())) return tr("The AutoCorrect key %1 is listed more than once.").arg(from);
        keys.insert(from.toCaseFolded()); replacements.append(QVariantMap{{QStringLiteral("from"), from}, {QStringLiteral("to"), to}});
    }
    if (replacements.size() > 10000) return tr("Keep at most 10,000 personal AutoCorrect entries.");
    next[QStringLiteral("replacements")] = replacements;
    for (const auto &key : {QStringLiteral("capitalExceptions"), QStringLiteral("sentenceExceptions")}) {
        auto list = next.value(key).toStringList();
        if (list.size() > 10000) return tr("Keep at most 10,000 AutoCorrect exceptions.");
        for (const auto &word : list) if (word.size() > 255) return tr("An AutoCorrect exception is too long.");
        list.removeDuplicates(); next[key] = list;
    }
    QVariantMap personal;
    const auto requested = next.value(QStringLiteral("personalWords")).toMap();
    for (auto it = requested.cbegin(); it != requested.cend(); ++it) {
        auto list = it.value().toStringList();
        if (it.key().size() > 100 || list.size() > 100000) return tr("The personal dictionary is too large.");
        for (auto &word : list) {
            word = word.trimmed().toCaseFolded();
            if (word.isEmpty() || word.size() > 255 || word.contains(QRegularExpression(QStringLiteral("\\s"))))
                return tr("Each personal dictionary entry must be one word of at most 255 characters.");
        }
        list.removeDuplicates(); list.sort(); personal.insert(it.key(), list);
    }
    next[QStringLiteral("personalWords")] = personal;
    QStringList stats;
    for (const auto &key : {QStringLiteral("average"), QStringLiteral("count"), QStringLiteral("numbers"), QStringLiteral("minimum"), QStringLiteral("maximum"), QStringLiteral("sum")})
        if (next.value(QStringLiteral("status.statistics")).toStringList().contains(key)) stats.append(key);
    next[QStringLiteral("status.statistics")] = stats;
    if (next == snapshot()) return {};
    const auto before = m_settings;
    for (auto it = next.cbegin(); it != next.cend(); ++it) m_settings.setValue(it.key(), it.value());
    QString error;
    if (!m_settings.save(&error)) { m_settings = before; emit saveFailed(error); return error; }
    emit changed(); return {};
}
void CalcOptions::put(const QString &key, const QVariant &value) { static_cast<void>(apply({{key, value}})); }
bool CalcOptions::formulaBar() const { return m_settings.value(QStringLiteral("view.formulaBar"), true).toBool(); }
QStringList CalcOptions::statistics() const { return snapshot().value(QStringLiteral("status.statistics")).toStringList(); }
void CalcOptions::setFormulaBar(bool value) { put(QStringLiteral("view.formulaBar"), value); }
void CalcOptions::setStatistics(const QStringList &values) { put(QStringLiteral("status.statistics"), values); }
bool CalcOptions::enterMoves() const { return m_settings.value(QStringLiteral("enterMoves"), true).toBool(); }
QString CalcOptions::enterDirection() const { return m_settings.value(QStringLiteral("enterDirection"), QStringLiteral("down")).toString(); }
bool CalcOptions::inCellEditing() const { return m_settings.value(QStringLiteral("inCellEditing"), true).toBool(); }
bool CalcOptions::fillHandle() const { return m_settings.value(QStringLiteral("fillHandle"), true).toBool(); }
bool CalcOptions::cellDragDrop() const { return m_settings.value(QStringLiteral("cellDragDrop"), true).toBool(); }
bool CalcOptions::wheelZoom() const { return m_settings.value(QStringLiteral("wheelZoom"), false).toBool(); }
bool CalcOptions::quickAnalysis() const { return m_settings.value(QStringLiteral("quickAnalysis"), true).toBool(); }
QString CalcOptions::personalTemplateFolder() const { return m_settings.value(QStringLiteral("personalTemplateFolder")).toString(); }
AutoCorrectSettings CalcOptions::autoCorrect() const
{
    const auto values = snapshot(); AutoCorrectSettings settings;
    settings.replaceText = values.value(QStringLiteral("autoReplace")).toBool(); settings.twoInitialCapitals = values.value(QStringLiteral("autoInitialCaps")).toBool();
    settings.sentenceCapitals = values.value(QStringLiteral("autoSentenceCaps")).toBool(); settings.dayCapitals = values.value(QStringLiteral("autoDays")).toBool();
    settings.accidentalCapsLock = values.value(QStringLiteral("autoCapsLock")).toBool();
    for (const auto &entry : values.value(QStringLiteral("replacements")).toList()) {
        const auto map = entry.toMap(); settings.replacements.insert(map.value(QStringLiteral("from")).toString(), map.value(QStringLiteral("to")).toString());
    }
    settings.capitalizationExceptions = values.value(QStringLiteral("capitalExceptions")).toStringList();
    settings.sentenceExceptions = values.value(QStringLiteral("sentenceExceptions")).toStringList(); return settings;
}
QString CalcOptions::correctedInput(const QString &input) const
{
    auto result = autoCorrectInput(input, autoCorrect());
    static const QRegularExpression integer(QStringLiteral("^[+-]?[0-9]+$"));
    if (m_settings.value(QStringLiteral("fixedDecimal"), false).toBool() && integer.match(result).hasMatch()) {
        bool okay = false; const double value = result.toDouble(&okay);
        const double corrected = value * std::pow(10.0, -m_settings.value(QStringLiteral("decimalPlaces"), 2).toInt());
        if (okay && std::isfinite(corrected)) result = QString::number(corrected, 'g', 15);
    }
    return result;
}
}
