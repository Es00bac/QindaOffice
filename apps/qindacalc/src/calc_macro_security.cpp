// SPDX-License-Identifier: GPL-3.0-or-later
// Macro security settings (calc_macro_security.h).

#include "calc_macro_security.h"

#include "json_settings.h"
#include "paths.h"

#include <QCryptographicHash>
#include <QFileInfo>
#include <QVariantMap>

namespace QindaOffice::Apps::QindaCalc {

namespace {
const QString kTrusted = QStringLiteral("trustedDocuments");
const QString kNotify = QStringLiteral("notifyWhenDisabled");
} // namespace

CalcMacroSecurity::CalcMacroSecurity(const QString &path)
    : m_path(path.isEmpty() ? Core::configDirFor(Core::appLeaf().isEmpty() ? QStringLiteral("QindaCalc") : Core::appLeaf())
                                  + QStringLiteral("/macro-security.json")
                            : path)
{
    Core::JsonSettings settings(m_path);
    static_cast<void>(settings.load());
    // [{path, code}]; an entry without its fingerprint trusts nothing.
    for (const QVariant &entry : settings.value(kTrusted).toList()) {
        const QVariantMap map = entry.toMap();
        const QString file = map.value(QStringLiteral("path")).toString();
        const QString code = map.value(QStringLiteral("code")).toString();
        if (file.isEmpty() || code.isEmpty() || m_trusted.contains(file) || m_trusted.size() >= kMaxTrusted) continue;
        m_trusted.append(file);
        m_fingerprint.insert(file, code);
    }
    m_notify = settings.value(kNotify, true).toBool();
}

QString CalcMacroSecurity::canonical(const QString &documentPath)
{
    if (documentPath.isEmpty()) return {};
    const QFileInfo info(documentPath);
    const QString real = info.canonicalFilePath();
    return real.isEmpty() ? info.absoluteFilePath() : real;
}

QString CalcMacroSecurity::fingerprint(const QindaOffice::Calc::WorkbookVba &vba)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (const QindaOffice::Calc::VbaModuleSource &m : vba.modules) {
        hash.addData(m.name.toLower().toUtf8());
        hash.addData(QByteArray(1, char(m.kind)));
        hash.addData(m.code.toUtf8());
        hash.addData(QByteArrayView("\0", 1));
    }
    return QString::fromLatin1(hash.result().toHex());
}

bool CalcMacroSecurity::isTrustedPath(const QString &documentPath) const
{
    const QString file = canonical(documentPath);
    return !file.isEmpty() && m_trusted.contains(file);
}

bool CalcMacroSecurity::isTrusted(const QString &documentPath, const QString &code) const
{
    const QString file = canonical(documentPath);
    return !file.isEmpty() && !code.isEmpty() && m_trusted.contains(file) && m_fingerprint.value(file) == code;
}

void CalcMacroSecurity::trust(const QString &documentPath, const QString &code)
{
    const QString file = canonical(documentPath);
    if (file.isEmpty() || code.isEmpty()) return;
    m_trusted.removeAll(file);
    m_trusted.prepend(file);
    m_fingerprint.insert(file, code);
    while (m_trusted.size() > kMaxTrusted) m_fingerprint.remove(m_trusted.takeLast());
    save();
}

void CalcMacroSecurity::remove(const QString &documentPath)
{
    const QString file = canonical(documentPath);
    const qsizetype removed = m_trusted.removeAll(documentPath) + m_trusted.removeAll(file);
    m_fingerprint.remove(documentPath);
    m_fingerprint.remove(file);
    if (removed > 0) save();
}

void CalcMacroSecurity::clear()
{
    m_trusted.clear();
    m_fingerprint.clear();
    save();
}

void CalcMacroSecurity::setNotify(bool notify)
{
    m_notify = notify;
    save();
}

void CalcMacroSecurity::save() const
{
    Core::JsonSettings settings(m_path);
    static_cast<void>(settings.load());
    QVariantList entries;
    for (const QString &file : m_trusted) {
        entries.append(QVariantMap{{QStringLiteral("path"), file}, {QStringLiteral("code"), m_fingerprint.value(file)}});
    }
    settings.setValue(kTrusted, entries);
    settings.setValue(kNotify, m_notify);
    static_cast<void>(settings.save());
}

} // namespace QindaOffice::Apps::QindaCalc
