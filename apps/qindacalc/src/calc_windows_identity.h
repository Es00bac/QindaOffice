// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "range_permissions.h"
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <functional>
namespace QindaOffice::Apps::QindaCalc {
struct WindowsIdentityResult {
    QindaOffice::Calc::RangeIdentity identity;
    QString userSid, error;
};
struct WindowsIdentityReply { bool success = false; QByteArray output; };
using WindowsIdentityQuery = std::function<WindowsIdentityReply(const QStringList &)>;
// Pure orchestration seam for offline protocol tests. Production queries use
// fixed system wbinfo arguments, no shell, login-name environment or password.
[[nodiscard]] WindowsIdentityResult queryWindowsIdentity(quint64 uid, const WindowsIdentityQuery &);
[[nodiscard]] QString resolveWindowsPrincipal(const QString &name, const WindowsIdentityQuery &);
[[nodiscard]] QString windowsPrincipalName(const QString &sid, const WindowsIdentityQuery &);
// GUI-thread bridge for synchronous VBA properties, backed by a detached
// worker and bounded system query. Does not persist or grant an identity.
[[nodiscard]] QString awaitWindowsPrincipal(const QString &nameOrSid, bool toSid);
[[nodiscard]] WindowsIdentityReply runWindowsIdentityQuery(const QStringList &);
// GUI-thread session cache. The detached lookup runs on a worker; GUI callers
// may await it through a local event loop. No identity is stored in a workbook.
class CalcWindowsIdentity final : public QObject {
    Q_OBJECT
public:
    explicit CalcWindowsIdentity(QObject *parent);
    [[nodiscard]] bool valid() const;
    [[nodiscard]] bool fresh() const;
    [[nodiscard]] quint64 revision() const { return m_identityRevision; }
    [[nodiscard]] bool hasPreviousIdentity() const { return !m_result.userSid.isEmpty(); }
    [[nodiscard]] QindaOffice::Calc::RangeIdentity identity() const;
    [[nodiscard]] QString status() const;
    [[nodiscard]] bool busy() const { return m_busy; }
    void refresh(bool wait = false);
    void reset();
    // Trusted C++ host/test seam, deliberately not exposed to QML or documents.
    using Lookup = std::function<WindowsIdentityResult()>;
    void setLookup(Lookup);
signals:
    void changed();
    void finished();
private:
    Lookup m_lookup;
    WindowsIdentityResult m_result;
    QElapsedTimer m_age;
    QTimer m_expiry;
    quint64 m_generation = 0;
    quint64 m_identityRevision = 0;
    bool m_busy = false;
};
} // namespace QindaOffice::Apps::QindaCalc
